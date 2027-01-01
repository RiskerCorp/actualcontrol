/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2011 Nick Bolton
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "base/Log.h"

#include "deskflow/Clipboard.h"
#include "platform/OSXClipboard.h"
#include "platform/OSXClipboardBMPConverter.h"
#include "platform/OSXClipboardUTF8Converter.h"

#include "base/FinalAction.h"

namespace {

Log s_log;
const std::string s_testString = "deskflow test string";

} // namespace

namespace {
const CFStringRef testPasteboardName = CFSTR("org.deskflow.OSXClipboardTests");
}

TEST(open)
{
  OSXClipboard clipboard(testPasteboardName);
  CHECK(clipboard.open(0));
  CHECK(clipboard.empty());
  clipboard.close();
}

TEST(singleFormat)
{
  using enum IClipboard::Format;

  OSXClipboard clipboard(testPasteboardName);
  CHECK(clipboard.empty());
  clipboard.add(Text, s_testString);
  CHECK(clipboard.has(Text));
  CHECK_EQUAL(clipboard.get(Text), s_testString);
}

TEST(localBitmap)
{
  // two by two pixels of one colour
  const auto bmp = "BM" + test::bytes(
                              "46000000 0000 0000 36000000"
                              "28000000 02000000 02000000 0100 1800 00000000"
                              "10000000 130b0000 130b0000 00000000 00000000"
                              "1e140a 1e140a 0000 1e140a 1e140a 0000"
                          );

  OSXClipboard clipboard(testPasteboardName);
  CHECK(clipboard.empty());
  OSXClipboardBMPConverter converter;
  clipboard.add(IClipboard::Format::Bitmap, converter.toIClipboard(bmp));
  CHECK(clipboard.has(IClipboard::Format::Bitmap));
  CHECK_EQUAL(converter.fromIClipboard(clipboard.get(IClipboard::Format::Bitmap)), bmp);
}

TEST(ignoredClipboard)
{
  struct Case
  {
    std::string marker; //!< Of a clipboard that is not ours to share; none for one that is
    bool secondItem = false;
  };
  std::vector<Case> cases = {{""}};
  for (const auto *marker : {
           "com.apple.is-remote-clipboard",
           "public.file-url",
           "NSFilenamesPboardType",
           "com.apple.pasteboard.promised-file-url",
           "com.apple.pasteboard.promised-file-content-type",
           "NSFilesPromisePboardType",
       }) {
    cases.push_back({marker, false});
    cases.push_back({marker, true});
  }
  for (const auto &[marker, secondItem] : cases) {
    const test::Case named(marker + (secondItem ? " on the second item" : ""));
    OSXClipboard clipboard(testPasteboardName);
    CHECK(clipboard.empty());

    // A separate writer advertises lazy formats. Inspecting/reading an ignored
    // clipboard must never ask it to supply those formats, as Handoff could block.
    PasteboardRef writer = nullptr;
    CHECK_EQUAL(PasteboardCreate(testPasteboardName, &writer), noErr);
    int reads = 0;
    const auto cleanup = deskflow::finally([&] {
      PasteboardClear(writer);
      CFRelease(writer);
    });
    CHECK_EQUAL(PasteboardClear(writer), noErr);
    const auto keepPromise = [](PasteboardRef board, PasteboardItemID item, CFStringRef type,
                                void *context) -> OSStatus {
      ++*static_cast<int *>(context);
      const UInt8 text[] = "deskflow promised text";
      CFDataRef data = CFDataCreate(kCFAllocatorDefault, text, sizeof(text) - 1);
      const OSStatus result = PasteboardPutItemFlavor(board, item, type, data, kPasteboardFlavorNoFlags);
      CFRelease(data);
      return result;
    };
    CHECK_EQUAL(PasteboardSetPromiseKeeper(writer, keepPromise, &reads), noErr);

    for (CFStringRef type : {CFSTR("public.utf8-plain-text"), CFSTR("public.html"), CFSTR("com.microsoft.bmp")}) {
      CHECK_EQUAL(
          PasteboardPutItemFlavor(
              writer, reinterpret_cast<PasteboardItemID>(1), type, nullptr, kPasteboardFlavorNoFlags
          ),
          noErr
      );
    }
    if (!marker.empty()) {
      CFStringRef type = CFStringCreateWithCString(kCFAllocatorDefault, marker.c_str(), kCFStringEncodingUTF8);
      const OSStatus result = PasteboardPutItemFlavor(
          writer, reinterpret_cast<PasteboardItemID>(secondItem ? 2 : 1), type, nullptr, kPasteboardFlavorNoFlags
      );
      CFRelease(type);
      CHECK_EQUAL(result, noErr);
    }
    clipboard.synchronize();
    CHECK_EQUAL(reads, 0);

    if (marker.empty()) {
      CHECK(clipboard.has(IClipboard::Format::Text));
      CHECK_EQUAL(clipboard.get(IClipboard::Format::Text), "deskflow promised text");
      CHECK_EQUAL(reads, 1);
    } else {
      Clipboard copy;
      CHECK(Clipboard::copy(&copy, &clipboard));
      CHECK(copy.open(0));
      for (auto format : {IClipboard::Format::Text, IClipboard::Format::HTML, IClipboard::Format::Bitmap}) {
        CHECK(!clipboard.has(format));
        CHECK(clipboard.get(format).empty());
        CHECK(!copy.has(format));
      }
      copy.close();
      CHECK_EQUAL(reads, 0);
    }
  }
}

TEST(localClipboardAfterIgnored)
{
  // Replacing an ignored clipboard must immediately allow local sharing again.
  OSXClipboard clipboard(testPasteboardName);
  PasteboardRef writer = nullptr;
  CHECK_EQUAL(PasteboardCreate(testPasteboardName, &writer), noErr);
  const auto cleanup = deskflow::finally([&] { CFRelease(writer); });
  CHECK_EQUAL(PasteboardClear(writer), noErr);
  CFDataRef marker = CFDataCreate(kCFAllocatorDefault, nullptr, 0);
  const OSStatus result = PasteboardPutItemFlavor(
      writer, reinterpret_cast<PasteboardItemID>(1), CFSTR("com.apple.is-remote-clipboard"), marker,
      kPasteboardFlavorNoFlags
  );
  CFRelease(marker);
  CHECK_EQUAL(result, noErr);
  clipboard.synchronize();
  CHECK(!clipboard.has(IClipboard::Format::Text));

  CHECK(clipboard.empty());
  clipboard.add(IClipboard::Format::Text, "file:///tmp/a-path-copied-as-text");
  clipboard.add(IClipboard::Format::HTML, "<b>local text</b>");
  CHECK(clipboard.has(IClipboard::Format::Text));
  CHECK_EQUAL(clipboard.get(IClipboard::Format::Text), "file:///tmp/a-path-copied-as-text");
  CHECK_EQUAL(clipboard.get(IClipboard::Format::HTML), "<b>local text</b>");
}

TEST(formatConvert_UTF8)
{
  OSXClipboardUTF8Converter converter;
  CHECK_EQUAL(IClipboard::Format::Text, converter.getFormat());
  CHECK_EQUAL(converter.getOSXFormat(), CFSTR("public.utf8-plain-text"));
  CHECK_EQUAL(converter.fromIClipboard("test data\n"), "test data\r");
  CHECK_EQUAL(converter.toIClipboard("test data\r"), "test data\n");
}

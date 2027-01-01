/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2011 Nick Bolton
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "base/Log.h"

#include "deskflow/Clipboard.h"

namespace {

const std::string kTestString1 = "deskflow rocks";
const std::string kTestString2 = "String 020";
Log s_log;

} // namespace

SETUP()
{
  s_log.setFilter(LogLevel::Level::Verbose);
}

TEST(basicFunction)
{
  Clipboard clipboard;

  std::string actual = clipboard.marshall();
  // seems to return "\0\0\0\0" but EXPECT_EQ can't assert this,
  // so instead, just assert that first char is '\0'.
  CHECK_EQUAL((int)actual[0], 0);

  CHECK(clipboard.open(0));
  CHECK(clipboard.empty());
  CHECK_EQUAL(clipboard.getTime(), 0);

  clipboard.close();

  CHECK(clipboard.open(1));
  CHECK_EQUAL(clipboard.getTime(), 0);
}

TEST(basicText)
{
  using enum IClipboard::Format;

  Clipboard clipboard;
  CHECK(clipboard.open(0));
  CHECK(!clipboard.has(Text));
  CHECK_EQUAL(clipboard.get(Text), "");

  clipboard.add(Text, kTestString1);
  CHECK(clipboard.has(Text));
  CHECK_EQUAL(clipboard.get(Text), kTestString1);

  std::string actual = clipboard.marshall();
  // string contains other data, but 8th char should be kText.
  CHECK_EQUAL(static_cast<char>(Text), actual.at(7));
  CHECK_EQUAL((int)actual[11], kTestString1.length());

  // // marshall closes the clipboard
  CHECK(clipboard.open(0));
  CHECK(clipboard.empty());

  clipboard.add(Text, kTestString2);
  CHECK_EQUAL(clipboard.get(Text), kTestString2);
  clipboard.close();
}

TEST(longerText)
{
  std::string text;
  text.append("Deskflow is Free and Open Source Software that lets you ");
  text.append("easily share your mouse and keyboard between multiple ");
  text.append("computers, where each computer has it's own display. No ");
  text.append("special hardware is required, all you need is a local area ");
  text.append("network. Deskflow is supported on Windows, Mac OS X and Linux.");

  Clipboard clipboard;
  clipboard.open(0);
  clipboard.add(IClipboard::Format::Text, text);
  clipboard.close();

  std::string actual = clipboard.marshall();

  // 4 asserts here, but that's ok because we're really just asserting 1
  // thing. the 32-bit size value is split into 4 chars. if the size is 287
  // (31 more than the 8-bit max size), the last char "rolls over" to 31
  // (this is caused by a bit-wise & on 0xff and 8-bit truncation). each
  // char before the last stores a bit-shifted version of the number, each
  // 1 more power than the last, which is done by bit-shifting [0] by 24,
  // [1] by 16, [2] by 8 ([3] is not bit-shifted).
  CHECK_EQUAL(actual[8], 0);   // 287 >> 24 = 287 / (256^3) = 0
  CHECK_EQUAL(actual[9], 0);   // 287 >> 16 = 287 / (256^2) = 0
  CHECK_EQUAL(actual[10], 1);  // 287 >> 8 = 287 / (256^1) = 1(.121)
  CHECK_EQUAL(actual[11], 31); // 287 - 256 = 31
}

TEST(htmlText)
{
  Clipboard clipboard;
  clipboard.open(0);
  clipboard.add(IClipboard::Format::HTML, kTestString1);
  clipboard.close();

  std::string actual = clipboard.marshall();

  // string contains other data, but 8th char should be kHTML.
  CHECK_EQUAL(static_cast<int>(IClipboard::Format::HTML), static_cast<int>(actual.at(7)));
}

TEST(dualText)
{
  Clipboard clipboard;
  clipboard.open(0);
  clipboard.add(IClipboard::Format::Text, kTestString1);
  clipboard.add(IClipboard::Format::HTML, kTestString2);
  clipboard.close();

  std::string actual = clipboard.marshall();

  // the number of formats is stored inside the first 4 chars.
  // the writeUInt32 function right-aligns numbers in 4 chars,
  // so if you right align 2, it will be "\0\0\0\2" in a string.
  // we assert that the char at the 4th index is 2 (the number of
  // formats that we've added).
  CHECK_EQUAL((int)actual[3], 2);
}

TEST(marshalText)
{
  Clipboard clipboard;
  clipboard.open(0);
  clipboard.add(IClipboard::Format::Text, kTestString1);
  clipboard.close();

  std::string actual = clipboard.marshall();
  // string contains other data, but should end in the string we added.
  CHECK_EQUAL(actual.substr(12), kTestString1);
}

TEST(unMarshalText)
{
  Clipboard clipboard;
  std::string data;
  data += (char)0;
  data += (char)0;
  data += (char)0;
  data += (char)0; // 0 formats added
  clipboard.unmarshall(data, 0);
  clipboard.open(0);

  CHECK(!clipboard.has(IClipboard::Format::Text));
  clipboard.close();
}

TEST(unMarshalLongerText)
{
  Clipboard clipboard;

  std::string text;
  text.append("Deskflow is Free and Open Source Software that lets you ");
  text.append("easily share your mouse and keyboard between multiple ");
  text.append("computers, where each computer has it's own display. No ");
  text.append("special hardware is required, all you need is a local area ");
  text.append("network. Deskflow is supported on Windows, Mac OS X and Linux.");

  std::string data;
  data += (char)0;
  data += (char)0;
  data += (char)0;
  data += (char)1; // 1 format added
  data += (char)0;
  data += (char)0;
  data += (char)0;
  data += (char)IClipboard::Format::Text;
  data += (char)0;  // 287 >> 24 = 287 / (256^3) = 0
  data += (char)0;  // 287 >> 16 = 287 / (256^2) = 0
  data += (char)1;  // 287 >> 8 = 287 / (256^1) = 1(.121)
  data += (char)31; // 287 - 256 = 31
  data += text;

  clipboard.unmarshall(data, 0);
  clipboard.open(0);
  CHECK_EQUAL(clipboard.get(IClipboard::Format::Text), text);
  clipboard.close();
}

TEST(unMarshalTextAndHtml)
{
  Clipboard clipboard;
  std::string data;
  data += (char)0;
  data += (char)0;
  data += (char)0;
  data += (char)2; // 2 formats added
  data += (char)0;
  data += (char)0;
  data += (char)0;
  data += (char)IClipboard::Format::Text;
  data += (char)0;
  data += (char)0;
  data += (char)0;
  data += (char)14;
  data += kTestString1;
  data += (char)0;
  data += (char)0;
  data += (char)0;
  data += (char)IClipboard::Format::HTML;
  data += (char)0;
  data += (char)0;
  data += (char)0;
  data += (char)10;
  data += kTestString2;

  clipboard.unmarshall(data, 0);
  clipboard.open(0);
  CHECK_EQUAL(clipboard.get(IClipboard::Format::Text), kTestString1);
  CHECK_EQUAL(clipboard.get(IClipboard::Format::HTML), kTestString2);
  clipboard.close();
}

TEST(unMarshalUnknownFormats)
{
  // formats a newer or a hostile peer could send, up to the largest value
  const std::string unknownFormats[] = {
      std::string("\x00\x00\x00\x03", 4), std::string("\x80\x00\x00\x00", 4), std::string("\xff\xff\xff\xff", 4)
  };

  std::string data("\x00\x00\x00\x04", 4); // 4 formats added
  for (const auto &format : unknownFormats) {
    data += format + std::string("\x00\x00\x00\x0a", 4) + kTestString2;
  }
  data += std::string("\x00\x00\x00\x00\x00\x00\x00\x0e", 8) + kTestString1; // text

  Clipboard clipboard;
  clipboard.unmarshall(data, 0);

  // the unknown ones are skipped, what follows still arrives
  clipboard.open(0);
  CHECK_EQUAL(clipboard.get(IClipboard::Format::Text), kTestString1);
  CHECK(!clipboard.has(IClipboard::Format::HTML));
  CHECK(!clipboard.has(IClipboard::Format::Bitmap));
  clipboard.close();
}

TEST(equalClipboards)
{
  Clipboard clipboard1;
  clipboard1.open(0);
  clipboard1.add(IClipboard::Format::Text, kTestString1);
  clipboard1.close();

  Clipboard clipboard2;
  Clipboard::copy(&clipboard2, &clipboard1);

  clipboard2.open(0);
  CHECK_EQUAL(clipboard2.get(IClipboard::Format::Text), kTestString1);
  clipboard2.close();
}

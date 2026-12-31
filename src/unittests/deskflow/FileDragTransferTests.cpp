/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#include "FileDragTransferTests.h"

#include "FakeEventQueue.h"
#include "FileDragHelpers.h"
#include "deskflow/AppUtil.h"
#include "deskflow/FileDragSender.h"

#include <QStandardPaths>

#include <atomic>
#include <memory>

namespace {

class TestAppUtil : public AppUtil
{
public:
  int run() override
  {
    return 0;
  }
  std::vector<std::string> getKeyboardLayoutList() override
  {
    return {"en"};
  }
  std::string getCurrentLanguageCode() override
  {
    return "en";
  }
};

} // namespace

void FileDragTransferTests::initTestCase()
{
  static TestAppUtil appUtil;
  QStandardPaths::setTestModeEnabled(true);
  QVERIFY(m_tmp.isValid());
}

void FileDragTransferTests::readerToWriterRoundTripWithFolders()
{
  const fs::path src = fs::path(m_tmp.path().toStdString()) / "src";
  std::string big(kChunkSize * 3 + 123, '\0');
  for (size_t i = 0; i < big.size(); ++i)
    big[i] = static_cast<char>(i * 31);
  writeFile(src / "Project" / "video.bin", big);
  writeFile(src / "Project" / "notes" / "todo.txt", "todo");
  writeFile(src / "Project" / "empty.txt", "");
  fs::create_directories(src / "Project" / "cache");
  const auto loose = writeFile(src / "loose.txt", "loose");

  std::vector<std::string> sources;
  const auto manifest = buildManifest({(src / "Project").string(), loose.string()}, sources);

  const fs::path staging = fs::path(m_tmp.path().toStdString()) / "staging";
  FileWriter writer(staging, 7, *Manifest::parse(manifest.serialize()));
  QVERIFY(writer.open());

  FileReader reader(sources, manifest);
  int chunks = 0;
  while (auto chunk = reader.next()) {
    QVERIFY(!manifest.entries[chunk->entryIndex].isDirectory());
    if (!chunk->data.empty()) {
      QVERIFY(writer.write(chunk->entryIndex, chunk->data));
      ++chunks;
    }
    if (chunk->fileEnd)
      QVERIFY(writer.finish(chunk->entryIndex));
  }
  QVERIFY(reader.done());
  QCOMPARE(chunks, 4 + 1 + 1); // video (4), todo (1), loose (1); empty.txt has none
  for (uint32_t i = 0; i < manifest.entries.size(); ++i)
    QVERIFY(writer.isFinished(i));

  const fs::path out = staging / "7";
  QVERIFY(readFile(out / "Project" / "video.bin") == big);
  QCOMPARE(readFile(out / "Project" / "notes" / "todo.txt"), std::string("todo"));
  QVERIFY(fs::is_regular_file(out / "Project" / "empty.txt"));
  QVERIFY(fs::is_directory(out / "Project" / "cache"));
  QCOMPARE(readFile(out / "loose.txt"), std::string("loose"));
}

void FileDragTransferTests::readerToWriterRoundTripKeepsAppBundle()
{
  // the shape that broke apps: an executable and framework version links
  const fs::path src = fs::path(m_tmp.path().toStdString()) / "appsrc";
  const fs::path app = src / "Tool.app";
  writeFile(app / "Contents" / "Info.plist", "<plist/>");
  const auto exe = writeFile(app / "Contents" / "MacOS" / "Tool", "\xcf\xfa\xed\xfe");
  fs::permissions(exe, static_cast<fs::perms>(0755));
  const fs::path fw = app / "Contents" / "Frameworks" / "Kit.framework";
  writeFile(fw / "Versions" / "A" / "Kit", "kit");
  fs::permissions(fw / "Versions" / "A" / "Kit", static_cast<fs::perms>(0755));
  fs::create_symlink("A", fw / "Versions" / "Current");
  fs::create_symlink("Versions/Current/Kit", fw / "Kit");

  std::vector<std::string> sources;
  const auto manifest = buildManifest({app.string()}, sources);

  const fs::path staging = fs::path(m_tmp.path().toStdString()) / "appstaging";
  FileWriter writer(staging, 9, *Manifest::parse(manifest.serialize()));
  QVERIFY(writer.open());
  FileReader reader(sources, manifest);
  while (auto chunk = reader.next()) {
    QVERIFY(manifest.entries[chunk->entryIndex].isFile());
    if (!chunk->data.empty())
      QVERIFY(writer.write(chunk->entryIndex, chunk->data));
    if (chunk->fileEnd)
      QVERIFY(writer.finish(chunk->entryIndex));
  }
  for (uint32_t i = 0; i < manifest.entries.size(); ++i)
    QVERIFY(writer.isFinished(i));

  const fs::path out = staging / "9" / "Tool.app";
  QCOMPARE(permsOf(out / "Contents" / "MacOS" / "Tool"), static_cast<fs::perms>(0755));
  QCOMPARE(permsOf(out / "Contents" / "Info.plist"), permsOf(app / "Contents" / "Info.plist"));
  const fs::path outFw = out / "Contents" / "Frameworks" / "Kit.framework";
  QVERIFY(fs::is_symlink(outFw / "Versions" / "Current"));
  QCOMPARE(fs::read_symlink(outFw / "Versions" / "Current").string(), std::string("A"));
  QVERIFY(fs::is_symlink(outFw / "Kit"));
  QCOMPARE(readFile(outFw / "Kit"), std::string("kit")); // resolves through both links
  QCOMPARE(permsOf(outFw / "Kit"), static_cast<fs::perms>(0755));
}

void FileDragTransferTests::writerRejectsTooMuchData()
{
  Manifest m;
  m.entries = {dir("F"), file("F/a.txt", 3)};
  FileWriter writer(fs::path(m_tmp.path().toStdString()) / "toomuch", 1, m);
  QVERIFY(writer.open());
  QVERIFY(!writer.write(1, "abcd"));
  QVERIFY(!writer.write(0, "a")); // folder entry
  QVERIFY(!writer.write(2, "a")); // bad index
}

void FileDragTransferTests::writerRejectsShortFile()
{
  Manifest m;
  m.entries = {file("a.txt", 3), file("b.txt", 1)};
  FileWriter writer(fs::path(m_tmp.path().toStdString()) / "short", 1, m);
  QVERIFY(writer.open());
  QVERIFY(writer.write(0, "ab"));
  QVERIFY(!writer.finish(0));
  QVERIFY(!writer.write(1, "x")); // previous file not finished
}

void FileDragTransferTests::writerDiscardRemovesStaging()
{
  const fs::path root = fs::path(m_tmp.path().toStdString()) / "discard";
  Manifest m;
  m.entries = {file("a.txt", 1)};
  {
    FileWriter writer(root, 3, m);
    QVERIFY(writer.open());
    QVERIFY(writer.write(0, "a"));
    QVERIFY(fs::exists(root / "3"));
  }
  QVERIFY(!fs::exists(root / "3"));
}

namespace {
// one ack, as the receiver sends after kAckEveryChunks full chunks
constexpr uint32_t kAckBytes = deskflow::filedrag::kAckEveryChunks * deskflow::filedrag::kChunkSize;

// acks one full round of \p control's window, every ack \p delay seconds
void ackRound(deskflow::filedrag::WindowControl &control, double delay, bool limited)
{
  const uint32_t window = control.window();
  for (uint32_t acked = 0; acked < window; acked += kAckBytes)
    control.acked(kAckBytes, delay, limited);
}
} // namespace

// The thread that looks through the folders goes on for a while when the sender
// goes, as when the connection is lost during a drag. The event queue may be gone
// as well by then.
void FileDragTransferTests::senderGoneDuringScan_isLeftAlone()
{
  class CountingEventQueue : public FakeEventQueue
  {
  public:
    void addEvent(Event &&) override
    {
      ++m_count;
    }
    std::atomic<int> m_count = 0;
  };

  const fs::path folder = fs::path(m_tmp.path().toStdString()) / "scan";
  for (int i = 0; i < 300; ++i) {
    writeFile(folder / std::to_string(i) / "file.txt", "x");
  }
  CountingEventQueue events;
  auto sender = std::make_unique<FileDragSender>(&events, nullptr, kServerTransferIdBase, true);
  QVERIFY(sender->start({folder.string()}));

  sender.reset();
  const int before = events.m_count;
  QTest::qWait(300);

  QCOMPARE(events.m_count.load(), before);
}

void FileDragTransferTests::windowGrowsWhileDelayStaysLow()
{
  using namespace deskflow::filedrag;
  WindowControl control;
  QCOMPARE(control.window(), kWindowBytes);
  ackRound(control, 0.004, true); // sets the base delay
  QCOMPARE(control.window(), kWindowBytes + kWindowStepBytes);
  // Wi-Fi jitter: only the round's best ack counts
  const uint32_t window = control.window();
  for (uint32_t acked = 0; acked < window; acked += kAckBytes)
    control.acked(kAckBytes, acked == 0 ? 0.006 : 0.030, true);
  QCOMPARE(control.window(), window + kWindowStepBytes);
}

void FileDragTransferTests::windowHoldsWhenNotLimited()
{
  using namespace deskflow::filedrag;
  WindowControl control;
  // the reader (disk, privacy prompt) is the limit, not the window
  ackRound(control, 0.004, false);
  ackRound(control, 0.004, false);
  QCOMPARE(control.window(), kWindowBytes);
  // between the thresholds: hold
  ackRound(control, 0.004 + (WindowControl::kGrowBelow + WindowControl::kShrinkAbove) / 2, true);
  QCOMPARE(control.window(), kWindowBytes);
}

void FileDragTransferTests::windowShrinksWhenDelayRises()
{
  using namespace deskflow::filedrag;
  WindowControl control;
  for (int i = 0; i < 10; ++i)
    ackRound(control, 0.004, true);
  const uint32_t grown = control.window();
  QCOMPARE(grown, kWindowBytes + 10 * kWindowStepBytes);
  ackRound(control, 0.004 + WindowControl::kShrinkAbove * 2, true);
  QCOMPARE(control.window(), grown * 3 / 4);

  control.reset();
  QCOMPARE(control.window(), kWindowBytes);
  QVERIFY(control.baseDelay() < 0);
}

void FileDragTransferTests::windowStaysWithinBounds()
{
  using namespace deskflow::filedrag;
  WindowControl control;
  for (int i = 0; i < 1000; ++i)
    ackRound(control, 0.001, true);
  QCOMPARE(control.window(), kMaxWindowBytes);
  for (int i = 0; i < 100; ++i)
    ackRound(control, 0.5, true);
  QCOMPARE(control.window(), kMinWindowBytes);
  // acks without a timing sample (stale or out-of-order) change nothing
  ackRound(control, -1, true);
  QCOMPARE(control.window(), kMinWindowBytes);
}

QTEST_MAIN(FileDragTransferTests)

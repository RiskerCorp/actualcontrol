/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#include "../Test.h"
#include "base/Log.h"

#include "FakeEventQueue.h"
#include "FileDragHelpers.h"
#include "deskflow/AppUtil.h"
#include "deskflow/FileDragSender.h"

#include <atomic>
#include <memory>

// Reading files, writing them, and how much is on its way

namespace {

Log s_log;
const test::TempFolder s_tmp;

} // namespace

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

SETUP()
{
  static TestAppUtil appUtil;
}

TEST(readerToWriterRoundTripWithFolders)
{
  const fs::path src = s_tmp.path() / "src";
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

  const fs::path staging = s_tmp.path() / "staging";
  FileWriter writer(staging, 7, *Manifest::parse(manifest.serialize()));
  CHECK(writer.open());

  FileReader reader(sources, manifest);
  int chunks = 0;
  while (auto chunk = reader.next()) {
    CHECK(!manifest.entries[chunk->entryIndex].isDirectory());
    if (!chunk->data.empty()) {
      CHECK(writer.write(chunk->entryIndex, chunk->data));
      ++chunks;
    }
    if (chunk->fileEnd)
      CHECK(writer.finish(chunk->entryIndex));
  }
  CHECK(reader.done());
  CHECK_EQUAL(chunks, 4 + 1 + 1); // video (4), todo (1), loose (1); empty.txt has none
  for (uint32_t i = 0; i < manifest.entries.size(); ++i)
    CHECK(writer.isFinished(i));

  const fs::path out = staging / "7";
  CHECK(readFile(out / "Project" / "video.bin") == big);
  CHECK_EQUAL(readFile(out / "Project" / "notes" / "todo.txt"), std::string("todo"));
  CHECK(fs::is_regular_file(out / "Project" / "empty.txt"));
  CHECK(fs::is_directory(out / "Project" / "cache"));
  CHECK_EQUAL(readFile(out / "loose.txt"), std::string("loose"));
}

TEST(readerToWriterRoundTripKeepsAppBundle)
{
  // the shape that broke apps: an executable and framework version links
  const fs::path src = s_tmp.path() / "appsrc";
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

  const fs::path staging = s_tmp.path() / "appstaging";
  FileWriter writer(staging, 9, *Manifest::parse(manifest.serialize()));
  CHECK(writer.open());
  FileReader reader(sources, manifest);
  while (auto chunk = reader.next()) {
    CHECK(manifest.entries[chunk->entryIndex].isFile());
    if (!chunk->data.empty())
      CHECK(writer.write(chunk->entryIndex, chunk->data));
    if (chunk->fileEnd)
      CHECK(writer.finish(chunk->entryIndex));
  }
  for (uint32_t i = 0; i < manifest.entries.size(); ++i)
    CHECK(writer.isFinished(i));

  const fs::path out = staging / "9" / "Tool.app";
  CHECK_EQUAL(permsOf(out / "Contents" / "MacOS" / "Tool"), static_cast<fs::perms>(0755));
  CHECK_EQUAL(permsOf(out / "Contents" / "Info.plist"), permsOf(app / "Contents" / "Info.plist"));
  const fs::path outFw = out / "Contents" / "Frameworks" / "Kit.framework";
  CHECK(fs::is_symlink(outFw / "Versions" / "Current"));
  CHECK_EQUAL(fs::read_symlink(outFw / "Versions" / "Current").string(), std::string("A"));
  CHECK(fs::is_symlink(outFw / "Kit"));
  CHECK_EQUAL(readFile(outFw / "Kit"), std::string("kit")); // resolves through both links
  CHECK_EQUAL(permsOf(outFw / "Kit"), static_cast<fs::perms>(0755));
}

TEST(writerRejectsTooMuchData)
{
  Manifest m;
  m.entries = {dir("F"), file("F/a.txt", 3)};
  FileWriter writer(s_tmp.path() / "toomuch", 1, m);
  CHECK(writer.open());
  CHECK(!writer.write(1, "abcd"));
  CHECK(!writer.write(0, "a")); // folder entry
  CHECK(!writer.write(2, "a")); // bad index
}

TEST(writerRejectsShortFile)
{
  Manifest m;
  m.entries = {file("a.txt", 3), file("b.txt", 1)};
  FileWriter writer(s_tmp.path() / "short", 1, m);
  CHECK(writer.open());
  CHECK(writer.write(0, "ab"));
  CHECK(!writer.finish(0));
  CHECK(!writer.write(1, "x")); // previous file not finished
}

TEST(writerDiscardRemovesStaging)
{
  const fs::path root = s_tmp.path() / "discard";
  Manifest m;
  m.entries = {file("a.txt", 1)};
  {
    FileWriter writer(root, 3, m);
    CHECK(writer.open());
    CHECK(writer.write(0, "a"));
    CHECK(fs::exists(root / "3"));
  }
  CHECK(!fs::exists(root / "3"));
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
TEST(senderGoneDuringScan_isLeftAlone)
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

  const fs::path folder = s_tmp.path() / "scan";
  for (int i = 0; i < 300; ++i) {
    writeFile(folder / std::to_string(i) / "file.txt", "x");
  }
  CountingEventQueue events;
  auto sender = std::make_unique<FileDragSender>(&events, nullptr, kServerTransferIdBase, true);
  CHECK(sender->start({folder.string()}));

  sender.reset();
  const int before = events.m_count;
  test::wait(std::chrono::milliseconds(300));

  CHECK_EQUAL(events.m_count.load(), before);
}

TEST(windowGrowsWhileDelayStaysLow)
{
  using namespace deskflow::filedrag;
  WindowControl control;
  CHECK_EQUAL(control.window(), kWindowBytes);
  ackRound(control, 0.004, true); // sets the base delay
  CHECK_EQUAL(control.window(), kWindowBytes + kWindowStepBytes);
  // Wi-Fi jitter: only the round's best ack counts
  const uint32_t window = control.window();
  for (uint32_t acked = 0; acked < window; acked += kAckBytes)
    control.acked(kAckBytes, acked == 0 ? 0.006 : 0.030, true);
  CHECK_EQUAL(control.window(), window + kWindowStepBytes);
}

TEST(windowHoldsWhenNotLimited)
{
  using namespace deskflow::filedrag;
  WindowControl control;
  // the reader (disk, privacy prompt) is the limit, not the window
  ackRound(control, 0.004, false);
  ackRound(control, 0.004, false);
  CHECK_EQUAL(control.window(), kWindowBytes);
  // between the thresholds: hold
  ackRound(control, 0.004 + (WindowControl::kGrowBelow + WindowControl::kShrinkAbove) / 2, true);
  CHECK_EQUAL(control.window(), kWindowBytes);
}

TEST(windowShrinksWhenDelayRises)
{
  using namespace deskflow::filedrag;
  WindowControl control;
  for (int i = 0; i < 10; ++i)
    ackRound(control, 0.004, true);
  const uint32_t grown = control.window();
  CHECK_EQUAL(grown, kWindowBytes + 10 * kWindowStepBytes);
  ackRound(control, 0.004 + WindowControl::kShrinkAbove * 2, true);
  CHECK_EQUAL(control.window(), grown * 3 / 4);

  control.reset();
  CHECK_EQUAL(control.window(), kWindowBytes);
  CHECK(control.baseDelay() < 0);
}

TEST(windowStaysWithinBounds)
{
  using namespace deskflow::filedrag;
  WindowControl control;
  for (int i = 0; i < 1000; ++i)
    ackRound(control, 0.001, true);
  CHECK_EQUAL(control.window(), kMaxWindowBytes);
  for (int i = 0; i < 100; ++i)
    ackRound(control, 0.5, true);
  CHECK_EQUAL(control.window(), kMinWindowBytes);
  // acks without a timing sample (stale or out-of-order) change nothing
  ackRound(control, -1, true);
  CHECK_EQUAL(control.window(), kMinWindowBytes);
}

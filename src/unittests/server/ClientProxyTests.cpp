/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "base/Log.h"

#include "../deskflow/MockEventQueue.h"
#include "deskflow/AppUtil.h"
#include "deskflow/FileDrag.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "io/IStream.h"
#include "server/ClientProxy1_0.h"
#include "server/ClientProxy1_1.h"
#include "server/ClientProxy1_10.h"
#include "server/ClientProxy1_6.h"
#include "server/ClientProxy1_7.h"
#include "server/ClientProxy1_8.h"
#include "server/ClientProxy1_9.h"

#include <atomic>
#include <memory>
#include <string>
#include <vector>

#include <filesystem>
#include <fstream>

namespace {

Log s_log;

} // namespace

namespace {

// the starting window, in full-size chunks
constexpr uint32_t kWindowChunks = deskflow::filedrag::kWindowBytes / deskflow::filedrag::kChunkSize;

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

class CapturingStream : public deskflow::IStream
{
public:
  std::string take()
  {
    auto bytes = m_buffer;
    m_buffer.clear();
    m_codes.clear();
    m_messages.clear();
    return bytes;
  }

  // message codes written since the last take (one message per write)
  std::vector<std::string> takeCodes()
  {
    auto codes = m_codes;
    take();
    return codes;
  }

  // whole messages written since the last take
  std::vector<std::string> takeMessages()
  {
    auto messages = m_messages;
    take();
    return messages;
  }

  void write(const void *buffer, uint32_t n) override
  {
    m_buffer.append(static_cast<const char *>(buffer), n);
    if (n >= 4) {
      m_codes.emplace_back(static_cast<const char *>(buffer), 4);
      m_messages.emplace_back(static_cast<const char *>(buffer), n);
    }
  }

  void close() override
  {
  }

  // bytes the proxy will read back (for messages coming from the client)
  void feed(const std::string &bytes)
  {
    m_input.append(bytes);
  }

  uint32_t read(void *buffer, uint32_t n) override
  {
    const auto count = std::min<uint32_t>(n, static_cast<uint32_t>(m_input.size()));
    if (buffer != nullptr) {
      memcpy(buffer, m_input.data(), count);
    }
    m_input.erase(0, count);
    return count;
  }

  void flush() override
  {
  }

  void shutdownInput() override
  {
  }

  void shutdownOutput() override
  {
  }

  void *getEventTarget() const override
  {
    return const_cast<CapturingStream *>(this);
  }

  bool isReady() const override
  {
    return false;
  }

  uint32_t getSize() const override
  {
    return 0;
  }

private:
  std::string m_buffer;
  std::string m_input;
  std::vector<std::string> m_codes;
  std::vector<std::string> m_messages;
};

// exposes parseMessage so tests can deliver client messages
class TestProxy1_9 : public ClientProxy1_9
{
public:
  TestProxy1_9(
      const std::string &name, deskflow::IStream *stream, Server *server, IEventQueue *events,
      bool largeManifests = true
  )
      : ClientProxy1_9(name, stream, server, events, largeManifests)
  {
  }
  using ClientProxy1_9::parseMessage;
  using ClientProxy1_9::pump;
};

class TestProxy1_10 : public ClientProxy1_10
{
public:
  using ClientProxy1_10::ClientProxy1_10;
  using ClientProxy1_10::parseMessage;
};

// files are read on a worker thread; pump until \p code was sent \p count
// times or nothing more arrives (the mock event queue drops wake-ups)
std::vector<std::string> pumpUntil(TestProxy1_9 &proxy, CapturingStream *stream, const char *code, long count)
{
  std::vector<std::string> all;
  for (int i = 0; i < 200; ++i) {
    proxy.pump();
    auto codes = stream->takeCodes();
    all.insert(all.end(), codes.begin(), codes.end());
    if (std::count(all.begin(), all.end(), std::string(code, 4)) >= count) {
      // give a stray extra message the chance to show up
      test::wait(std::chrono::milliseconds(20));
      proxy.pump();
      codes = stream->takeCodes();
      all.insert(all.end(), codes.begin(), codes.end());
      break;
    }
    test::wait(std::chrono::milliseconds(5));
  }
  return all;
}

uint32_t readBe32(const std::string &bytes, size_t pos)
{
  const auto *p = reinterpret_cast<const uint8_t *>(bytes.data() + pos);
  return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}

std::string be32(uint32_t v)
{
  std::string b;
  for (int shift = 24; shift >= 0; shift -= 8)
    b += static_cast<char>((v >> shift) & 0xff);
  return b;
}

long countCode(const std::vector<std::string> &codes, const char *code)
{
  return std::count(codes.begin(), codes.end(), std::string(code, 4));
}

std::unique_ptr<ClientProxy> makeProxy(int minor, deskflow::IStream *stream, IEventQueue *events)
{
  // the 1.4 and later constructors assert the server pointer is non-null but only store it
  auto *server = reinterpret_cast<Server *>(0x1);

  std::unique_ptr<ClientProxy> proxy;
  switch (minor) {
  case 0:
    proxy = std::make_unique<ClientProxy1_0>("client", stream, events);
    break;
  case 1:
    proxy = std::make_unique<ClientProxy1_1>("client", stream, events);
    break;
  case 6:
    proxy = std::make_unique<ClientProxy1_6>("client", stream, server, events);
    break;
  case 7:
    proxy = std::make_unique<ClientProxy1_7>("client", stream, server, events);
    break;
  case 8:
    proxy = std::make_unique<ClientProxy1_8>("client", stream, server, events);
    break;
  default:
    break;
  }
  return proxy;
}

struct ProxyUnderTest
{
  MockEventQueue events;
  CapturingStream *stream = new CapturingStream;
  std::unique_ptr<ClientProxy> proxy;

  explicit ProxyUnderTest(int minor) : proxy(makeProxy(minor, stream, &events))
  {
    // drop the query-info and layout-sync messages the constructors send
    stream->take();
  }
};

const KeyID kKey = 0x61;
const KeyModifierMask kMask = 0;
const KeyButton kButton = 0x1e;
const int32_t kCount = 3;
const std::string kLang = "en";

} // namespace

SETUP()
{
  // the 1.8 constructor reads the keyboard layouts through AppUtil::instance()
  static TestAppUtil appUtil;
}

// These formats are frozen because shipped third-party clients parse them byte
// for byte: Synergy 1.4 through 1.14.1 negotiate 1.4 through 1.7, Barrier and
// Input Leap negotiate 1.6, and Synergy 1.14.2 onwards and Deskflow negotiate 1.8.
TEST(keyDown)
{
  struct Case
  {
    const char *name;
    int minor;
    std::string expected;
  };
  const Case cases[] = {
      {"1.0", 0, "DKDN" + test::bytes("0061 0000")},
      {"1.1", 1, "DKDN" + test::bytes("0061 0000 001e")},
      {"1.6", 6, "DKDN" + test::bytes("0061 0000 001e")},
      {"1.7", 7, "DKDN" + test::bytes("0061 0000 001e")},
      {"1.8", 8, "DKDL" + test::bytes("0061 0000 001e 00000002") + "en"},
  };
  for (const auto &[caseName, minor, expected] : cases) {
    const test::Case named(caseName);
    ProxyUnderTest test(minor);
    test.proxy->keyDown(kKey, kMask, kButton, kLang);
    CHECK_EQUAL(test.stream->take(), expected);
  }
}

TEST(keyRepeat)
{
  struct Case
  {
    const char *name;
    int minor;
    std::string expected;
  };
  const Case cases[] = {
      {"1.0", 0, "DKRP" + test::bytes("0061 0000 0003")},
      {"1.1", 1, "DKRP" + test::bytes("0061 0000 0003 001e")},
      {"1.6", 6, "DKRP" + test::bytes("0061 0000 0003 001e")},
      {"1.7", 7, "DKRP" + test::bytes("0061 0000 0003 001e")},
      {"1.8", 8, "DKRP" + test::bytes("0061 0000 0003 001e 00000002") + "en"},
  };
  for (const auto &[caseName, minor, expected] : cases) {
    const test::Case named(caseName);
    ProxyUnderTest test(minor);
    test.proxy->keyRepeat(kKey, kMask, kCount, kButton, kLang);
    CHECK_EQUAL(test.stream->take(), expected);
  }
}

TEST(keyUp)
{
  struct Case
  {
    const char *name;
    int minor;
    std::string expected;
  };
  const Case cases[] = {
      {"1.0", 0, "DKUP" + test::bytes("0061 0000")},      {"1.1", 1, "DKUP" + test::bytes("0061 0000 001e")},
      {"1.6", 6, "DKUP" + test::bytes("0061 0000 001e")}, {"1.7", 7, "DKUP" + test::bytes("0061 0000 001e")},
      {"1.8", 8, "DKUP" + test::bytes("0061 0000 001e")},
  };
  for (const auto &[caseName, minor, expected] : cases) {
    const test::Case named(caseName);
    ProxyUnderTest test(minor);
    test.proxy->keyUp(kKey, kMask, kButton);
    CHECK_EQUAL(test.stream->take(), expected);
  }
}

TEST(fileDragRespectsWindowAndAcks)
{
  using namespace deskflow::filedrag;
  const test::TempFolder dir;
  const std::string path = dir / "data.bin";
  const uint32_t chunks = kWindowChunks * 2 + 3;
  std::ofstream(path, std::ios::binary) << std::string(kChunkSize * chunks, 'x');

  MockEventQueue events;
  auto *stream = new CapturingStream;
  TestProxy1_9 proxy("client", stream, reinterpret_cast<Server *>(0x1), &events);
  stream->take();

  CHECK(proxy.supportsFileDrag());
  CHECK(proxy.startFileDrag({path}));
  // the manifest is built in the background and always precedes the data
  auto codes = pumpUntil(proxy, stream, "DGDT", kWindowChunks);
  CHECK(!codes.empty());
  CHECK_EQUAL(codes.front(), std::string("DGBN"));
  CHECK_EQUAL(countCode(codes, "DGBN"), 1L);
  CHECK_EQUAL(countCode(codes, "DGDT"), long(kWindowChunks)); // stops at the window

  // acknowledging half the window lets the same number of chunks through
  stream->feed(be32(1) + be32(kWindowChunks / 2));
  CHECK(proxy.parseMessage(reinterpret_cast<const uint8_t *>("DGAK")));
  codes = stream->takeCodes();
  CHECK_EQUAL(countCode(codes, "DGDT"), long(kWindowChunks / 2));

  // acknowledging everything sent so far drains the rest and ends the file
  uint32_t sent = kWindowChunks + kWindowChunks / 2;
  long fileEnds = 0;
  for (int i = 0; i < 50 && sent < chunks; ++i) {
    stream->feed(be32(1) + be32(sent));
    CHECK(proxy.parseMessage(reinterpret_cast<const uint8_t *>("DGAK")));
    codes = pumpUntil(proxy, stream, "DGDT", 1);
    sent += static_cast<uint32_t>(countCode(codes, "DGDT"));
    fileEnds += countCode(codes, "DGFE");
  }
  CHECK_EQUAL(sent, chunks);
  CHECK_EQUAL(fileEnds, 1L);
}

TEST(fileDragWindowCountsBytes)
{
  using namespace deskflow::filedrag;
  const test::TempFolder dir;
  const std::filesystem::path root = dir / "Small";
  std::filesystem::create_directories(root);
  const uint32_t files = 200;
  for (uint32_t i = 0; i < files; ++i)
    std::ofstream(root / ("f" + std::to_string(i)), std::ios::binary) << std::string(1024, 'x');

  MockEventQueue events;
  auto *stream = new CapturingStream;
  TestProxy1_9 proxy("client", stream, reinterpret_cast<Server *>(0x1), &events);
  stream->take();

  // small files fill the window by size, each counting kMinChunkCost, not a
  // whole 64 KB chunk each
  const long expected = kWindowBytes / kMinChunkCost;
  CHECK(expected > long(kWindowChunks));
  CHECK(proxy.startFileDrag({root.string()}));
  auto codes = pumpUntil(proxy, stream, "DGDT", expected);
  CHECK_EQUAL(countCode(codes, "DGDT"), expected);
  CHECK_EQUAL(countCode(codes, "DGFE"), expected);

  // acking them all lets the rest through
  long sent = expected;
  for (int i = 0; i < 50 && sent < long(files); ++i) {
    stream->feed(be32(1) + be32(static_cast<uint32_t>(sent)));
    CHECK(proxy.parseMessage(reinterpret_cast<const uint8_t *>("DGAK")));
    sent += countCode(pumpUntil(proxy, stream, "DGDT", 1), "DGDT");
  }
  CHECK_EQUAL(sent, long(files));
}

TEST(fileDragSplitsLargeManifest)
{
  using namespace deskflow::filedrag;
  const test::TempFolder dir;
  const std::filesystem::path root = dir / "Many";
  std::filesystem::create_directories(root);
  // long names make a manifest over 1 MB (the protocol's string limit) from
  // a few thousand files
  const uint32_t files = 5000;
  for (uint32_t i = 0; i < files; ++i)
    std::ofstream(root / (std::to_string(i) + std::string(200, 'n'))) << "x";

  MockEventQueue events;
  auto *stream = new CapturingStream;
  TestProxy1_9 proxy("client", stream, reinterpret_cast<Server *>(0x1), &events);
  stream->take();

  CHECK(proxy.startFileDrag({root.string()}));
  std::vector<std::string> messages;
  for (int i = 0; i < 400; ++i) {
    proxy.pump();
    auto m = stream->takeMessages();
    messages.insert(messages.end(), m.begin(), m.end());
    if (std::any_of(messages.begin(), messages.end(), [](const std::string &x) { return x.starts_with("DGFM"); }))
      break;
    test::wait(std::chrono::milliseconds(10));
  }

  // The preview starts the drag; DGBP parts, then DGFM fill in the contents; none above the string limit
  std::string whole;
  long parts = 0;
  bool begun = false;
  for (const auto &m : messages) {
    if (!m.starts_with("DGBP") && !m.starts_with("DGFM"))
      continue;
    CHECK(!begun);
    CHECK_EQUAL(readBe32(m, 4), 1u);
    const uint32_t len = readBe32(m, 8);
    CHECK(len <= PROTOCOL_MAX_STRING_LENGTH);
    CHECK_EQUAL(m.size(), 12 + len);
    whole.append(m.data() + 12, len);
    if (m.starts_with("DGBP"))
      ++parts;
    else
      begun = true;
  }
  CHECK(begun);
  CHECK(whole.size() > PROTOCOL_MAX_STRING_LENGTH);
  CHECK_EQUAL(parts, long((whole.size() - 1) / kManifestPartSize));
  const auto manifest = Manifest::parse(whole);
  CHECK(manifest.has_value());
  CHECK_EQUAL(manifest->fileCount(), size_t(files));

  // The root-only preview precedes all manifest parts and data.
  CHECK(!messages.empty());
  CHECK_EQUAL(messages.front().substr(0, 4), std::string("DGPR"));
  const auto &previewMessage = messages.front();
  const auto preview = Manifest::parse(std::string(previewMessage.data() + 12, readBe32(previewMessage, 8)));
  CHECK(preview.has_value());
  CHECK_EQUAL(preview->entries.size(), size_t(1));
  CHECK(preview->entries.front().isDirectory());

  // the receiving side takes a part without complaint
  stream->feed(be32(0x80000001u) + be32(4) + std::string("part"));
  CHECK(proxy.parseMessage(reinterpret_cast<const uint8_t *>("DGBP")));
}

TEST(fileDragStopsOnCancel)
{
  using namespace deskflow::filedrag;
  const test::TempFolder dir;
  const std::string path = dir / "data.bin";
  std::ofstream(path, std::ios::binary) << std::string(kChunkSize * (kWindowChunks + 4), 'x');

  MockEventQueue events;
  auto *stream = new CapturingStream;
  TestProxy1_9 proxy("client", stream, reinterpret_cast<Server *>(0x1), &events);
  stream->take();

  CHECK(proxy.startFileDrag({path}));
  pumpUntil(proxy, stream, "DGDT", kWindowChunks);

  // client: drag ended without a drop
  stream->feed(be32(1));
  stream->feed(std::string(1, static_cast<char>(CancelReason::Dropped)));
  CHECK(proxy.parseMessage(reinterpret_cast<const uint8_t *>("DGCN")));

  // later acks must not restart the transfer
  stream->feed(be32(1) + be32(kWindowChunks));
  CHECK(proxy.parseMessage(reinterpret_cast<const uint8_t *>("DGAK")));
  CHECK_EQUAL(countCode(pumpUntil(proxy, stream, "DGDT", 1), "DGDT"), 0L);

  // nothing to drag
  CHECK(!proxy.startFileDrag({}));
}

TEST(fileDragSendsFolders)
{
  using namespace deskflow::filedrag;
  const test::TempFolder dir;
  const std::filesystem::path root = dir / "Album";
  std::filesystem::create_directories(root / "Sub");
  std::ofstream(root / "a.jpg", std::ios::binary) << "a";
  std::ofstream(root / "Sub" / "b.jpg", std::ios::binary) << "bb";

  MockEventQueue events;
  auto *stream = new CapturingStream;
  TestProxy1_9 proxy("client", stream, reinterpret_cast<Server *>(0x1), &events);
  stream->take();

  CHECK(proxy.startFileDrag({root.string()}));
  const auto codes = pumpUntil(proxy, stream, "DGFE", 2);
  CHECK_EQUAL(codes.front(), std::string("DGPR"));
  CHECK_EQUAL(countCode(codes, "DGPR"), 1L);
  CHECK_EQUAL(countCode(codes, "DGFM"), 1L);
  CHECK_EQUAL(countCode(codes, "DGDT"), 2L); // a.jpg and Sub/b.jpg
  CHECK_EQUAL(countCode(codes, "DGFE"), 2L);
  CHECK_EQUAL(countCode(codes, "DGCN"), 0L);

  // A peer negotiating 1.9/1.10 still gets its original small-folder format.
  auto *legacyStream = new CapturingStream;
  TestProxy1_9 legacy("legacy", legacyStream, reinterpret_cast<Server *>(0x1), &events, false);
  legacyStream->take();
  CHECK(legacy.startFileDrag({root.string()}));
  const auto legacyCodes = pumpUntil(legacy, legacyStream, "DGFE", 2);
  CHECK_EQUAL(legacyCodes.front(), std::string("DGBN"));
  CHECK_EQUAL(countCode(legacyCodes, "DGPR"), 0L);
  CHECK_EQUAL(countCode(legacyCodes, "DGFM"), 0L);
  CHECK_EQUAL(countCode(legacyCodes, "DGFE"), 2L);
}

TEST(fileDragUnreadableFileCancels)
{
  using namespace deskflow::filedrag;
  const test::TempFolder dir;
  const std::string path = dir / "secret.bin";
  std::ofstream(path, std::ios::binary) << "data";
  std::filesystem::permissions(path, std::filesystem::perms::none);

  MockEventQueue events;
  auto *stream = new CapturingStream;
  TestProxy1_9 proxy("client", stream, reinterpret_cast<Server *>(0x1), &events);
  stream->take();

  // the manifest only needs metadata, so the drag still starts...
  CHECK(proxy.startFileDrag({path}));
  // ...and the read failure turns into a cancel instead of an exception
  const auto codes = pumpUntil(proxy, stream, "DGCN", 1);
  CHECK_EQUAL(countCode(codes, "DGCN"), 1L);
  CHECK_EQUAL(countCode(codes, "DGDT"), 0L);
  std::filesystem::permissions(path, std::filesystem::perms::owner_all);
}

TEST(fileDragClientStateAndHandOver)
{
  MockEventQueue events;
  auto *stream = new CapturingStream;
  TestProxy1_9 proxy("client", stream, reinterpret_cast<Server *>(0x1), &events);
  stream->take();

  CHECK(!proxy.isDraggingFiles());

  // client: "files are being dragged here"
  stream->feed(std::string(1, '\x01'));
  CHECK(proxy.parseMessage(reinterpret_cast<const uint8_t *>("DGST")));
  CHECK(proxy.isDraggingFiles());

  // client: "not any more"
  stream->feed(std::string(1, '\x00'));
  CHECK(proxy.parseMessage(reinterpret_cast<const uint8_t *>("DGST")));
  CHECK(!proxy.isDraggingFiles());

  // handing over asks the client for its files and clears the state
  stream->feed(std::string(1, '\x01'));
  CHECK(proxy.parseMessage(reinterpret_cast<const uint8_t *>("DGST")));
  proxy.requestFileDragHandOver();
  CHECK_EQUAL(stream->takeCodes(), std::vector<std::string>{"DGHO"});
  CHECK(!proxy.isDraggingFiles());
}

TEST(fileDragParallelTransfersTakeTurns)
{
  using namespace deskflow::filedrag;
  // a worker thread adds an event for everything it has ready
  struct CountingEventQueue : MockEventQueue
  {
    void addEvent(Event &&) override
    {
      ++count;
    }
    std::atomic<uint32_t> count = 0;
  };

  const test::TempFolder dir;
  const std::string a = dir / "a.bin";
  const std::string b = dir / "b.bin";
  const uint32_t chunksEach = kWindowChunks * 2 + 4;
  std::ofstream(a, std::ios::binary) << std::string(kChunkSize * chunksEach, 'a');
  std::ofstream(b, std::ios::binary) << std::string(kChunkSize * chunksEach, 'b');

  CountingEventQueue events;
  auto *stream = new CapturingStream;
  TestProxy1_9 proxy("client", stream, reinterpret_cast<Server *>(0x1), &events);
  stream->take();

  // collect messages, pumping until the worker threads caught up
  auto pumpMessages = [&](long dataWanted, uint32_t eventsWanted = 0) {
    std::vector<std::string> all;
    for (int i = 0; i < 200; ++i) {
      proxy.pump();
      auto m = stream->takeMessages();
      all.insert(all.end(), m.begin(), m.end());
      if (std::count_if(all.begin(), all.end(), [](const std::string &x) { return x.starts_with("DGDT"); }) >=
              dataWanted &&
          events.count >= eventsWanted)
        break;
      test::wait(std::chrono::milliseconds(5));
    }
    test::wait(std::chrono::milliseconds(20));
    proxy.pump();
    auto m = stream->takeMessages();
    all.insert(all.end(), m.begin(), m.end());
    return all;
  };
  auto dataOf = [](const std::vector<std::string> &msgs, uint32_t id) {
    return std::count_if(msgs.begin(), msgs.end(), [id](const std::string &m) {
      return m.starts_with("DGDT") && readBe32(m, 4) == id;
    });
  };

  CHECK(proxy.startFileDrag({a}));
  auto msgs = pumpMessages(kWindowChunks);
  CHECK_EQUAL(dataOf(msgs, 1), long(kWindowChunks)); // first transfer fills the window

  // a second drag does not cut the first one
  CHECK(proxy.startFileDrag({b}));
  // and is read to its end too: a file list, the chunks and the end for each
  msgs = pumpMessages(0, 2 * (chunksEach + 2));
  CHECK_EQUAL(std::count_if(msgs.begin(), msgs.end(), [](const std::string &m) { return m.starts_with("DGBN"); }), 1L);
  CHECK_EQUAL(dataOf(msgs, 1) + dataOf(msgs, 2), 0L); // window still full
  CHECK_EQUAL(std::count_if(msgs.begin(), msgs.end(), [](const std::string &m) { return m.starts_with("DGCN"); }), 0L);

  // acking the first transfer lets both take turns within the window
  uint32_t sentA = kWindowChunks;
  uint32_t sentB = 0;
  stream->feed(be32(1) + be32(sentA));
  CHECK(proxy.parseMessage(reinterpret_cast<const uint8_t *>("DGAK")));
  msgs = pumpMessages(kWindowChunks);
  const long a1 = dataOf(msgs, 1);
  const long b1 = dataOf(msgs, 2);
  CHECK(a1 > 0 && b1 > 0);
  // a full round acked without delay may have grown the window by one step
  CHECK(a1 + b1 <= long(std::max((kWindowBytes + kWindowStepBytes) / kChunkSize, 2 * kAckEveryChunks)));
  sentA += a1;
  sentB += b1;
  long fileEnds = std::count_if(msgs.begin(), msgs.end(), [](const std::string &m) { return m.starts_with("DGFE"); });

  // keep acking both until everything was sent
  for (int i = 0; i < 100 && (sentA < chunksEach || sentB < chunksEach); ++i) {
    stream->feed(be32(1) + be32(sentA));
    CHECK(proxy.parseMessage(reinterpret_cast<const uint8_t *>("DGAK")));
    stream->feed(be32(2) + be32(sentB));
    CHECK(proxy.parseMessage(reinterpret_cast<const uint8_t *>("DGAK")));
    msgs = pumpMessages(1);
    sentA += dataOf(msgs, 1);
    sentB += dataOf(msgs, 2);
    fileEnds += std::count_if(msgs.begin(), msgs.end(), [](const std::string &m) { return m.starts_with("DGFE"); });
  }
  CHECK_EQUAL(sentA, chunksEach);
  CHECK_EQUAL(sentB, chunksEach);
  CHECK_EQUAL(fileEnds, 2L);
}

TEST(screenLockState_fromOlderClient_isReadAndIgnored)
{
  MockEventQueue events;
  auto *stream = new CapturingStream;
  TestProxy1_10 proxy("client", stream, reinterpret_cast<Server *>(0x1), &events);

  // version 1.5.1, locked, with a token to unlock it
  const std::string token(32, 'a');
  stream->feed('\2' + be32(static_cast<uint32_t>(token.size())) + token + "next");
  CHECK(proxy.parseMessage(reinterpret_cast<const uint8_t *>("LKST")));

  // what the client sent after it is still there
  std::string next(4, ' ');
  stream->read(next.data(), 4);
  CHECK_EQUAL(next, std::string("next"));
}

TEST(trackpadEventMessage)
{
  MockEventQueue events;
  auto *stream = new CapturingStream;
  ClientProxy1_10 proxy("client", stream, reinterpret_cast<Server *>(0x1), &events);
  stream->take();

  // serialized events are binary: zero bytes and high bytes must survive
  std::string sent("\x00\x00\x00\x02gesture\x00\xff\x10\x6d", 15);
  sent.append(900, '\x7f');
  proxy.trackpadEvent(sent);

  const auto messages = stream->takeMessages();
  CHECK_EQUAL(messages.size(), size_t(1));
  const std::string &msg = messages.front();
  CHECK_EQUAL(msg.substr(0, 4), std::string("DTPE"));
  CHECK_EQUAL(readBe32(msg, 4), static_cast<uint32_t>(sent.size()));

  // what the client reads back (ServerProxy1_10 uses the same format)
  CapturingStream reader;
  reader.feed(msg.substr(4));
  std::string received;
  CHECK(ProtocolUtil::readf(&reader, kMsgDTrackpadEvent + 4, &received));
  CHECK_EQUAL(received, sent);
}

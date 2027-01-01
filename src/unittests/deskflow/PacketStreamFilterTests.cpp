/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "arch/Arch.h"
#include "base/Log.h"

#include "FakeEventQueue.h"
#include "deskflow/PacketStreamFilter.h"
#include "io/IStream.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace {

Arch s_arch;
Log s_log;

} // namespace

namespace {

//! The network: a test puts bytes in
class FakeStream : public deskflow::IStream
{
public:
  std::string m_bytes;

  uint32_t read(void *buffer, uint32_t size) override
  {
    size = static_cast<uint32_t>(std::min<size_t>(size, m_bytes.size()));
    std::memcpy(buffer, m_bytes.data(), size);
    m_bytes.erase(0, size);
    return size;
  }
  void close() override
  {
  }
  void write(const void *, uint32_t) override
  {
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
    return const_cast<FakeStream *>(this);
  }
  bool isReady() const override
  {
    return !m_bytes.empty();
  }
  uint32_t getSize() const override
  {
    return static_cast<uint32_t>(m_bytes.size());
  }
};

class Receiver
{
public:
  Receiver() : m_filter(&m_events, &m_stream, false)
  {
    count(EventTypes::StreamInputReady, m_timesReady);
    count(EventTypes::StreamInputShutdown, m_timesShutDown);
    count(EventTypes::StreamInputFormatError, m_errors);
  }

  void arrive(const std::string &bytes)
  {
    m_stream.m_bytes += bytes;
    dispatch(EventTypes::StreamInputReady);
  }

  void shutDown()
  {
    dispatch(EventTypes::StreamInputShutdown);
  }

  //! Up to 100 bytes of the first message, or nothing if none is complete
  std::string read()
  {
    char buffer[100];
    const auto size = m_filter.read(buffer, sizeof(buffer));
    m_events.dispatchAdded();
    return {buffer, size};
  }

  int m_timesReady = 0;
  int m_timesShutDown = 0;
  int m_errors = 0;

private:
  void count(EventTypes type, int &counter)
  {
    m_events.addHandler(type, m_filter.getEventTarget(), [&counter](const auto &) { ++counter; });
  }

  void dispatch(EventTypes type)
  {
    m_events.dispatchEvent(Event(type, m_stream.getEventTarget()));
    m_events.dispatchAdded();
  }

  FakeEventQueue m_events;
  FakeStream m_stream;
  PacketStreamFilter m_filter;
};

//! \p content after its length in four bytes
std::string message(const std::string &content)
{
  return std::string(3, '\0') + static_cast<char>(content.size()) + content;
}

} // namespace

SETUP()
{
  s_arch.init();
}

TEST(read_messageInPieces_waitsForWhole)
{
  Receiver receiver;
  const auto bytes = message("whole");

  for (const auto byte : bytes.substr(0, bytes.size() - 1)) {
    receiver.arrive(std::string(1, byte));
    CHECK_EQUAL(receiver.read(), "");
  }
  CHECK_EQUAL(receiver.m_timesReady, 0);

  receiver.arrive(bytes.substr(bytes.size() - 1));
  CHECK_EQUAL(receiver.m_timesReady, 1);
  CHECK_EQUAL(receiver.read(), "whole");
}

TEST(read_messagesTogether_staySeparate)
{
  Receiver receiver;

  receiver.arrive(message("one") + message("three"));

  CHECK_EQUAL(receiver.read(), "one");
  CHECK_EQUAL(receiver.read(), "three");
  CHECK_EQUAL(receiver.read(), "");
}

TEST(read_tooLongMessage_reportsError)
{
  Receiver receiver;

  // 2 GB: it must not wait for that, nor keep it
  receiver.arrive(std::string("\x7f\xff\xff\xff", 4) + "start");

  CHECK_EQUAL(receiver.m_errors, 1);
  CHECK_EQUAL(receiver.read(), "");
}

TEST(shutdown_messageWaiting_isReadFirst)
{
  Receiver receiver;
  receiver.arrive(message("why it closes"));

  receiver.shutDown();
  CHECK_EQUAL(receiver.m_timesShutDown, 0);

  CHECK_EQUAL(receiver.read(), "why it closes");
  CHECK_EQUAL(receiver.m_timesShutDown, 1);
}

TEST(shutdown_halfMessage_reportsError)
{
  Receiver receiver;
  receiver.arrive(message("cut off").substr(0, 8));

  receiver.shutDown();

  CHECK_EQUAL(receiver.m_errors, 1);
  CHECK_EQUAL(receiver.m_timesShutDown, 1);
  CHECK_EQUAL(receiver.read(), "");
}

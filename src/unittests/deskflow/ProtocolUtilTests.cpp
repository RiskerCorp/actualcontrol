/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "arch/Arch.h"
#include "base/Log.h"

#include "deskflow/DeskflowException.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "io/IStream.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace {

Arch s_arch;
Log s_log;

} // namespace

namespace {

class StringStream : public deskflow::IStream
{
public:
  explicit StringStream(const std::string &data) : m_data(data)
  {
  }

  void close() override
  {
  }
  uint32_t read(void *buffer, uint32_t size) override
  {
    size = static_cast<uint32_t>(std::min<size_t>(size, m_data.size() - m_position));
    if (buffer != nullptr) {
      std::memcpy(buffer, m_data.data() + m_position, size);
    }
    m_position += size;
    return size;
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
    return const_cast<StringStream *>(this);
  }
  bool isReady() const override
  {
    return m_position < m_data.size();
  }
  uint32_t getSize() const override
  {
    return static_cast<uint32_t>(m_data.size() - m_position);
  }

private:
  std::string m_data;
  size_t m_position = 0;
};

std::string stringLength(uint32_t length)
{
  return {
      static_cast<char>(length >> 24), static_cast<char>(length >> 16), static_cast<char>(length >> 8),
      static_cast<char>(length)
  };
}

} // namespace

SETUP()
{
  s_arch.init();
}

TEST(readf_stringAtLimit_isRead)
{
  const std::string text(PROTOCOL_MAX_STRING_LENGTH, 'x');
  StringStream stream(stringLength(PROTOCOL_MAX_STRING_LENGTH) + text);

  std::string result;
  CHECK(ProtocolUtil::readf(&stream, "%s", &result));
  CHECK(result == text);
}

TEST(readf_stringBeyondLimit_isRefused)
{
  struct Case
  {
    const char *name;
    uint32_t length;
  };
  const Case cases[] = {
      {"one byte over", PROTOCOL_MAX_STRING_LENGTH + 1},
      {"largest", UINT32_MAX},
  };
  for (const auto &[caseName, length] : cases) {
    const test::Case named(caseName);
    // refused on its length alone, before room is made for the text
    StringStream stream(stringLength(length) + "text");
    std::string result;
    CHECK_THROWS(BadClientException, ProtocolUtil::readf(&stream, "%s", &result));
    CHECK_EQUAL(stream.getSize(), 4u);
  }
}

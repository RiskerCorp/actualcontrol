/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2015 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "base/Log.h"

#include "deskflow/ClipboardChunk.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "io/IStream.h"

#include <algorithm>
#include <cstring>
#include <deque>

namespace {

Log s_log;

} // namespace

namespace {

class MemoryStream : public deskflow::IStream
{
public:
  void push(const std::string &bytes)
  {
    m_queue.push_back(bytes);
  }

  void close() override
  {
    m_queue.clear();
    m_inputShutdown = true;
  }

  uint32_t read(void *buffer, uint32_t n) override
  {
    if (m_inputShutdown || m_queue.empty() || n == 0) {
      return 0;
    }

    auto &front = m_queue.front();
    const size_t take = std::min(static_cast<size_t>(n), front.size());
    if (buffer != nullptr) {
      std::memcpy(buffer, front.data(), take);
    }

    front.erase(0, take);
    if (front.empty()) {
      m_queue.pop_front();
    }

    return static_cast<uint32_t>(take);
  }

  void write(const void *, uint32_t) override
  {
  }

  void flush() override
  {
  }

  void shutdownInput() override
  {
    close();
  }

  void shutdownOutput() override
  {
  }

  void *getEventTarget() const override
  {
    return const_cast<MemoryStream *>(this);
  }

  bool isReady() const override
  {
    return !m_inputShutdown && !m_queue.empty();
  }

  uint32_t getSize() const override
  {
    size_t total = 0;
    for (const auto &chunk : m_queue) {
      total += chunk.size();
    }
    return static_cast<uint32_t>(std::min<size_t>(total, UINT32_MAX));
  }

private:
  std::deque<std::string> m_queue;
  bool m_inputShutdown = false;
};

class BufferWriteStream : public deskflow::IStream
{
public:
  const std::string &str() const
  {
    return m_buffer;
  }

  void close() override
  {
    m_outputShutdown = true;
  }

  uint32_t read(void *, uint32_t) override
  {
    return 0;
  }

  void write(const void *buffer, uint32_t n) override
  {
    if (!m_outputShutdown && n != 0) {
      m_buffer.append(static_cast<const char *>(buffer), n);
    }
  }

  void flush() override
  {
  }

  void shutdownInput() override
  {
  }

  void shutdownOutput() override
  {
    m_outputShutdown = true;
  }

  void *getEventTarget() const override
  {
    return const_cast<BufferWriteStream *>(this);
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
  bool m_outputShutdown = false;
};

std::string encodeClipboardMsg(ClipboardID id, uint32_t seq, uint8_t mark, const std::string &data)
{
  BufferWriteStream stream;
  auto payload = data;
  ProtocolUtil::writef(&stream, kMsgDClipboard + 4, id, seq, mark, &payload);
  return stream.str();
}

} // namespace

SETUP()
{
  s_log.setFilter(LogLevel::Level::Debug);
}

TEST(startFormatData)
{
  ClipboardID id = 0;
  uint32_t sequence = 0;
  std::string mockDataSize("10");
  ClipboardChunk *chunk = ClipboardChunk::start(id, sequence, mockDataSize);
  uint32_t temp_m_chunk;
  memcpy(&temp_m_chunk, &(chunk->m_chunk[1]), 4);

  CHECK_EQUAL(chunk->m_chunk[0], id);
  CHECK_EQUAL(temp_m_chunk, sequence);
  CHECK_EQUAL(chunk->m_chunk[5], ChunkType::DataStart);
  CHECK_EQUAL(chunk->m_chunk[6], '1');
  CHECK_EQUAL(chunk->m_chunk[7], '0');
  CHECK_EQUAL(chunk->m_chunk[8], '\0');
  delete chunk;
}

TEST(formatDataChunk)
{
  ClipboardID id = 0;
  uint32_t sequence = 1;
  uint32_t temp_m_chunk;
  std::string mockData("mock data");
  ClipboardChunk *chunk = ClipboardChunk::data(id, sequence, mockData);
  memcpy(&temp_m_chunk, &chunk->m_chunk[1], 4);

  CHECK_EQUAL(chunk->m_chunk[0], id);
  CHECK_EQUAL(temp_m_chunk, sequence);
  CHECK_EQUAL(chunk->m_chunk[5], ChunkType::DataChunk);
  CHECK_EQUAL(chunk->m_chunk[6], 'm');
  CHECK_EQUAL(chunk->m_chunk[7], 'o');
  CHECK_EQUAL(chunk->m_chunk[8], 'c');
  CHECK_EQUAL(chunk->m_chunk[9], 'k');
  CHECK_EQUAL(chunk->m_chunk[10], ' ');
  CHECK_EQUAL(chunk->m_chunk[11], 'd');
  CHECK_EQUAL(chunk->m_chunk[12], 'a');
  CHECK_EQUAL(chunk->m_chunk[13], 't');
  CHECK_EQUAL(chunk->m_chunk[14], 'a');
  CHECK_EQUAL(chunk->m_chunk[15], '\0');

  delete chunk;
}

TEST(endFormatData)
{
  ClipboardID id = 1;
  uint32_t sequence = 1;
  uint32_t temp_m_chunk;
  ClipboardChunk *chunk = ClipboardChunk::end(id, sequence);
  memcpy(&temp_m_chunk, &chunk->m_chunk[1], 4);

  CHECK_EQUAL(chunk->m_chunk[0], id);
  CHECK_EQUAL(temp_m_chunk, sequence);
  CHECK_EQUAL(chunk->m_chunk[5], ChunkType::DataEnd);
  CHECK_EQUAL(chunk->m_chunk[6], '\0');

  delete chunk;
}

TEST(assembleAllowsDataAtExpectedSizeAndLimit)
{
  MemoryStream stream;
  stream.push(encodeClipboardMsg(0, 7, ChunkType::DataStart, "4"));
  stream.push(encodeClipboardMsg(0, 7, ChunkType::DataChunk, "AB"));
  stream.push(encodeClipboardMsg(0, 7, ChunkType::DataChunk, "CD"));
  stream.push(encodeClipboardMsg(0, 7, ChunkType::DataEnd, ""));

  std::string cached;
  ClipboardID id = kClipboardEnd;
  uint32_t seq = 0;
  ClipboardChunkAssemblyState state;

  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::Started);
  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::InProgress);
  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::InProgress);
  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::Finished);

  CHECK_EQUAL(cached, std::string("ABCD"));
  CHECK_EQUAL(id, static_cast<ClipboardID>(0));
  CHECK_EQUAL(seq, static_cast<uint32_t>(7));
  CHECK_EQUAL(ClipboardChunk::getExpectedSize(state), static_cast<size_t>(4));
  CHECK(!state.active);
}

TEST(assembleRejectsDataBeyondExpectedSize)
{
  MemoryStream stream;
  stream.push(encodeClipboardMsg(0, 7, ChunkType::DataStart, "1"));
  stream.push(encodeClipboardMsg(0, 7, ChunkType::DataChunk, "AA"));

  std::string cached;
  ClipboardID id = kClipboardEnd;
  uint32_t seq = 0;
  ClipboardChunkAssemblyState state;

  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 1024), TransferState::Started);
  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 1024), TransferState::Error);
  CHECK(cached.empty());
  CHECK_EQUAL(ClipboardChunk::getExpectedSize(state), static_cast<size_t>(0));
  CHECK(!state.active);
}

TEST(assembleRefusesExpectedSizeBeyondLimit)
{
  MemoryStream stream;
  stream.push(encodeClipboardMsg(0, 7, ChunkType::DataStart, "8"));

  std::string cached;
  ClipboardID id = kClipboardEnd;
  uint32_t seq = 0;
  ClipboardChunkAssemblyState state;

  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::Oversize);
  CHECK(cached.empty());
}

TEST(assembleDiscardsOversizeTransferThenAcceptsNext)
{
  MemoryStream stream;
  stream.push(encodeClipboardMsg(0, 7, ChunkType::DataStart, "8"));
  stream.push(encodeClipboardMsg(0, 7, ChunkType::DataChunk, "ABCD"));
  stream.push(encodeClipboardMsg(0, 7, ChunkType::DataChunk, "EFGH"));
  stream.push(encodeClipboardMsg(0, 7, ChunkType::DataEnd, ""));
  stream.push(encodeClipboardMsg(0, 8, ChunkType::DataStart, "4"));
  stream.push(encodeClipboardMsg(0, 8, ChunkType::DataChunk, "WXYZ"));
  stream.push(encodeClipboardMsg(0, 8, ChunkType::DataEnd, ""));

  std::string cached;
  ClipboardID id = kClipboardEnd;
  uint32_t seq = 0;
  ClipboardChunkAssemblyState state;

  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::Oversize);
  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::Oversize);
  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::Oversize);
  CHECK(cached.empty());
  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::Oversize);
  CHECK(cached.empty());
  CHECK(!state.active);

  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::Started);
  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::InProgress);
  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::Finished);
  CHECK_EQUAL(cached, std::string("WXYZ"));
  CHECK_EQUAL(seq, static_cast<uint32_t>(8));
}

TEST(assembleAcceptsStartDuringOversizeTransfer)
{
  MemoryStream stream;
  stream.push(encodeClipboardMsg(0, 7, ChunkType::DataStart, "8"));
  stream.push(encodeClipboardMsg(0, 7, ChunkType::DataChunk, "ABCD"));
  stream.push(encodeClipboardMsg(0, 8, ChunkType::DataStart, "4"));
  stream.push(encodeClipboardMsg(0, 8, ChunkType::DataChunk, "WXYZ"));
  stream.push(encodeClipboardMsg(0, 8, ChunkType::DataEnd, ""));

  std::string cached;
  ClipboardID id = kClipboardEnd;
  uint32_t seq = 0;
  ClipboardChunkAssemblyState state;

  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::Oversize);
  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::Oversize);
  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::Started);
  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::InProgress);
  CHECK_EQUAL(ClipboardChunk::assemble(&stream, cached, id, seq, state, 4), TransferState::Finished);
  CHECK_EQUAL(cached, std::string("WXYZ"));
}

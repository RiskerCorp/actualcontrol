/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <cstdint>

/**
 * @defgroup protocol_constants Protocol Constants
 * @brief Core protocol version and configuration constants
 * @{
 */

/**
 * @brief Protocol major version number
 *
 * The major version indicates fundamental protocol compatibility.
 * Clients and servers with different major versions cannot communicate.
 *
 * @since Protocol version 1.0
 */
static const int16_t kProtocolMajorVersion = 1;

/**
 * @brief Protocol minor version number
 *
 * The minor version indicates feature availability within the same major version.
 * Higher minor versions are backward compatible with lower minor versions.
 *
 * @note When incrementing the minor version, the Deskflow application version should also increment
 * @since Protocol version 1.0
 */
static const int16_t kProtocolMinorVersion = 14;

/**
 * @brief Default TCP port for Deskflow connections
 *
 * Clients connect to this port on the server by default.
 * Can be overridden in configuration.
 *
 * @since Protocol version 1.0
 */
static const uint16_t kDefaultPort = 24800;

/**
 * @brief Maximum length for client greeting message
 *
 * Limits the size of the hello message sent by clients during handshake.
 * Prevents memory exhaustion attacks during connection establishment.
 *
 * @since Protocol version 1.0
 */
static const uint32_t kMaxHelloLength = 1024;

/**
 * @brief Keep-alive message interval in seconds
 *
 * Time between kMsgCKeepAlive messages sent by the server.
 * A non-positive value disables keep-alives.
 * This is the default rate that can be overridden using options.
 *
 * @see kMsgCKeepAlive
 * @since Protocol version 1.3
 */
static const double kKeepAliveRate = 3.0;

/**
 * @brief Keep-alive timeout threshold
 *
 * Number of consecutive missed kMsgCKeepAlive messages that indicates
 * a connection problem. After this many missed messages, the connection
 * is considered dead and will be terminated.
 *
 * @see kMsgCKeepAlive
 * @since Protocol version 1.3
 */
static const double kKeepAlivesUntilDeath = 3.0;

/**
 * @brief Obsolete heartbeat rate (deprecated)
 *
 * @deprecated Since protocol version 1.3, replaced by keep-alive mechanism
 * @see kKeepAliveRate
 */
static const double kHeartRate = -1.0;

/**
 * @brief Obsolete heartbeat timeout (deprecated)
 *
 * @deprecated Since protocol version 1.3, replaced by keep-alive mechanism
 * @see kKeepAlivesUntilDeath
 */
static const double kHeartBeatsUntilDeath = 3.0;

/**
 * @brief Maximum allowed message length
 *
 * Messages exceeding this size indicate a likely protocol error.
 * Such messages are not parsed and cause connection termination.
 * This prevents memory exhaustion attacks.
 *
 * @note Clipboard messages are separately limited to 32KB chunks
 * @since Protocol version 1.0
 */
static constexpr uint32_t PROTOCOL_MAX_MESSAGE_LENGTH = 4 * 1024 * 1024;

/**
 * @brief Maximum allowed list length in protocol messages
 *
 * Limits the size of lists (arrays) in protocol messages to prevent
 * memory exhaustion attacks.
 *
 * @since Protocol version 1.0
 */
static constexpr uint32_t PROTOCOL_MAX_LIST_LENGTH = 1024 * 1024;

/**
 * @brief Maximum allowed string length in protocol messages
 *
 * Limits the size of strings in protocol messages to prevent
 * memory exhaustion attacks.
 *
 * @since Protocol version 1.0
 */
static constexpr uint32_t PROTOCOL_MAX_STRING_LENGTH = 1024 * 1024;

/** @} */ // end of protocol_constants group

/**
 * @defgroup protocol_enums Protocol Enumerations
 * @brief Enumeration types used in protocol messages
 * @{
 */

/**
 * @brief File transfer data chunk types
 *
 * Used in kMsgDFileTransfer messages to indicate the type of data
 * being transferred in each chunk. Used in clipboard operations.
 *
 * @since Protocol version 1.5
 */
struct ChunkType
{
  inline static const auto DataStart = 1; ///< Start of transfer (contains file size)
  inline static const auto DataChunk = 2; ///< Data chunk (contains file content)
  inline static const auto DataEnd = 3;   ///< End of transfer (transfer complete)
};

/**
 * @brief Data reception state codes
 *
 * Used internally to track the state of data reception
 * during clipboard operations.
 *
 * @since Protocol version 1.5
 */
enum class TransferState : uint8_t
{
  Started,    ///< Reception started
  InProgress, ///< Reception in progress
  Finished,   ///< Reception completed successfully
  Oversize,   ///< Declared size over the limit, chunks are discarded
  Error       ///< Reception failed with error
};

/** @} */ // end of protocol_enums group

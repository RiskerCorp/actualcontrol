/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

/**
 * @defgroup protocol_handshake Handshake Messages
 * @ingroup protocol_messages
 * @brief Connection establishment and version negotiation
 * @{
 */

/**
 * @brief Server hello message
 *
 * **Direction**: Primary → Secondary
 * **Format**: `"%7s%2i%2i"`
 * **Parameters**:
 * - `$1`: Protocol name (7 bytes, fixed-size) - A fixed-size field for the protocol
 *   identifier, used for backward compatibility. The supported values are "Synergy" or
 *   "Barrier". "Barrier" is the default protocol name, while "Synergy" is used only
 *   for backwards compatibility. This is an exception to the standard length-prefixed string format.
 * - `$2`: Server major version number (2 bytes)
 * - `$3`: Server minor version number (2 bytes)
 *
 * **Example**:
 *
 *  Barrier protocol, version 1.8
 * ```
 * "Barrier\x00\x01\x00\x08"
 * ```
 *
 * This is the first message sent by the server after a client connects.
 * The client uses this to determine protocol compatibility.
 *
 * @see kMsgHelloBack
 * @since Protocol version 1.0
 */
extern const char *const kMsgHello;

/**
 * @brief Format string for server hello message arguments
 *
 * **Format**: `"%2i%2i"`
 * **Parameters**:
 * - `$1`: Server major version number (2 bytes)
 * - `$2`: Server minor version number (2 bytes)
 *
 * Used as part of dynamic hello message construction.
 *
 * @see kMsgHello
 * @since Protocol version 1.0
 */
extern const char *const kMsgHelloArgs;

/**
 * @brief Client hello response message
 *
 * **Direction**: Secondary → Primary
 * **Format**: `"%7s%2i%2i%s"`
 * **Parameters**:
 * - `$1`: Protocol name (7 bytes, fixed-size) - A fixed-size field for the protocol
 *   identifier, which must match the server's. The supported values are "Synergy" or
 *   "Barrier". "Barrier" is the default protocol name, while "Synergy" is used only
 *   for backwards compatibility. This is an exception to the standard length-prefixed string format.
 * - `$2`: Client major version number (2 bytes)
 * - `$3`: Client minor version number (2 bytes)
 * - `$4`: Client name (string) - A standard length-prefixed string.
 *
 * **Example**:
 *
 * Barrier protocol, version 1.8, client name "workstation"
 * ```
 * "Barrier\x00\x01\x00\x08\x00\x00\x00\x0Bworkstation"
 * ```
 *
 * Sent by the client in response to kMsgHello. After this exchange,
 * both sides negotiate to use the minimum supported protocol version.
 *
 * @see kMsgHello
 * @since Protocol version 1.0
 */
extern const char *const kMsgHelloBack;

/**
 * @brief Format string for client hello response arguments
 *
 * **Format**: `"%2i%2i%s"`
 * **Parameters**:
 * - `$1`: Client major version number (2 bytes)
 * - `$2`: Client minor version number (2 bytes)
 * - `$3`: Client name (string)
 *
 * Used as part of dynamic hello message construction.
 *
 * @see kMsgHelloBack
 * @since Protocol version 1.0
 */
extern const char *const kMsgHelloBackArgs;

/** @} */ // end of protocol_handshake group

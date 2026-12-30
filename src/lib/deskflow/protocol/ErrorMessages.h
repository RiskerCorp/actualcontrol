/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

/**
 * @defgroup protocol_errors Error Messages
 * @ingroup protocol_messages
 * @brief Protocol error and failure notifications
 * @{
 */

/**
 * @brief Incompatible protocol versions
 *
 * **Message Code**: `"EICV"`
 * **Direction**: Primary → Secondary
 * **Format**: `"EICV%2i%2i"`
 * **Parameters**:
 * - `$1`: Primary major version (2 bytes)
 * - `$2`: Primary minor version (2 bytes)
 *
 * **Example**:
 *
 * Server is version 1.8
 * ```
 * "EICV\x00\x01\x00\x08"
 * ```
 *
 * Sent when the client and server have incompatible protocol versions.
 * This typically occurs when:
 * - Major versions differ (fundamental incompatibility)
 * - Server requires newer features than client supports
 *
 * After sending this message, the server will disconnect the client.
 * The client should display an appropriate error message to the user.
 *
 * @since Protocol version 1.0
 */
extern const char *const kMsgEIncompatible;

/**
 * @brief Client name already in use
 *
 * **Message Code**: `"EBSY"`
 * **Direction**: Primary → Secondary
 * **Format**: No parameters
 *
 * Sent when the client name provided during connection is already
 * in use by another connected client. Client names must be unique
 * within a Deskflow network.
 *
 * After receiving this message, the client should:
 * 1. Disconnect from the server
 * 2. Inform the user of the name conflict
 * 3. Allow the user to choose a different name
 * 4. Retry connection with the new name
 *
 * @since Protocol version 1.0
 */
extern const char *const kMsgEBusy;

/**
 * @brief Unknown client name
 *
 * **Message Code**: `"EUNK"`
 * **Direction**: Primary → Secondary
 * **Format**: No parameters
 *
 * Sent when the client name provided during connection is not
 * found in the server's computer configuration map. This means
 * the server doesn't know about this client.
 *
 * This can happen when:
 * - Client name is misspelled
 * - Server configuration doesn't include this client
 * - Client is connecting to wrong server
 *
 * The client should inform the user and check:
 * - Client name spelling
 * - Server configuration
 * - Network connectivity to correct server
 *
 * @since Protocol version 1.0
 */
extern const char *const kMsgEUnknown;

/**
 * @brief Protocol violation
 *
 * **Message Code**: `"EBAD"`
 * **Direction**: Primary → Secondary
 * **Format**: No parameters
 *
 * Sent when the client violates the protocol in some way.
 * This can include:
 * - Sending malformed messages
 * - Sending messages in wrong order
 * - Sending unexpected message types
 * - Exceeding protocol limits
 *
 * After sending this message, the server will immediately
 * disconnect the client. This indicates a serious protocol
 * error that cannot be recovered from.
 *
 * **Common Causes**:
 * - Implementation bugs in client
 * - Corrupted network data
 * - Version mismatch not caught earlier
 * - Malicious or broken client
 *
 * @since Protocol version 1.0
 */
extern const char *const kMsgEBad;

/** @} */ // end of protocol_errors group

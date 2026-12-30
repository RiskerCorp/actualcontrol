/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

/**
 * @defgroup protocol_info Information Messages
 * @ingroup protocol_data
 * @brief Computer information and configuration messages
 * @{
 */

/**
 * @brief Client computer information
 *
 * **Message Code**: `"DINF"`
 * **Direction**: Secondary → Primary
 * **Format**: `"DINF%2i%2i%2i%2i%2i%2i%2i"`
 * **Parameters**:
 * - `$1`: Left edge coordinate (2 bytes, signed)
 * - `$2`: Top edge coordinate (2 bytes, signed)
 * - `$3`: Computer width in pixels (2 bytes, unsigned)
 * - `$4`: Computer height in pixels (2 bytes, unsigned)
 * - `$5`: Warp zone size (2 bytes, obsolete)
 * - `$6`: Mouse X position (2 bytes, signed)
 * - `$7`: Mouse Y position (2 bytes, signed)
 *
 * **Example**:
 *
 * Computer at (0,0), 1920x1080, mouse at (400,300)
 * ```
 * "DINF\x00\x00\x00\x00\x07\x80\x04\x38\x00\x00\x01\x90\x01\x2C"
 * ```
 *
 * **When to Send**:
 * 1. In response to kMsgQInfo query
 * 2. When computer resolution changes
 * 3. During initial connection setup
 *
 * **Resolution Change Protocol**:
 * When sending due to resolution change, the secondary should:
 * 1. Send kMsgDInfo with new dimensions
 * 2. Ignore kMsgDMouseMove until receiving kMsgCInfoAck
 * 3. This prevents mouse movement outside the new computer area
 *
 * @see kMsgQInfo, kMsgCInfoAck
 * @since Protocol version 1.0
 */
extern const char *const kMsgDInfo;

/**
 * @brief Set client options
 *
 * **Message Code**: `"DSOP"`
 * **Direction**: Primary → Secondary
 * **Format**: `"DSOP%4I"`
 * **Parameters**:
 * - `$1`: Option/value pairs (4-byte integer list)
 *
 * **Example**:
 *
 * ```
 * "DSOP\x00\x00\x00\x02\x00\x00\x00\x01\x00\x00\x00\x01\x00\x00\x00\x02\x00\x00\x00\x00"
 * 2 pairs: option 1 = value 1, option 2 = value 0
 * ```
 *
 * Sets configuration options on the client. Options are sent as
 * alternating option ID and value pairs. The client should apply
 * these settings to modify its behavior.
 *
 * @see kMsgCResetOptions
 * @since Protocol version 1.0
 */
extern const char *const kMsgDSetOptions;

/** @} */ // end of protocol_info group

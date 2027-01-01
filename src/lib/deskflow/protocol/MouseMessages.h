/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

/**
 * @defgroup protocol_mouse Mouse Messages
 * @ingroup protocol_data
 * @brief Mouse input event messages
 * @{
 */

/**
 * @brief Mouse button press event
 *
 * **Message Code**: `"DMDN"`
 * **Direction**: Primary → Secondary
 * **Format**: `"DMDN%1i"`
 * **Parameters**:
 * - `$1`: ButtonID (1 byte) - Mouse button identifier
 *
 * **Examples**:
 *
 * Left mouse button pressed
 * ```
 * "DMDN\x01"
 * ```
 *
 * Right mouse button pressed
 * ```
 * "DMDN\x02"
 * ```
 *
 * Middle mouse button pressed
 * ```
 * "DMDN\x03"
 * ```
 *
 * **Button IDs**:
 * - `1`: Left button
 * - `2`: Right button
 * - `3`: Middle button
 * - `4+`: Additional buttons (side buttons, etc.)
 *
 * @see kMsgDMouseUp
 * @since Protocol version 1.0
 */
extern const char *const kMsgDMouseDown;

/**
 * @brief Mouse button release event
 *
 * **Message Code**: `"DMUP"`
 * **Direction**: Primary → Secondary
 * **Format**: `"DMUP%1i"`
 * **Parameters**:
 * - `$1`: ButtonID (1 byte) - Mouse button identifier
 *
 * **Example**:
 *
 * Left mouse button released
 * ```
 * "DMUP\x01"
 * ```
 *
 * Button IDs are the same as for kMsgDMouseDown.
 *
 * @see kMsgDMouseDown
 * @since Protocol version 1.0
 */
extern const char *const kMsgDMouseUp;

/**
 * @brief Absolute mouse movement
 *
 * **Message Code**: `"DMMV"`
 * **Direction**: Primary → Secondary
 * **Format**: `"DMMV%2i%2i"`
 * **Parameters**:
 * - `$1`: X coordinate (2 bytes, signed) - Absolute computer position
 * - `$2`: Y coordinate (2 bytes, signed) - Absolute computer position
 *
 * **Example**:
 *
 * Move to (400, 300)
 * ```
 * "DMMV\x01\x90\x01\x2C"
 * ```
 *
 * Coordinates are absolute positions on the secondary computer.
 * The origin (0,0) is typically the top-left corner.
 *
 * @see kMsgDMouseRelMove
 * @since Protocol version 1.0
 */
extern const char *const kMsgDMouseMove;

/**
 * @brief Relative mouse movement
 *
 * **Message Code**: `"DMRM"`
 * **Direction**: Primary → Secondary
 * **Format**: `"DMRM%2i%2i"`
 * **Parameters**:
 * - `$1`: X delta (2 bytes, signed) - Horizontal movement
 * - `$2`: Y delta (2 bytes, signed) - Vertical movement
 *
 * **Example**:
 *
 * Move right 10, up 10 pixels
 * ```
 * "DMRM\x00\x0A\xFF\xF6"
 * ```
 *
 * Relative movement is useful for:
 * - High-precision input devices
 * - Gaming applications
 * - When absolute positioning is not desired
 *
 * @see kMsgDMouseMove
 * @since Protocol version 1.2
 */
extern const char *const kMsgDMouseRelMove;

/**
 * @brief Mouse wheel scroll event
 *
 * **Message Code**: `"DMWM"`
 * **Direction**: Primary → Secondary
 * **Format**: `"DMWM%2i%2i"`
 * **Parameters**:
 * - `$1`: X delta (2 bytes, signed) - Horizontal scroll
 * - `$2`: Y delta (2 bytes, signed) - Vertical scroll
 *
 * **Example**:
 *
 * Scroll up one tick (+120)
 * ```
 * "DMWM\x00\x00\x00\x78"
 * ```
 *
 * Scroll down one tick (-120)
 * ```
 * "DMWM\x00\x00\xFF\x88"
 * ```
 *
 * Scroll right one tick (+120)
 * ```
 * "DMWM\x00\x78\x00\x00"
 * ```
 *
 * **Scroll Values**:
 * - `+120`: One tick forward (away from user) or right
 * - `-120`: One tick backward (toward user) or left
 * - Values are typically multiples of 120
 *
 * **Directions**:
 * - **Vertical**: Positive = up/away, Negative = down/toward
 * - **Horizontal**: Positive = right, Negative = left
 *
 * @see kMsgDMouseWheel1_0
 * @since Protocol version 1.3
 */
extern const char *const kMsgDMouseWheel;

/**
 * @brief Mouse wheel scroll event (legacy v1.0-1.2)
 *
 * **Message Code**: `"DMWM"`
 * **Direction**: Primary → Secondary
 * **Format**: `"DMWM%2i"`
 * **Parameters**:
 * - `$1`: Y delta (2 bytes, signed) - Vertical scroll only
 *
 * Legacy version that only supports vertical scrolling.
 * Used when communicating with protocol versions 1.0-1.2.
 *
 * @deprecated Use kMsgDMouseWheel for protocol version 1.3+
 * @see kMsgDMouseWheel
 * @since Protocol version 1.0
 */
extern const char *const kMsgDMouseWheel1_0;

/** @} */ // end of protocol_mouse group

/**
 * @defgroup protocol_gestures Trackpad Gesture Messages
 * @ingroup protocol_data
 * @brief Forwarding of system trackpad gestures
 * @{
 */

/**
 * @brief Trackpad gesture event
 *
 * **Message Code**: `"DTPE"`
 * **Direction**: Primary → Secondary
 * **Format**: `"DTPE%s"`
 * **Parameters**:
 * - `$1`: the event as serialized by the primary's platform (macOS:
 *   CGEventCreateData)
 *
 * Sent for each event of a trackpad gesture made on the primary while a
 * secondary is active: dock swipes (Spaces, Mission Control, App Exposé,
 * Launchpad), application pinch, rotation, smart zoom (two-finger
 * double-tap), the Notification Center edge swipe, and trackpad scrolls with
 * their scroll and momentum phases (smooth scrolling, rubber-banding and
 * two-finger swipes between pages). A secondary on the same platform posts it
 * unchanged; others ignore it. A secondary older than 1.10 gets the scrolls
 * as ordinary wheel messages instead.
 *
 * Since 1.14 the scrolls of a mouse wheel go this way too, so that they go as
 * far on the secondary as on the primary: a wheel message has whole lines only,
 * while macOS makes a tenth of a line of a slow notch. Older secondaries
 * ignore such an event, and get a wheel message.
 *
 * @since Protocol version 1.10
 */
extern const char *const kMsgDTrackpadEvent;

/** @} */ // end of protocol_gestures group

/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

/**
 * @defgroup protocol_unlock Screen Unlock Messages
 * @ingroup protocol_data
 * @brief Unlocking a locked client after Touch ID on the server
 * @{
 */

/**
 * @brief Screen lock state of the secondary
 *
 * **Message Code**: `"LKST"`
 * **Direction**: Secondary → Primary
 * **Format**: `"LKST%1i%s"`
 * - `$1`: 0 unlocked, 1 locked, 2 locked and unlockable from the server
 * - `$2`: one-time token for state 2, empty otherwise
 *
 * Sent when the state changes. A client is unlockable only over TLS and
 * after its user stored the login password in its own Keychain; the
 * password never crosses the network.
 *
 * @since Protocol version 1.13
 */
extern const char *const kMsgDScreenLockState;

/**
 * @brief Unlock the secondary's screen
 *
 * **Message Code**: `"ULCK"`
 * **Direction**: Primary → Secondary
 * **Format**: `"ULCK%s"`
 * - `$1`: the token of the last kMsgDScreenLockState
 *
 * Sent after the user authenticated with Touch ID on the primary. The
 * secondary types its stored password into its lock screen if the token
 * matches and it is still locked; a token is used once.
 *
 * @since Protocol version 1.13
 */
extern const char *const kMsgCScreenUnlock;

/** @} */ // end of protocol_unlock group

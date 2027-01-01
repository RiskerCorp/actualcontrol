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
 * @defgroup protocol_system System Messages
 * @ingroup protocol_data
 * @brief System-level notifications and synchronization
 * @{
 */

/**
 * @brief Secure input notification (macOS)
 *
 * **Message Code**: `"SECN"`
 * **Direction**: Primary → Secondary
 * **Format**: `"SECN%s"`
 * **Parameters**:
 * - `$1`: Application name (string) - App requesting secure input
 *
 * **Example**:
 *
 * Terminal app is requesting secure input
 * ```
 * "SECN\x00\x00\x00\x08Terminal"
 * ```
 *
 * Notifies the secondary computer when an application on the primary
 * requests secure input mode. This is primarily a macOS feature
 * where certain applications (like password fields) can request
 * exclusive keyboard access.
 *
 * The secondary can use this information to:
 * - Display security warnings to the user
 * - Temporarily disable input forwarding
 * - Show which application is requesting secure input
 *
 * @since Protocol version 1.7
 */
extern const char *const kMsgDSecureInputNotification;

/**
 * @brief Language synchronization
 *
 * **Message Code**: `"LSYN"`
 * **Direction**: Primary → Secondary
 * **Format**: `"LSYN%s"`
 * **Parameters**:
 * - `$1`: Language list (string) - Available server languages
 *
 * **Example**:
 *
 * Server supports English, French, German, Spanish
 * ```
 * "LSYN\x00\x00\x00\x0Ben,fr,de,es"
 * ```
 *
 * Synchronizes keyboard language/layout information between
 * primary and secondary computers. Helps ensure proper character
 * mapping when different keyboard layouts are used.
 *
 * **Language Format**:
 * - Comma-separated list of language codes
 * - Uses standard ISO 639-1 language codes
 * - Primary language listed first
 *
 * @since Protocol version 1.8
 */
extern const char *const kMsgDLanguageSynchronisation;

/**
 * @brief Screen lock state of the secondary (no longer sent)
 *
 * **Message Code**: `"LKST"`
 * **Direction**: Secondary → Primary
 * **Format**: `"LKST%1i%s"`
 *
 * Clients up to Actual Control 1.5.1 send it when their screen is locked or
 * unlocked. The primary reads it and does nothing with it.
 *
 * @since Protocol version 1.13
 */
extern const char *const kMsgDScreenLockState;

/** @} */ // end of protocol_system group

/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

/**
 * @defgroup protocol_queries Query Messages
 * @ingroup protocol_messages
 * @brief Information request messages
 * @{
 */

/**
 * @brief Query computer information
 *
 * **Message Code**: `"QINF"`
 * **Direction**: Primary → Secondary
 * **Format**: No parameters
 *
 * Requests the secondary computer to send its current computer information.
 * The client should respond with a kMsgDInfo message containing:
 * - Computer dimensions and position
 * - Current mouse position
 * - Other computer-related data
 *
 * This is typically sent:
 * - During initial connection setup
 * - When the server needs updated computer information
 * - After configuration changes
 *
 * @see kMsgDInfo, kMsgCInfoAck
 * @since Protocol version 1.0
 */
extern const char *const kMsgQInfo;

/** @} */ // end of protocol_queries group

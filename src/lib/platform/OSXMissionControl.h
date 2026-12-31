/*
 * Actual Control -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

namespace deskflow::osx::missioncontrol {

//! Is Mission Control open? A Dock that slides out looks the same in other ways:
//! its window covers the whole display too, and it keeps the cursor visible too.
//! Needs the Accessibility permission; without it the answer is no.
bool isOpen();

//! Close Mission Control if it is open. macOS can only toggle it, so sending
//! that without looking first would open it.
/*!
Returns true if it was open.
*/
bool close();

} // namespace deskflow::osx::missioncontrol

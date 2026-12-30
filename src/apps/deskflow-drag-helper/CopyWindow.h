/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

#import "Session.h"

// Copy window: a Finder-style progress window for items still arriving
// after the drop.

namespace draghelper {

//! A promise of this session waits for data: give it a row if it lasts. Main thread only.
void trackCopy(const std::shared_ptr<Session> &session);

//! Any thread
void refreshCopyWindowSoon();

} // namespace draghelper

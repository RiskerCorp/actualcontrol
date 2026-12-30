/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

#import <Foundation/Foundation.h>

namespace draghelper {

//! One of the helper's own texts, in the user's language
NSString *localized(NSString *key);

//! "12.3 MB"
NSString *formatBytes(uint64_t bytes);

NSString *formatCount(uint32_t count);

//! "about 2 minutes"
NSString *formatRemaining(double seconds);

} // namespace draghelper

/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

#import <Foundation/Foundation.h>

namespace draghelper {

//! Send a message to the core, as a line of JSON on stdout. Any thread.
void emit(NSDictionary *message);

//! Send a line for the core's log.
void emitLog(NSString *level, NSString *text);

} // namespace draghelper

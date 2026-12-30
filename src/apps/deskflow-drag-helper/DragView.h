/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

#import "Session.h"

#import <Cocoa/Cocoa.h>

//! The view a drag starts from: it announces the items, and delivers them after the drop.
@interface DFDragView : NSView <NSDraggingSource, NSFilePromiseProviderDelegate>
@property(nonatomic) std::shared_ptr<draghelper::Session> session;
@property(nonatomic, strong) NSOperationQueue *writeQueue;
@end

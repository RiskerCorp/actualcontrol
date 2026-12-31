/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <CoreFoundation/CoreFoundation.h>

//! Stops a run loop on another thread
/*!
Also one that has yet to start: CFRunLoopStop() alone does nothing then, and
the thread runs on forever.
*/
void stopRunLoop(CFRunLoopRef runLoop);

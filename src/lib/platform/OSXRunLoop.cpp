/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "platform/OSXRunLoop.h"

void stopRunLoop(CFRunLoopRef runLoop)
{
  // a block waits in the run loop until that runs
  CFRunLoopPerformBlock(runLoop, kCFRunLoopDefaultMode, ^{
    CFRunLoopStop(runLoop);
  });
  CFRunLoopWakeUp(runLoop);
}

/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2027 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "platform/OSXMainLoop.h"

#import <Cocoa/Cocoa.h>

void runMainLoop(std::function<void()> onReady)
{
  @autoreleasepool {
    dispatch_async(dispatch_get_main_queue(), ^{
      onReady();
    });
    [NSApplication.sharedApplication run];
  }
}

void stopMainLoop()
{
  dispatch_async(dispatch_get_main_queue(), ^{
    [NSApp stop:nil];
    // it only looks whether it has to stop after an event
    [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined
                                        location:NSZeroPoint
                                   modifierFlags:0
                                       timestamp:0
                                    windowNumber:0
                                         context:nil
                                         subtype:0
                                           data1:0
                                           data2:0]
             atStart:YES];
  });
}

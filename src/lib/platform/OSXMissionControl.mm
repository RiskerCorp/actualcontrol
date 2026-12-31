/*
 * Actual Control -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "platform/OSXMissionControl.h"

#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>

extern "C"
{
  // private (HIServices): asks the Dock to toggle Mission Control and the like
  void CoreDockSendNotification(CFStringRef notification, void *unused) __attribute__((weak_import));
}

namespace deskflow::osx::missioncontrol {

namespace {

// the event queue waits for the answer, which normally takes a few milliseconds
constexpr float kDockTimeout = 0.25f;

bool isMissionControl(AXUIElementRef element)
{
  CFTypeRef identifier = nullptr;
  if (AXUIElementCopyAttributeValue(element, kAXIdentifierAttribute, &identifier) != kAXErrorSuccess) {
    return false;
  }
  const bool result = CFEqual(identifier, CFSTR("mc"));
  CFRelease(identifier);
  return result;
}

} // namespace

bool isOpen()
{
  @autoreleasepool {
    NSRunningApplication *dock =
        [NSRunningApplication runningApplicationsWithBundleIdentifier:@"com.apple.dock"].firstObject;
    if (dock == nil) {
      return false;
    }

    // the Dock has a "Mission Control" group only while it is open
    AXUIElementRef element = AXUIElementCreateApplication(dock.processIdentifier);
    AXUIElementSetMessagingTimeout(element, kDockTimeout);
    CFTypeRef children = nullptr;
    const AXError error = AXUIElementCopyAttributeValue(element, kAXChildrenAttribute, &children);
    CFRelease(element);
    if (error != kAXErrorSuccess) {
      return false;
    }

    bool found = false;
    for (id child in (NSArray *)children) {
      found = found || isMissionControl((AXUIElementRef)child);
    }
    CFRelease(children);
    return found;
  }
}

bool close()
{
  if (CoreDockSendNotification == nullptr || !isOpen()) {
    return false;
  }
  CoreDockSendNotification(CFSTR("com.apple.expose.awake"), nullptr);
  return true;
}

} // namespace deskflow::osx::missioncontrol

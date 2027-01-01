/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "platform/OSXTrackpadGesture.h"

#include <utility>

namespace deskflow::osx::gesture {
namespace {

constexpr auto kFieldHIDType = static_cast<CGEventField>(110);
constexpr auto kFieldMotion = static_cast<CGEventField>(123);
constexpr auto kFieldTargetPSN = static_cast<CGEventField>(39);
constexpr auto kFieldTargetPID = static_cast<CGEventField>(40);
constexpr int64_t kHIDTypeRotation = 5;
constexpr int64_t kHIDTypePinch = 8;
constexpr int64_t kHIDTypeSmartZoom = 22; // kIOHIDEventTypeZoomToggle: two-finger double-tap
constexpr int64_t kHIDTypeFluidTouchGesture = 27; // kIOHIDEventTypeFluidTouchGesture
constexpr int64_t kMotionTap = 5;

std::string serialize(CGEventRef event)
{
  CFDataRef data = CGEventCreateData(kCFAllocatorDefault, event);
  if (data == nullptr) {
    return {};
  }
  std::string bytes(reinterpret_cast<const char *>(CFDataGetBytePtr(data)), CFDataGetLength(data));
  CFRelease(data);
  return bytes;
}

bool supported(CGEventType type, CGEventRef event)
{
  if (type == kCGEventScrollWheel) {
    return true;
  }
  if (static_cast<int>(type) == kEventTypeDockControl) {
    return CGEventGetIntegerValueField(event, kFieldMotion) != kMotionTap;
  }
  if (static_cast<int>(type) == kEventTypeFluidTouchGesture) {
    // motion 9 (from the right edge) opens Notification Center, motion 1
    // (horizontal) closes it; all phases go, the receiver tracks the finger
    return CGEventGetIntegerValueField(event, kFieldHIDType) == kHIDTypeFluidTouchGesture;
  }
  if (static_cast<int>(type) == kEventTypeGesture) {
    const auto hidType = CGEventGetIntegerValueField(event, kFieldHIDType);
    return hidType == kHIDTypePinch || hidType == kHIDTypeRotation || hidType == kHIDTypeSmartZoom;
  }
  return false;
}

} // namespace

bool isTrackpadScroll(CGEventRef event)
{
  return CGEventGetIntegerValueField(event, kCGScrollWheelEventIsContinuous) != 0 &&
         (CGEventGetIntegerValueField(event, kCGScrollWheelEventScrollPhase) != 0 ||
          CGEventGetIntegerValueField(event, kCGScrollWheelEventMomentumPhase) != 0);
}

std::vector<std::string> Forwarder::take(CGEventType type, CGEventRef event)
{
  if (!supported(type, event)) {
    return {};
  }
  auto bytes = serialize(event);
  if (bytes.empty()) {
    return {};
  }
  return {std::move(bytes)};
}

std::optional<std::string> takeScroll(CGEventRef event)
{
  auto bytes = serialize(event);
  if (bytes.empty()) {
    return std::nullopt;
  }
  return bytes;
}

CGEventRef createReceived(const std::string &bytes, CGEventFlags flags)
{
  CFDataRef data = CFDataCreate(kCFAllocatorDefault, reinterpret_cast<const UInt8 *>(bytes.data()),
                              static_cast<CFIndex>(bytes.size()));
  if (data == nullptr) {
    return nullptr;
  }
  CGEventRef event = CGEventCreateFromData(kCFAllocatorDefault, data);
  CFRelease(data);
  if (event == nullptr) {
    return nullptr;
  }
  // Also reject excluded input from a peer still running an older build.
  if (!supported(CGEventGetType(event), event)) {
    CFRelease(event);
    return nullptr;
  }

  // Restore the established session-stage replay. Leave the embedded Dock
  // gesture record unchanged; only the public routing fields are local.
  if (CGEventRef now = CGEventCreate(nullptr); now != nullptr) {
    CGEventSetTimestamp(event, CGEventGetTimestamp(now));
    CGEventSetLocation(event, CGEventGetLocation(now));
    CFRelease(now);
  }
  CGEventSetIntegerValueField(event, kFieldTargetPSN, 0);
  CGEventSetIntegerValueField(event, kFieldTargetPID, 0);
  if (CGEventGetType(event) == kCGEventScrollWheel) {
    CGEventSetFlags(event, flags);
  }
  return event;
}

bool post(const std::string &bytes, CGEventFlags flags)
{
  CGEventRef event = createReceived(bytes, flags);
  if (event == nullptr) {
    return false;
  }
  CGEventPost(CGEventGetType(event) == kCGEventScrollWheel ? kCGHIDEventTap : kCGSessionEventTap, event);
  CFRelease(event);
  return true;
}

} // namespace deskflow::osx::gesture

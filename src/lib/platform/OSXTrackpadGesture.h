/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <ApplicationServices/ApplicationServices.h>

#include <optional>
#include <string>
#include <vector>

namespace deskflow::osx::gesture {

inline constexpr int kEventTypeGesture = 29;
inline constexpr int kEventTypeDockControl = 30;
//! Fluid touch gestures: the two-finger swipe from the right edge that opens
//! Notification Center, and the swipe that closes it
inline constexpr int kEventTypeFluidTouchGesture = 31;

inline bool isGestureEventType(CGEventType type)
{
  const auto t = static_cast<int>(type);
  return t == kEventTypeGesture || t == kEventTypeDockControl || t == kEventTypeFluidTouchGesture;
}

//! Selects Dock swipes, application pinch, rotation, smart zoom
//! (two-finger double-tap) and Notification Center edge swipe events.
//! Raw touch frames and three-finger tap markers are excluded.
class Forwarder
{
public:
  std::vector<std::string> take(CGEventType type, CGEventRef event);
};

//! Whether a scroll is of a trackpad or Magic Mouse: continuous, in a scroll
//! or momentum phase. AppKit and browsers need the phases for smooth
//! scrolling, rubber-banding and two-finger swipes between pages.
bool isTrackpadScroll(CGEventRef event);

//! Serializes a scroll, of a trackpad or a mouse wheel. macOS has put the
//! speed and direction set on this Mac in it already, in parts of a line
std::optional<std::string> takeScroll(CGEventRef event);

//! The event to replay for a supported serialized one, at the cursor of this
//! Mac; null if there is none. A scroll goes as far as on the primary, and
//! gets \p flags, the secondary's modifier keys
CGEventRef createReceived(const std::string &bytes, CGEventFlags flags);

//! Replays a supported serialized event. Gestures go to the session event tap
//! with the embedded gesture payload preserved for the receiving Dock; scrolls
//! go to the HID event tap like the client's other scrolls.
bool post(const std::string &bytes, CGEventFlags flags);

} // namespace deskflow::osx::gesture

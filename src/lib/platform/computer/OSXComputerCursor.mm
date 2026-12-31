/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2004 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

// OSXComputer: moving, showing and hiding the cursor

#include "platform/computer/OSXComputer.h"

#include "arch/Arch.h"
#include "base/Log.h"
#include "platform/OSXMissionControl.h"

#include "OSXComputerHelpers.h"

#include <algorithm>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

void OSXComputer::warpCursor(int32_t x, int32_t y)
{
  if (m_eventTapRunLoop && CFRunLoopGetCurrent() != m_eventTapRunLoop) {
    CFRunLoopPerformBlock(m_eventTapRunLoop, kCFRunLoopDefaultMode, ^{
      warpCursor(x, y);
    });
    CFRunLoopWakeUp(m_eventTapRunLoop);
    return;
  }

  // move cursor without generating events
  CGPoint pos;
  pos.x = x;
  pos.y = y;
  CGWarpMouseCursorPosition(pos);

  // save new cursor position
  setCursor(x, y);
}

void OSXComputer::holdCursor()
{
  if (m_eventTapRunLoop && CFRunLoopGetCurrent() != m_eventTapRunLoop) {
    CFRunLoopPerformBlock(m_eventTapRunLoop, kCFRunLoopDefaultMode, ^{
      holdCursor();
    });
    CFRunLoopWakeUp(m_eventTapRunLoop);
    return;
  }

  const auto screen = shape();
  const CGPoint place = m_cursorHold.nextPlace(CGPointMake(screen.m_xCenter, screen.m_yCenter));
  CGWarpMouseCursorPosition(place);

  CGEventRef marker = CGEventCreateMouseEvent(nullptr, kCGEventMouseMoved, place, kCGMouseButtonLeft);
  if (marker == nullptr) {
    return;
  }
  CGEventSetIntegerValueField(marker, kCGEventSourceUserData, deskflow::osx::CursorHold::kMarkerTag);
  CGEventPost(kCGHIDEventTap, marker);
  CFRelease(marker);
}

void OSXComputer::getCursorCenter(int32_t &x, int32_t &y) const
{
  const auto current = shape();
  x = current.m_xCenter;
  y = current.m_yCenter;
}

bool OSXComputer::isOnDisplay(int32_t x, int32_t y) const
{
  std::scoped_lock lock{m_positionMutex};
  return std::ranges::any_of(m_displays, [x, y](const CGRect &display) {
    return CGRectContainsPoint(display, CGPointMake(x, y));
  });
}

void OSXComputer::showCursor()
{
  stopCursorHideRetries();
  LOG_DEBUG("showing cursor");

  CFStringRef propertyString = CFStringCreateWithCString(nullptr, "SetsCursorInBackground", kCFStringEncodingMacRoman);

  CGSSetConnectionProperty(_CGSDefaultConnection(), _CGSDefaultConnection(), propertyString, kCFBooleanTrue);

  CFRelease(propertyString);

  CGError error = CGDisplayShowCursor(m_displayID);
  if (error != kCGErrorSuccess) {
    LOG_ERR("failed to show cursor, error=%d", error);
  }

  // appears to fix "mouse randomly not showing" bug
  CGAssociateMouseAndMouseCursorPosition(true);

  logCursorVisibility();

  m_cursorHidden = false;
}

void OSXComputer::hideCursor()
{
  LOG_DEBUG("hiding cursor");

  CFStringRef propertyString = CFStringCreateWithCString(nullptr, "SetsCursorInBackground", kCFStringEncodingMacRoman);

  CGSSetConnectionProperty(_CGSDefaultConnection(), _CGSDefaultConnection(), propertyString, kCFBooleanTrue);

  CFRelease(propertyString);

  CGError error = CGDisplayHideCursor(m_displayID);
  if (error != kCGErrorSuccess) {
    LOG_ERR("failed to hide cursor, error=%d", error);
  }

  // appears to fix "mouse randomly not hiding" bug
  CGAssociateMouseAndMouseCursorPosition(true);

  logCursorVisibility();

  m_cursorHidden = (error == kCGErrorSuccess);
}

void OSXComputer::startCursorHideRetries(double seconds)
{
  stopCursorHideRetries();
  if (!m_isPrimary || !m_cursorHidden) {
    return;
  }

  // Revealing an auto-hidden menu bar (notably over a fullscreen app) can
  // override the initial hide asynchronously. Reassert it during the reveal
  // animation. CGCursorIsVisible() can report hidden even for this ghost cursor,
  // so it cannot be used to decide whether a retry is needed. Afterwards
  // keep watching until the cursor is back.
  m_cursorHideRetryUntil = Arch::time() + seconds;
  startCursorHideTimer(0.1);
}

void OSXComputer::startCursorHideTimer(double interval)
{
  stopCursorHideRetries();
  m_cursorHideTimer = m_events->newTimer(interval, nullptr);
  m_events->addHandler(EventTypes::Timer, m_cursorHideTimer, [this](const auto &) {
    if (m_isOnComputer || !m_cursorHidden) {
      stopCursorHideRetries();
      return;
    }

    // Each retry shows the cursor for about a millisecond, so once it is
    // hidden only retry right away if it is reported visible, and otherwise
    // every 5 seconds in case that report is wrong.
    if (m_cursorHideRetryUntil == 0.0 && !CGCursorIsVisible() && ++m_cursorHiddenTicks < 10) {
      return;
    }
    m_cursorHiddenTicks = 0;

    // Balance every hide: repeated hides alone leave the cursor hidden after
    // returning.
    LOG_VERBOSE("reapplying cursor hiding");
    CGError error = CGDisplayShowCursor(m_displayID);
    if (error == kCGErrorSuccess) {
      error = CGDisplayHideCursor(m_displayID);
      m_cursorHidden = (error == kCGErrorSuccess);
    }
    if (error != kCGErrorSuccess) {
      LOG_WARN("failed to reapply cursor hiding, error=%d", error);
      stopCursorHideRetries();
      return;
    }

    // after a file drag, the cancel key ends the drag a moment after leaving.
    // Only then does Mission Control show it keeps the cursor visible. Wait
    // until it stays visible a few ticks, so that a Mission Control already
    // closing (the cancel key may close it too) is not toggled open again.
    if (m_missionControlRecheck) {
      m_missionControlVisibleTicks = CGCursorIsVisible() ? m_missionControlVisibleTicks + 1 : 0;
      if (m_missionControlVisibleTicks >= 4) {
        m_missionControlRecheck = false;
        if (closeMissionControlHidingCursor()) {
          // hide again until its closing animation is over
          m_cursorHideRetryUntil = Arch::time() + 2.0;
        }
      }
    }

    if (m_cursorHideRetryUntil != 0.0 && Arch::time() >= m_cursorHideRetryUntil) {
      m_cursorHideRetryUntil = 0.0;
      m_missionControlRecheck = false;
      startCursorHideTimer(0.5);
    }
  });
}

void OSXComputer::stopCursorHideRetries()
{
  if (m_cursorHideTimer != nullptr) {
    m_events->removeHandler(EventTypes::Timer, m_cursorHideTimer);
    m_events->deleteTimer(m_cursorHideTimer);
    m_cursorHideTimer = nullptr;
  }
}

bool OSXComputer::closeMissionControlHidingCursor()
{
  // While Mission Control is open, it keeps the cursor visible: hiding it
  // succeeds, yet it is still reported visible. It can't be used from another
  // computer, so leaving this one closes it, as the cursor could not be hidden
  // otherwise. A Dock that slid out at the edge does the same, but is gone again
  // once the cursor is away from there: the hide retries take care of that.
  if (!m_isPrimary || !m_cursorHidden || !CGCursorIsVisible() || !deskflow::osx::missioncontrol::close()) {
    return false;
  }
  LOG_INFO("closed mission control, which keeps the cursor visible");
  return true;
}

#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

void setZeroSuppressionInterval()
{
  CGSetLocalEventsSuppressionInterval(0.0);
}

void avoidSupression()
{
  // avoid suppression of local hardware events
  // stkamp@users.sourceforge.net
  CGSetLocalEventsFilterDuringSupressionState(
      kCGEventFilterMaskPermitAllEvents, kCGEventSupressionStateSupressionInterval
  );
  CGSetLocalEventsFilterDuringSupressionState(
      (kCGEventFilterMaskPermitLocalKeyboardEvents | kCGEventFilterMaskPermitSystemDefinedEvents),
      kCGEventSupressionStateRemoteMouseDrag
  );
}

void logCursorVisibility()
{
  // CGCursorIsVisible is probably deprecated because its unreliable.
  if (!CGCursorIsVisible()) {
    LOG_WARN("cursor may not be visible");
  }
}

void avoidHesitatingCursor()
{
  // This used to be necessary to get smooth mouse motion on other computers,
  // but now is just to avoid a hesitating cursor when transitioning to
  // the primary (this) computer.
  CGSetLocalEventsSuppressionInterval(0.0001);
}

#pragma GCC diagnostic error "-Wdeprecated-declarations"

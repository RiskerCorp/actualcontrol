/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2004 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

// OSXComputer: mouse and trackpad events made for the other computer

#include "platform/computer/OSXComputer.h"

#include "arch/Arch.h"
#include "base/Log.h"
#include "platform/OSXFileDrag.h"
#include "platform/keyboard/OSXKeyState.h"

#include <AppKit/NSEvent.h>
#include <math.h>

#include "OSXComputerHelpers.h"

void OSXComputer::fakeInputBegin()
{
  // FIXME -- not implemented
}

void OSXComputer::fakeInputEnd()
{
  // FIXME -- not implemented
}

void OSXComputer::constructMouseButtonEventMap()
{
  const CGEventType source[NumButtonIDs][3] = {
      {kCGEventLeftMouseUp, kCGEventLeftMouseDragged, kCGEventLeftMouseDown},
      {kCGEventRightMouseUp, kCGEventRightMouseDragged, kCGEventRightMouseDown},
      {kCGEventOtherMouseUp, kCGEventOtherMouseDragged, kCGEventOtherMouseDown},
      {kCGEventOtherMouseUp, kCGEventOtherMouseDragged, kCGEventOtherMouseDown},
      {kCGEventOtherMouseUp, kCGEventOtherMouseDragged, kCGEventOtherMouseDown},
      {kCGEventOtherMouseUp, kCGEventOtherMouseDragged, kCGEventOtherMouseDown}
  };

  for (uint16_t button = 0; button < NumButtonIDs; button++) {
    MouseButtonEventMapType new_map;
    for (uint16_t state = (uint32_t)kMouseButtonUp; state < kMouseButtonStateMax; state++) {
      CGEventType curEvent = source[button][state];
      new_map[state] = curEvent;
    }
    MouseButtonEventMap[button] = new_map;
  }
}

void OSXComputer::postMouseEvent(CGPoint &pos) const
{
  // check if cursor position is valid on the client display configuration
  // stkamp@users.sourceforge.net
  const auto last = cursor();
  CGDisplayCount displayCount = 0;
  CGGetDisplaysWithPoint(pos, 0, nullptr, &displayCount);
  if (displayCount == 0) {
    // cursor position invalid - clamp to bounds of last valid display.
    // find the last valid display using the last cursor position.
    displayCount = 0;
    CGDirectDisplayID displayID;
    CGGetDisplaysWithPoint(CGPointMake(last.m_x, last.m_y), 1, &displayID, &displayCount);
    if (displayCount != 0) {
      CGRect displayRect = CGDisplayBounds(displayID);
      if (pos.x < displayRect.origin.x) {
        pos.x = displayRect.origin.x;
      } else if (pos.x > displayRect.origin.x + displayRect.size.width - 1) {
        pos.x = displayRect.origin.x + displayRect.size.width - 1;
      }
      if (pos.y < displayRect.origin.y) {
        pos.y = displayRect.origin.y;
      } else if (pos.y > displayRect.origin.y + displayRect.size.height - 1) {
        pos.y = displayRect.origin.y + displayRect.size.height - 1;
      }
    }
  }

  CGEventType type = kCGEventMouseMoved;

  int8_t button = m_buttonState.getFirstButtonDown();
  if (button != -1) {
    MouseButtonEventMapType thisButtonType = MouseButtonEventMap[button];
    type = thisButtonType[kMouseButtonDragged];
  }

  CGEventRef event = CGEventCreateMouseEvent(nullptr, type, pos, static_cast<CGMouseButton>(button));

  if (button != -1 && needsEventNumber()) {
    CGEventSetIntegerValueField(event, kCGMouseEventNumber, m_mouseEventNumber);
  }

  // Dragging events also need the click state
  CGEventSetIntegerValueField(event, kCGMouseEventClickState, m_clickState);

  // Fix for sticky keys
  CGEventFlags modifiers = m_keyState->getModifierStateAsOSXFlags();
  CGEventSetFlags(event, modifiers);

  // Set movement deltas to fix issues with certain 3D programs
  SInt64 deltaX = pos.x;
  deltaX -= last.m_x;

  SInt64 deltaY = pos.y;
  deltaY -= last.m_y;

  CGEventSetIntegerValueField(event, kCGMouseEventDeltaX, deltaX);
  CGEventSetIntegerValueField(event, kCGMouseEventDeltaY, deltaY);

  double deltaFX = deltaX;
  double deltaFY = deltaY;

  CGEventSetDoubleValueField(event, kCGMouseEventDeltaX, deltaFX);
  CGEventSetDoubleValueField(event, kCGMouseEventDeltaY, deltaFY);

  CGEventPost(kCGHIDEventTap, event);

  CFRelease(event);
}

void OSXComputer::fakeMouseButton(ButtonID id, bool press)
{
  if (m_pendingFileDrag != 0) {
    giveUpPendingFileDrag("mouse button changed before the drag window appeared");
  }
  if (!m_isPrimary && press && id == kButtonLeft) {
    // a file drag started from this press changes the drag pasteboard
    m_dragChangeCountAtMouseDown = deskflow::osx::filedrag::dragPasteboardChangeCount();
  }

  // Buttons are indexed from one, but the button down array is indexed from zero
  uint32_t index = mapDeskflowButtonToMac(id) - kButtonLeft;
  if (index >= NumButtonIDs) {
    return;
  }

  CGPoint pos;
  if (!cursor().m_valid) {
    int32_t x, y;
    getCursorPos(x, y);
  }
  const auto current = cursor();
  pos.x = current.m_x;
  pos.y = current.m_y;

  // variable used to detect mouse coordinate differences between
  // old & new mouse clicks. Used in double click detection.
  int32_t xDiff = current.m_x - m_lastSingleClickXCursor;
  int32_t yDiff = current.m_y - m_lastSingleClickYCursor;
  double diff = sqrt(xDiff * xDiff + yDiff * yDiff);
  // max sqrt(x^2 + y^2) difference allowed to double click
  // since we don't have double click distance in NX APIs
  // we define our own defaults.
  const double maxDiff = sqrt(2) + 0.0001;

  double clickTime = [NSEvent doubleClickInterval];

  // As long as the click is within the time window and distance window
  // increase clickState (double click, triple click, etc)
  // This will allow for higher than triple click but the quartz documenation
  // does not specify that this should be limited to triple click
  if (press) {
    if ((Arch::time() - m_lastClickTime) <= clickTime && diff <= maxDiff) {
      m_clickState++;
    } else {
      m_clickState = 1;
    }

    m_lastClickTime = Arch::time();
  }

  if (m_clickState == 1) {
    m_lastSingleClickXCursor = current.m_x;
    m_lastSingleClickYCursor = current.m_y;
  }

  EMouseButtonState state = press ? kMouseButtonDown : kMouseButtonUp;

  LOG_VERBOSE("faking mouse button id: %d press: %s", index, press ? "pressed" : "released");

  MouseButtonEventMapType thisButtonMap = MouseButtonEventMap[index];
  CGEventType type = thisButtonMap[state];

  CGEventRef event = CGEventCreateMouseEvent(nullptr, type, pos, static_cast<CGMouseButton>(index));

  if (needsEventNumber()) {
    if (press) {
      if (m_mouseEventNumber == 0) {
        // For some unknown reason, the first click event number must be unique and greater (but in the same ballpark)
        // than the last event number used by the system.
        m_mouseEventNumber =
            CGEventSourceCounterForEventType(kCGEventSourceStateHIDSystemState, kCGEventLeftMouseDown) +
            CGEventSourceCounterForEventType(kCGEventSourceStateHIDSystemState, kCGEventRightMouseDown) +
            CGEventSourceCounterForEventType(kCGEventSourceStateHIDSystemState, kCGEventOtherMouseDown);
      }
      ++m_mouseEventNumber;
    }
    CGEventSetIntegerValueField(event, kCGMouseEventNumber, m_mouseEventNumber);
  }

  CGEventSetIntegerValueField(event, kCGMouseEventClickState, m_clickState);

  // Fix for sticky keys
  CGEventFlags modifiers = m_keyState->getModifierStateAsOSXFlags();
  CGEventSetFlags(event, modifiers);

  m_buttonState.set(index, state);
  CGEventPost(kCGHIDEventTap, event);

  CFRelease(event);
}

void OSXComputer::fakeMouseMove(int32_t x, int32_t y)
{
  if (m_pendingFileDrag != 0) {
    if (Arch::time() - m_pendingFileDragSince < 1.0) {
      m_deferredX = x;
      m_deferredY = y;
      m_hasDeferredMove = true;
      return;
    }
    giveUpPendingFileDrag("drag window did not appear in time");
  }

  // synthesize event
  CGPoint pos;
  pos.x = x;
  pos.y = y;
  postMouseEvent(pos);

  // save new cursor position
  setCursor(static_cast<int32_t>(pos.x), static_cast<int32_t>(pos.y));
}

void OSXComputer::fakeMouseRelativeMove(int32_t dx, int32_t dy) const
{
  // OS X does not appear to have a fake relative mouse move function.
  // simulate it by getting the current mouse position and adding to
  // that.  this can yield the wrong answer but there's not much else
  // we can do.

  // get current position
  CGEventRef event = CGEventCreate(nullptr);
  CGPoint oldPos = CGEventGetLocation(event);
  CFRelease(event);

  // synthesize event
  CGPoint pos;
  // it is not known any more after this move
  setCursor(static_cast<int32_t>(oldPos.x), static_cast<int32_t>(oldPos.y), false);
  pos.x = oldPos.x + dx;
  pos.y = oldPos.y + dy;
  postMouseEvent(pos);
}

void OSXComputer::fakeMouseWheel(ScrollDelta delta) const
{
  if (delta.x != 0 || delta.y != 0) {
    delta = applyScrollModifier(
        {static_cast<int32_t>(delta.x / s_scrollDelta), static_cast<int32_t>(delta.y / s_scrollDelta)}
    );
    // create a scroll event, post it and release it.  not sure if kCGScrollEventUnitLine
    // is the right choice here over kCGScrollEventUnitPixel
    CGEventRef scrollEvent = CGEventCreateScrollWheelEvent(nullptr, kCGScrollEventUnitLine, 2, delta.y, delta.x);

    // Fix for sticky keys
    CGEventFlags modifiers = m_keyState->getModifierStateAsOSXFlags();
    CGEventSetFlags(scrollEvent, modifiers);

    CGEventPost(kCGHIDEventTap, scrollEvent);
    CFRelease(scrollEvent);
  }
}

void OSXComputer::fakeTrackpadEvent(const std::string &bytes)
{
  if (const auto command = deskflow::osx::zoom::decode(bytes)) {
    deskflow::osx::zoom::perform(*command);
    return;
  }
  // trackpad scrolls get this client's scroll settings and modifier keys,
  // as fakeMouseWheel() gives the others
  constexpr int32_t kUnit = 1 << 16;
  const auto scale = applyScrollModifier({kUnit, kUnit});
  deskflow::osx::gesture::PostOptions options;
  options.scrollScaleX = static_cast<double>(scale.x) / kUnit;
  options.scrollScaleY = static_cast<double>(scale.y) / kUnit;
  options.flags = m_keyState->getModifierStateAsOSXFlags();
  if (!deskflow::osx::gesture::post(bytes, options)) {
    LOG_DEBUG("ignoring trackpad event this macOS cannot read (%zu bytes)", bytes.size());
  }
}

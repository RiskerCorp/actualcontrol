/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2004 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

// OSXComputer: mouse and trackpad events of this Mac

#include "platform/computer/OSXComputer.h"

#include "base/Event.h"
#include "base/Log.h"
#include "deskflow/TrackpadEvent.h"
#include "platform/OSXFileDrag.h"
#include "platform/OSXMediaKeySupport.h"
#include "platform/OSXPasteboardPeeker.h"
#include "platform/keyboard/OSXKeyState.h"

////////////////////////////////////////////////////////////

// This isn't in any Apple SDK that I know of as of yet.
enum
{
  kDeskflowEventMouseScroll = 11,
  kDeskflowMouseScrollAxisX = 'saxx',
  kDeskflowMouseScrollAxisY = 'saxy'
};

bool OSXComputer::isAnyMouseButtonDown(uint32_t &buttonID) const
{
  // On the primary, m_buttonState is only a snapshot taken when the cursor
  // leaves (updateKeyState). It goes stale when a button is released while
  // away, as at the end of a file drag handover, and would keep the cursor
  // locked to the other computer. Ask the system for the live state instead.
  if (!m_isPrimary && m_buttonState.test(0)) {
    buttonID = kButtonLeft;
    return true;
  }

  const uint32_t buttons = GetCurrentButtonState();
  if ((buttons & 1) != 0) {
    buttonID = kButtonLeft;
  }
  return buttons != 0;
}

void OSXComputer::handleSystemEvent(const Event &event)
{
  EventRef *carbonEvent = static_cast<EventRef *>(event.getData());
  assert(carbonEvent != nullptr);

  uint32_t eventClass = GetEventClass(*carbonEvent);

  switch (eventClass) {
  case kEventClassMouse:
    switch (GetEventKind(*carbonEvent)) {
    case kDeskflowEventMouseScroll: {
      OSStatus r;
      long xScroll;
      long yScroll;

      // get scroll amount
      r = GetEventParameter(
          *carbonEvent, kDeskflowMouseScrollAxisX, typeSInt32, nullptr, sizeof(xScroll), nullptr, &xScroll
      );
      if (r != noErr) {
        xScroll = 0;
      }
      r = GetEventParameter(
          *carbonEvent, kDeskflowMouseScrollAxisY, typeSInt32, nullptr, sizeof(yScroll), nullptr, &yScroll
      );
      if (r != noErr) {
        yScroll = 0;
      }

      if (xScroll != 0 || yScroll != 0) {
        onMouseWheel(-mapScrollWheelToDeskflow(xScroll), mapScrollWheelToDeskflow(yScroll));
      }
    }
    }
    break;

  case kEventClassKeyboard:
    switch (GetEventKind(*carbonEvent)) {
    case kEventHotKeyPressed:
    case kEventHotKeyReleased:
      onHotKey(*carbonEvent);
      break;
    }

    break;

  case kEventClassWindow:
    // 2nd param was formerly GetWindowEventTarget(m_userInputWindow) which is 32-bit only,
    // however as m_userInputWindow is never initialized to anything we can take advantage of
    // the fact that GetWindowEventTarget(nullptr) == nullptr
    SendEventToEventTarget(*carbonEvent, nullptr);
    switch (GetEventKind(*carbonEvent)) {
    case kEventWindowActivated:
      LOG_VERBOSE("window activated");
      break;

    case kEventWindowDeactivated:
      LOG_VERBOSE("window deactivated");
      break;

    case kEventWindowFocusAcquired:
      LOG_VERBOSE("focus acquired");
      break;

    case kEventWindowFocusRelinquish:
      LOG_VERBOSE("focus released");
      break;
    }
    break;

  default:
    SendEventToEventTarget(*carbonEvent, GetEventDispatcherTarget());
    break;
  }
}

bool OSXComputer::onMouseMove(CGEventRef event)
{
  if (m_isOnComputer) {
    // motion on primary computer.  the event may have been queued a while, so
    // query the live cursor position rather than the stale event position.
    CGEventRef posEvent = CGEventCreate(NULL);
    CGPoint pos = CGEventGetLocation(posEvent);
    CFRelease(posEvent);
    m_cursorHold.placedAt(pos);
    CGFloat mx = pos.x;
    CGFloat my = pos.y;

    LOG_VERBOSE("mouse move %+f,%+f", mx, my);

    const auto old = cursor();
    const auto screen = shape();
    CGFloat x = mx - old.m_x;
    CGFloat y = my - old.m_y;

    if ((x == 0 && y == 0) || (mx == screen.m_xCenter && mx == screen.m_yCenter)) {
      return true;
    }

    const auto xNew = (int32_t)mx;
    const auto yNew = (int32_t)my;
    setCursor(xNew, yNew);

    sendEvent(EventTypes::PrimaryComputerMotionOnPrimary, MotionInfo::alloc(xNew, yNew));
  } else {
    // motion on secondary computer.  the cursor moved along here: put it back.
    const auto [dx, dy] = m_cursorHold.movedTo(CGEventGetLocation(event));
    holdCursor();

    LOG_VERBOSE("mouse delta %+d,%+d", dx, dy);

    if (dx != 0 || dy != 0) {
      sendEvent(EventTypes::PrimaryComputerMotionOnSecondary, MotionInfo::alloc(dx, dy));
    }
  }

  return true;
}

bool OSXComputer::onMouseButton(bool pressed, uint16_t macButton)
{
  // Buttons 2 and 3 are inverted on the mac
  ButtonID button = mapMacButtonToDeskflow(macButton);

  if (pressed) {
    LOG_VERBOSE("event: button press button=%d", button);
    if (button == kButtonLeft && m_isPrimary && m_isOnComputer) {
      // a file drag started after this point changes the drag pasteboard
      m_dragChangeCountAtMouseDown = deskflow::osx::filedrag::dragPasteboardChangeCount();
    }
    if (button != kButtonNone) {
      KeyModifierMask mask = m_keyState->getActiveModifiers();
      sendEvent(EventTypes::PrimaryComputerButtonDown, ButtonInfo::alloc(button, mask));
    }
  } else {
    LOG_VERBOSE("event: button release button=%d", button);
    if (button != kButtonNone) {
      KeyModifierMask mask = m_keyState->getActiveModifiers();
      sendEvent(EventTypes::PrimaryComputerButtonUp, ButtonInfo::alloc(button, mask));
    }
  }

  return true;
}

void OSXComputer::onTrackpadGesture(CGEventType type, CGEventRef event)
{
  // on this computer the system handles the gesture; off it the tap swallows
  // the event (so the local Dock does not react) and the active client
  // posts it instead
  if (m_isOnComputer || !m_trackpadGestures) {
    m_zoomRecognizer.reset();
    return;
  }

  // the Zoom gesture is recognized here: the client may have no trackpad
  // to recognize it from (see OSXTrackpadZoom.h)
  using namespace deskflow::osx;
  if (static_cast<int>(type) == gesture::kEventTypeGesture) {
    if (const auto frame = zoom::touchFrame(event)) {
      const auto result = m_zoomRecognizer.update(*frame);
      if (result.toggle) {
        LOG_DEBUG("trackpad zoom toggle gesture");
        sendTrackpadEvent(zoom::encode({zoom::Command::Kind::Toggle, 0}));
      }
      if (result.dragBegan) {
        LOG_DEBUG("trackpad zoom drag began");
        sendTrackpadEvent(zoom::encode({zoom::Command::Kind::DragBegin, 0}));
      }
      if (result.steps != 0) {
        LOG_VERBOSE("trackpad zoom drag, %+d steps", result.steps);
        sendTrackpadEvent(zoom::encode({zoom::Command::Kind::Step, result.steps}));
      }
      if (result.dragEnded) {
        LOG_DEBUG("trackpad zoom drag ended");
        sendTrackpadEvent(zoom::encode({zoom::Command::Kind::DragEnd, 0}));
      }
    }
  }
  if (m_zoomRecognizer.holdsGestures()) {
    // like macOS, the second touch of the double-tap only drives Zoom
    return;
  }

  for (auto &bytes : m_gestureForwarder.take(type, event)) {
    sendTrackpadEvent(std::move(bytes));
  }
}

bool OSXComputer::onTrackpadScroll(CGEventRef event, int32_t xDelta, int32_t yDelta)
{
  if (!m_trackpadGestures) {
    return false;
  }
  // a trackpad scroll goes whole, so the client scrolls like a local
  // trackpad and can swipe between pages; the server falls back to the
  // wheel deltas for clients that cannot post it
  auto bytes = deskflow::osx::gesture::takeScroll(event);
  if (!bytes.has_value()) {
    return false;
  }
  LOG_VERBOSE("event: trackpad scroll delta=%+d,%+d", xDelta, yDelta);
  m_events->addEvent(Event(
      EventTypes::PrimaryComputerTrackpadEvent, getEventTarget(),
      new deskflow::TrackpadEventData(std::move(*bytes), deskflow::TrackpadEventData::Wheel{xDelta, yDelta})
  ));
  return true;
}

void OSXComputer::sendTrackpadEvent(std::string bytes)
{
  if (!bytes.empty()) {
    m_events->addEvent(Event(
        EventTypes::PrimaryComputerTrackpadEvent, getEventTarget(), new deskflow::TrackpadEventData(std::move(bytes))
    ));
  }
}

bool OSXComputer::onMouseWheel(int32_t xDelta, int32_t yDelta) const
{
  LOG_VERBOSE("event: button wheel delta=%+d,%+d", xDelta, yDelta);
  sendEvent(EventTypes::PrimaryComputerWheel, WheelInfo::alloc(xDelta, yDelta));
  return true;
}

ButtonID OSXComputer::mapDeskflowButtonToMac(uint16_t button) const
{
  switch (button) {
  case 1:
    return kButtonLeft;
  case 2:
    return kMacButtonMiddle;
  case 3:
    return kMacButtonRight;
  case 4:
    return kButtonExtra0;
  case 5:
    return kButtonExtra1;
  default:
    return kButtonNone;
  }
}

ButtonID OSXComputer::mapMacButtonToDeskflow(uint16_t macButton) const
{
  switch (macButton) {
  case 1:
    return kButtonLeft;
  case 2:
    return kButtonRight;
  case 3:
    return kButtonMiddle;
  case 4:
    return kButtonExtra0;
  case 5:
    return kButtonExtra1;
  default:
    return kButtonNone;
  }
}

int32_t OSXComputer::mapScrollWheelToDeskflow(int32_t x) const
{
  // return accelerated scrolling
  double d = (1.0 + getScrollSpeed()) * x;
  return static_cast<int32_t>(120.0 * d);
}

double OSXComputer::getScrollSpeed() const
{
  double scaling = 0.0;

  CFPropertyListRef pref = ::CFPreferencesCopyValue(
      CFSTR("com.apple.scrollwheel.scaling"), kCFPreferencesAnyApplication, kCFPreferencesCurrentUser,
      kCFPreferencesAnyHost
  );
  if (pref != nullptr) {
    CFTypeID id = CFGetTypeID(pref);
    if (id == CFNumberGetTypeID()) {
      CFNumberRef value = static_cast<CFNumberRef>(pref);
      if (CFNumberGetValue(value, kCFNumberDoubleType, &scaling)) {
        if (scaling < 0.0) {
          scaling = 0.0;
        }
      }
    }
    CFRelease(pref);
  }

  return scaling;
}

void OSXComputer::updateButtons()
{
  uint32_t buttons = GetCurrentButtonState();

  m_buttonState.overwrite(buttons);
}

// Quartz event tap support for the secondary display. This makes sure that we
// will show the cursor if a local event comes in while deskflow has the cursor
// off the computer.
CGEventRef
OSXComputer::handleCGInputEventSecondary(CGEventTapProxy proxy, CGEventType type, CGEventRef event, void *refcon)
{
  // this fix is really screwing with the correct show/hide behavior. it
  // should be tested better before reintroducing.
  return event;

  OSXComputer *computer = (OSXComputer *)refcon;
  if (computer->m_cursorHidden && type == kCGEventMouseMoved) {

    CGPoint pos = CGEventGetLocation(event);
    const auto screen = computer->shape();
    if (pos.x != screen.m_xCenter || pos.y != screen.m_yCenter) {

      LOG_DEBUG("show cursor on secondary, type=%d pos=%d,%d", type, pos.x, pos.y);
      computer->showCursor();
    }
  }
  return event;
}

// Quartz event tap support
CGEventRef OSXComputer::handleCGInputEvent(CGEventTapProxy proxy, CGEventType type, CGEventRef event, void *refcon)
{
  OSXComputer *computer = (OSXComputer *)refcon;

  if (CGEventGetIntegerValueField(event, kCGEventSourceUserData) == deskflow::osx::CursorHold::kMarkerTag) {
    computer->m_cursorHold.placedAt(CGEventGetLocation(event));
    return nullptr;
  }

  // Track every press delivered locally, including the tagged press that
  // starts a received/resumed drag. Its eventual physical release must reach
  // macOS even if the cursor has since gone back to the client.
  const bool passToSystem = computer->m_mouseButtonCapture.passToSystem(type, event, computer->m_isOnComputer);

  // events Deskflow posts itself for file drag handling (e.g. the Esc that
  // cancels a local drag) must reach apps even while we are off-computer
  if (CGEventGetIntegerValueField(event, kCGEventSourceUserData) == deskflow::osx::filedrag::kSyntheticEventTag) {
    return event;
  }

  switch (type) {
  case kCGEventLeftMouseDown:
  case kCGEventRightMouseDown:
  case kCGEventOtherMouseDown: {
    const auto macButton = CGEventGetIntegerValueField(event, kCGMouseEventButtonNumber);
    computer->onMouseButton(true, macButton + 1);
    break;
  }
  case kCGEventLeftMouseUp:
  case kCGEventRightMouseUp:
  case kCGEventOtherMouseUp: {
    const auto macButton = CGEventGetIntegerValueField(event, kCGMouseEventButtonNumber);
    computer->onMouseButton(false, macButton + 1);
    if (macButton == 0) {
      ++computer->m_leftReleases;
    }
    if (passToSystem && !computer->m_isOnComputer) {
      LOG_DEBUG("passing mouse button %d release to the system", static_cast<int>(macButton));
    }
    break;
  }
  case kCGEventLeftMouseDragged:
  case kCGEventRightMouseDragged:
  case kCGEventOtherMouseDragged:
  case kCGEventMouseMoved:
    // off-computer, fall through to consume the move below instead of returning
    // (leaking) it to local apps.
    computer->onMouseMove(event);
    break;
  case kCGEventScrollWheel: {
    const auto x =
        computer->mapScrollWheelToDeskflow(CGEventGetIntegerValueField(event, kCGScrollWheelEventDeltaAxis2));
    const auto y =
        computer->mapScrollWheelToDeskflow(CGEventGetIntegerValueField(event, kCGScrollWheelEventDeltaAxis1));
    if (!computer->m_isOnComputer && computer->onTrackpadScroll(event, x, y)) {
      break;
    }
    computer->onMouseWheel(x, y);
    break;
  }
  case kCGEventKeyDown:
  case kCGEventKeyUp:
  case kCGEventFlagsChanged:
    computer->onKey(event);
    break;
  case kCGEventTapDisabledByTimeout:
    // Re-enable our event-tap if we still have accessibility permissions
    if (computer->checkAXPermissions()) {
      CGEventTapEnable(computer->m_eventTapPort, true);
      LOG_INFO("quartz event tap was disabled by timeout, re-enabling");
    }
    break;
  case kCGEventTapDisabledByUserInput:
    LOG_ERR("quartz event tap was disabled by user input");
    break;
  case NX_NULLEVENT:
    break;
  default:
    if (deskflow::osx::gesture::isGestureEventType(type)) {
      computer->onTrackpadGesture(type, event);
      break;
    }
    if (type == NX_SYSDEFINED) {
      if (isMediaKeyEvent(event)) {
        LOG_VERBOSE("detected media key event");
        computer->onMediaKey(event);
      } else {
        LOG_VERBOSE("ignoring unknown system defined event");
        return event;
      }
      break;
    }

    LOG_VERBOSE("unknown quartz event type: 0x%02x", type);
  }

  if (passToSystem) {
    return event;
  } else {
    return nullptr;
  }
}

void OSXComputer::MouseButtonState::set(uint32_t button, EMouseButtonState state)
{
  bool newState = (state == kMouseButtonDown);
  m_buttons.set(button, newState);
}

bool OSXComputer::MouseButtonState::any()
{
  return m_buttons.any();
}

void OSXComputer::MouseButtonState::reset()
{
  m_buttons.reset();
}

void OSXComputer::MouseButtonState::overwrite(uint32_t buttons)
{
  m_buttons = std::bitset<NumButtonIDs>(buttons);
}

bool OSXComputer::MouseButtonState::test(uint32_t button) const
{
  return m_buttons.test(button);
}

int8_t OSXComputer::MouseButtonState::getFirstButtonDown() const
{
  if (m_buttons.any()) {
    for (unsigned short button = 0; button < m_buttons.size(); button++) {
      if (m_buttons.test(button)) {
        return button;
      }
    }
  }
  return -1;
}

/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2004 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#include "platform/computer/OSXComputer.h"

#include "arch/Arch.h"
#include "base/Event.h"
#include "base/IEventQueue.h"
#include "base/Log.h"
#include "base/TMethodJob.h"
#include "common/ExitCodes.h"
#include "common/Settings.h"
#include "deskflow/ClientApp.h"
#include "deskflow/DisplayInvalidException.h"
#include "deskflow/OptionTypes.h"
#include "mt/CondVar.h"
#include "mt/Lock.h"
#include "mt/Mutex.h"
#include "mt/Thread.h"
#include "platform/OSXCallbackTargets.h"
#include "platform/OSXEventQueueBuffer.h"
#include "platform/OSXFileDrag.h"
#include "platform/OSXRunLoop.h"
#include "platform/OSXScreenSaver.h"
#include "platform/keyboard/OSXKeyState.h"

#include <dispatch/dispatch.h>

#include "OSXComputerHelpers.h"

#pragma clang diagnostic push

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

// The following creates a section that tells Mac OS X
// that it is OK to let us inject input in the login screen.
// Just the name of the section is important, not its contents.
__attribute__((used)) __attribute__((section("__CGPreLoginApp,__cgpreloginapp"))) static const char magic_section[] =
    "";

// callbacks that macOS runs on the main thread
static OSXCallbackTargets<OSXComputer> s_callbackTargets;

//
// OSXComputer
//

bool OSXComputer::s_testedForGHOM = false;
bool OSXComputer::s_hasGHOM = false;

OSXComputer::OSXComputer(IEventQueue *events, bool isPrimary, bool enableLangSync)
    : PlatformComputer(events),
      m_isPrimary(isPrimary),
      m_isOnComputer(m_isPrimary),
      MouseButtonEventMap(NumButtonIDs),
      m_cursorHidden(false),
      m_keyState(nullptr),
      m_sequenceNumber(0),
      m_screensaver(nullptr),
      m_screensaverNotify(false),
      m_ownClipboard(false),
      m_clipboardTimer(nullptr),
      m_axTimer(nullptr),
      m_hiddenWindow(nullptr),
      m_userInputWindow(nullptr),
      m_switchEventHandlerRef(0),
      m_pmMutex(new Mutex),
      m_pmWatchThread(nullptr),
      m_pmThreadReady(new CondVar<bool>(m_pmMutex, false)),
      m_pmRootPort(0),
      m_activeModifierHotKey(0),
      m_activeModifierHotKeyMask(0),
      m_eventTapPort(nullptr),
      m_eventTapRLSR(nullptr),
      m_lastClickTime(0),
      m_clickState(1),
      m_lastSingleClickXCursor(0),
      m_lastSingleClickYCursor(0),
      m_events(events),
      m_impl(nullptr)
{
  m_displayID = CGMainDisplayID();
  if (!updateComputerShape(m_displayID, 0)) {
    throw DisplayInvalidException("failed to initialize computer shape");
  }

  try {
    m_screensaver = new OSXScreenSaver(m_events, getEventTarget());
    m_keyState = new OSXKeyState(m_events, AppUtil::instance().getKeyboardLayoutList(), enableLangSync);

    if (Settings::value(Settings::Core::PreventSleep).toBool()) {
      m_powerManager.disableSleep();
    }

    // only needed when running as a server.
    if (m_isPrimary) {
      // we can't pass options to show the dialog, this must be done by the gui.
      if (!AXIsProcessTrusted()) {
        throw std::runtime_error("assistive devices does not trust this process, allow it in system settings.");
      }
    }

    // the drag helper shows incoming file drags; start it early so the
    // first drag is not delayed by its launch
    deskflow::osx::filedrag::prewarmReceive();

    s_callbackTargets.add(this);

    // install display manager notification handler
    CGDisplayRegisterReconfigurationCallback(displayReconfigurationCallback, this);

    // install fast user switching event handler
    EventTypeSpec switchEventTypes[2];
    switchEventTypes[0].eventClass = kEventClassSystem;
    switchEventTypes[0].eventKind = kEventSystemUserSessionDeactivated;
    switchEventTypes[1].eventClass = kEventClassSystem;
    switchEventTypes[1].eventKind = kEventSystemUserSessionActivated;
    EventHandlerUPP switchEventHandler = NewEventHandlerUPP(userSwitchCallback);
    InstallApplicationEventHandler(switchEventHandler, 2, switchEventTypes, this, &m_switchEventHandlerRef);
    DisposeEventHandlerUPP(switchEventHandler);

    constructMouseButtonEventMap();

    // watch for requests to sleep
    m_events->addHandler(EventTypes::OsxComputerConfirmSleep, getEventTarget(), [this](const auto &e) {
      handleConfirmSleep(e);
    });

    // create thread for monitoring system power state.
    *m_pmThreadReady = false;
    LOG_DEBUG("starting watchSystemPowerThread");
    m_pmWatchThread = new Thread(new TMethodJob<OSXComputer>(this, &OSXComputer::watchSystemPowerThread));
  } catch (...) {
    s_callbackTargets.remove(this);
    m_events->removeHandler(EventTypes::OsxComputerConfirmSleep, getEventTarget());
    if (m_switchEventHandlerRef != 0) {
      RemoveEventHandler(m_switchEventHandlerRef);
    }

    CGDisplayRemoveReconfigurationCallback(displayReconfigurationCallback, this);

    delete m_keyState;
    delete m_screensaver;
    throw;
  }

  // install event handlers
  m_events->addHandler(EventTypes::System, m_events->getSystemTarget(), [this](const auto &e) {
    handleSystemEvent(e);
  });

  // install the platform event queue
  m_events->adoptBuffer(new OSXEventQueueBuffer(m_events));
}

OSXComputer::~OSXComputer()
{
  s_callbackTargets.remove(this);
  disable();

  m_events->adoptBuffer(nullptr);
  m_events->removeHandler(EventTypes::System, m_events->getSystemTarget());
  if (m_fileDragHandlerAdded) {
    m_events->removeHandler(EventTypes::FileDragWindowReady, this);
    m_events->removeHandler(EventTypes::FileDragWindowPlaced, this);
  }

  if (m_pmWatchThread) {
    // make sure the thread has setup the runloop.
    {
      Lock lock(m_pmMutex);
      while (!(bool)*m_pmThreadReady) {
        m_pmThreadReady->wait();
      }
    }

    // now exit the thread's runloop and wait for it to exit
    LOG_DEBUG("stopping watchSystemPowerThread");
    stopRunLoop(m_pmRunloop);
    m_pmWatchThread->wait();
    delete m_pmWatchThread;
    m_pmWatchThread = nullptr;
    CFRelease(m_pmRunloop);
  }
  delete m_pmThreadReady;
  delete m_pmMutex;

  m_events->removeHandler(EventTypes::OsxComputerConfirmSleep, getEventTarget());

  RemoveEventHandler(m_switchEventHandlerRef);

  CGDisplayRemoveReconfigurationCallback(displayReconfigurationCallback, this);

  delete m_keyState;
  delete m_screensaver;
}

void *OSXComputer::getEventTarget() const
{
  return const_cast<OSXComputer *>(this);
}

bool OSXComputer::getClipboard(ClipboardID, IClipboard *dst) const
{
  return m_pasteboard.copyTo(dst);
}

void OSXComputer::getShape(int32_t &x, int32_t &y, int32_t &w, int32_t &h) const
{
  const auto current = shape();
  x = current.m_x;
  y = current.m_y;
  w = current.m_w;
  h = current.m_h;
}

OSXComputer::Shape OSXComputer::shape() const
{
  std::scoped_lock lock{m_positionMutex};
  return m_shape;
}

OSXComputer::Cursor OSXComputer::cursor() const
{
  std::scoped_lock lock{m_positionMutex};
  return m_cursor;
}

void OSXComputer::setCursor(int32_t x, int32_t y, bool valid) const
{
  std::scoped_lock lock{m_positionMutex};
  m_cursor = {x, y, valid};
}

void OSXComputer::getCursorPos(int32_t &x, int32_t &y) const
{
  CGEventRef event = CGEventCreate(nullptr);
  CGPoint mouse = CGEventGetLocation(event);
  x = mouse.x;
  y = mouse.y;
  setCursor(x, y);
  CFRelease(event);
}

void OSXComputer::reconfigure(uint32_t activeSides)
{
  const static auto sidesText = sidesMaskToString(activeSides);
  LOG_DEBUG("active sides: %s (0x%02x)", sidesText.c_str(), activeSides);
  m_activeSides = activeSides;
}

uint32_t OSXComputer::activeSides()
{
  return m_activeSides;
}

int32_t OSXComputer::getJumpZoneSize() const
{
  return 1;
}

void OSXComputer::enable()
{
  // watch the clipboard
  m_clipboardTimer = m_events->newTimer(1.0, nullptr);
  m_events->addHandler(EventTypes::Timer, m_clipboardTimer, [this](const auto &) { checkClipboards(); });

  m_axTimer = m_events->newTimer(1.0, nullptr);
  m_events->addHandler(EventTypes::Timer, m_axTimer, [this](const auto &) { checkAXPermissions(); });

  if (m_isPrimary) {
    // FIXME -- start watching jump zones

    // kCGEventTapOptionDefault = 0x00000000 (Missing in 10.4, so specified literally)
    m_eventTapPort = CGEventTapCreate(
        kCGHIDEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault, kCGEventMaskForAllEvents, handleCGInputEvent,
        this
    );
  } else {
    // FIXME -- prevent system from entering power save mode

    hideCursor();

    // warp the mouse to the cursor center
    const auto current = shape();
    fakeMouseMove(current.m_xCenter, current.m_yCenter);

    // there may be a better way to do this, but we register an event handler even if we're
    // not on the primary display (acting as a client). This way, if a local event comes in
    // (either keyboard or mouse), we can make sure to show the cursor if we've hidden it.
    m_eventTapPort = CGEventTapCreate(
        kCGHIDEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault, kCGEventMaskForAllEvents,
        handleCGInputEventSecondary, this
    );
  }

  if (m_eventTapPort) {
    m_eventTapRLSR = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, m_eventTapPort, 0);
    if (m_eventTapRLSR) {
      // Run the event tap on a dedicated thread with its own CFRunLoop so it fires
      // independently of whatever event loop the calling thread runs (e.g. QCoreApplication).
      // Use a semaphore to ensure m_eventTapRunLoop is set before enable() returns.
      auto sem = dispatch_semaphore_create(0);
      m_eventTapThread = std::thread([this, sem]() {
        // ours too: disable() still uses it if this thread ended by itself
        m_eventTapRunLoop = (CFRunLoopRef)CFRetain(CFRunLoopGetCurrent());
        CFRunLoopAddSource(m_eventTapRunLoop, m_eventTapRLSR, kCFRunLoopDefaultMode);
        dispatch_semaphore_signal(sem);
        CFRunLoopRun();
        CFRunLoopRemoveSource(CFRunLoopGetCurrent(), m_eventTapRLSR, kCFRunLoopDefaultMode);
      });
      dispatch_semaphore_wait(sem, DISPATCH_TIME_FOREVER);
      dispatch_release(sem);
    } else {
      LOG_ERR("failed to create a CFRunLoopSourceRef for the quartz event tap");
    }
  } else {
    LOG_ERR("failed to create quartz event tap");
  }
}

void OSXComputer::disable()
{
  showCursor();

  // FIXME -- stop watching jump zones, stop capturing input

  if (m_eventTapThread.joinable()) {
    stopRunLoop(m_eventTapRunLoop);
    m_eventTapThread.join();
    CFRelease(m_eventTapRunLoop);
    m_eventTapRunLoop = nullptr;
  }

  if (m_eventTapRLSR) {
    CFRelease(m_eventTapRLSR);
    m_eventTapRLSR = nullptr;
  }

  if (m_eventTapPort) {
    CGEventTapEnable(m_eventTapPort, false);
    CFMachPortInvalidate(m_eventTapPort);
    CFRelease(m_eventTapPort);
    m_eventTapPort = nullptr;
  }
  // FIXME -- allow system to enter power saving mode

  if (m_clipboardTimer != nullptr) {
    m_events->removeHandler(EventTypes::Timer, m_clipboardTimer);
    m_events->deleteTimer(m_clipboardTimer);
    m_clipboardTimer = nullptr;
  }

  if (m_axTimer != nullptr) {
    m_events->removeHandler(EventTypes::Timer, m_axTimer);
    m_events->deleteTimer(m_axTimer);
    m_axTimer = nullptr;
  }

  m_isOnComputer = m_isPrimary;
}

void OSXComputer::enter()
{
  m_isOnComputer = true;
  showCursor();

  if (m_isPrimary) {
    // re-couple the mouse to the cursor, undoing the capture from leave()
    CGAssociateMouseAndMouseCursorPosition(true);
    setZeroSuppressionInterval();
  } else {
    // reset buttons
    m_buttonState.reset();

    const auto result = IOPMAssertionDeclareUserActivity(
        CFSTR("Actual Control client entry"), kIOPMUserActiveLocal, &m_userActivityAssertionID
    );
    if (result != kIOReturnSuccess) {
      LOG_WARN("failed to declare user activity: %d", result);
    }

    avoidSupression();
  }
}

bool OSXComputer::canLeave()
{
  return true;
}

void OSXComputer::leave()
{
  hideCursor();

  if (m_isPrimary) {
    avoidHesitatingCursor();

    // capture the mouse: freeze the cursor so no local app sees motion while on
    // a client (onMouseMove reads raw deltas instead). must follow hideCursor(),
    // which re-associates. re-coupled in enter()/disable().
    CGAssociateMouseAndMouseCursorPosition(false);
  } else {
    // a zoom drag cut short by leaving keeps no magnifying glass pointer
    deskflow::osx::zoom::cancelDrag();
  }

  // now off computer
  m_isOnComputer = false;
  // Mission Control shows the cursor over any hiding: close it, then hide
  // again until its closing animation is over. A file drag being cancelled
  // still owns the cursor here, so look again once the drag is over.
  const bool closed = closeMissionControlHidingCursor();
  m_missionControlRecheck = !closed && m_fileDragCancelledOnLeave;
  m_missionControlVisibleTicks = 0;
  m_fileDragCancelledOnLeave = false;
  startCursorHideRetries(closed || m_missionControlRecheck ? 2.0 : 1.0);
}

bool OSXComputer::setClipboard(ClipboardID, const IClipboard *src)
{
  if (src != nullptr) {
    LOG_DEBUG("setting clipboard");
    return m_pasteboard.copyFrom(src);
  }
  return true;
}

void OSXComputer::checkClipboards()
{
  LOG_VERBOSE("checking clipboard");
  if (m_pasteboard.synchronize()) {
    LOG_DEBUG("clipboard changed");
    sendClipboardEvent(EventTypes::ClipboardGrabbed, kClipboardClipboard);
    sendClipboardEvent(EventTypes::ClipboardGrabbed, kClipboardSelection);
  }
}

void OSXComputer::openScreensaver(bool notify)
{
  m_screensaverNotify = notify;
  if (!m_screensaverNotify) {
    m_screensaver->disable();
  }
}

void OSXComputer::closeScreensaver()
{
  if (!m_screensaverNotify) {
    m_screensaver->enable();
  }
}

void OSXComputer::screensaver(bool activate)
{
  if (activate) {
    m_screensaver->activate();
  } else {
    m_screensaver->deactivate();
  }
}

void OSXComputer::resetOptions()
{
  m_trackpadGestures = true;
  m_touchIdInMenuBar = false;
}

void OSXComputer::setOptions(const OptionsList &options)
{
  for (size_t i = 0; i + 1 < options.size(); i += 2) {
    if (options[i] == kOptionTrackpadGestures) {
      m_trackpadGestures = (options[i + 1] != 0);
      LOG_DEBUG("trackpad gestures %s", m_trackpadGestures ? "enabled" : "disabled");
    } else if (options[i] == kOptionTouchIdInMenuBar) {
      m_touchIdInMenuBar = (options[i + 1] != 0);
      LOG_DEBUG("touch id for screen unlock in the %s", m_touchIdInMenuBar ? "menu bar" : "panel");
    }
  }
}

void OSXComputer::setSequenceNumber(uint32_t seqNum)
{
  m_sequenceNumber = seqNum;
}

bool OSXComputer::isPrimary() const
{
  return m_isPrimary;
}

void OSXComputer::sendEvent(EventTypes type, void *data) const
{
  m_events->addEvent(Event(type, getEventTarget(), data));
}

void OSXComputer::sendClipboardEvent(EventTypes type, ClipboardID id) const
{
  ClipboardInfo *info = (ClipboardInfo *)malloc(sizeof(ClipboardInfo));
  info->m_id = id;
  info->m_sequenceNumber = m_sequenceNumber;
  sendEvent(type, info);
}

void OSXComputer::displayReconfigurationCallback(
    CGDirectDisplayID displayID, CGDisplayChangeSummaryFlags flags, void *inUserData
)
{
  // Closing or opening the lid when an external monitor is
  // connected causes an kCGDisplayBeginConfigurationFlag event
  CGDisplayChangeSummaryFlags mask = kCGDisplayBeginConfigurationFlag | kCGDisplayMovedFlag | kCGDisplaySetModeFlag |
                                     kCGDisplayAddFlag | kCGDisplayRemoveFlag | kCGDisplayEnabledFlag |
                                     kCGDisplayDisabledFlag | kCGDisplayMirrorFlag | kCGDisplayUnMirrorFlag |
                                     kCGDisplayDesktopShapeChangedFlag;

  LOG_VERBOSE("event: display was reconfigured: %x %x %x", flags, mask, flags & mask);

  if (flags & mask) { /* Something actually did change */
    LOG_VERBOSE("event: computer changed shape; refreshing dimensions");
    s_callbackTargets.with(inUserData, [displayID, flags](OSXComputer &computer) {
      if (!computer.updateComputerShape(displayID, flags)) {
        LOG_ERR("failed to update computer shape during display reconfiguration");
      }
    });
  }
}

// called if a fast user switch occurs
pascal OSStatus OSXComputer::userSwitchCallback(EventHandlerCallRef nextHandler, EventRef theEvent, void *inUserData)
{
  s_callbackTargets.with(inUserData, [kind = GetEventKind(theEvent)](const OSXComputer &computer) {
    if (kind == kEventSystemUserSessionDeactivated) {
      LOG_DEBUG("user session deactivated");
      computer.sendEvent(EventTypes::ComputerSuspend);
    } else if (kind == kEventSystemUserSessionActivated) {
      LOG_DEBUG("user session activated");
      computer.sendEvent(EventTypes::ComputerResume);
    }
  });
  return (CallNextEventHandler(nextHandler, theEvent));
}

IKeyState *OSXComputer::getKeyState() const
{
  return m_keyState;
}

bool OSXComputer::updateComputerShape(const CGDirectDisplayID, const CGDisplayChangeSummaryFlags flags)
{
  return updateComputerShape();
}

bool OSXComputer::updateComputerShape()
{
  // get info for each display
  CGDisplayCount displayCount = 0;

  if (CGGetActiveDisplayList(0, nullptr, &displayCount) != CGDisplayNoErr) {
    return false;
  }

  if (displayCount == 0) {
    return false;
  }

  CGDirectDisplayID *displays = new CGDirectDisplayID[displayCount];
  if (displays == nullptr) {
    return false;
  }

  if (CGGetActiveDisplayList(displayCount, displays, &displayCount) != CGDisplayNoErr) {
    delete[] displays;
    return false;
  }

  // get smallest rect enclosing all display rects
  CGRect totalBounds = CGRectZero;
  for (CGDisplayCount i = 0; i < displayCount; ++i) {
    CGRect bounds = CGDisplayBounds(displays[i]);
    totalBounds = CGRectUnion(totalBounds, bounds);
  }

  // get shape of default computer
  Shape shape;
  shape.m_x = (int32_t)totalBounds.origin.x;
  shape.m_y = (int32_t)totalBounds.origin.y;
  shape.m_w = (int32_t)totalBounds.size.width;
  shape.m_h = (int32_t)totalBounds.size.height;

  // get center of default computer
  CGDirectDisplayID main = CGMainDisplayID();
  const CGRect rect = CGDisplayBounds(main);
  shape.m_xCenter = (rect.origin.x + rect.size.width) / 2;
  shape.m_yCenter = (rect.origin.y + rect.size.height) / 2;

  delete[] displays;
  {
    std::scoped_lock lock{m_positionMutex};
    m_shape = shape;
  }

  // We want to notify the peer computer whether we are primary computer or not
  sendEvent(EventTypes::ComputerShapeChanged);

  LOG_DEBUG(
      "computer shape: center=%d,%d size=%dx%d on %u %s", shape.m_x, shape.m_y, shape.m_w, shape.m_h, displayCount,
      (displayCount == 1) ? "display" : "displays"
  );

  return true;
}

bool OSXComputer::checkAXPermissions()
{
  if (AXIsProcessTrusted()) {
    return true;
  }
  LOG_CRIT("process is not trusted anymore, quitting");
  // This can run on the event-tap thread. Let Quit drive cleanup on the event
  // queue thread, serializing cursor retries/restoration and avoiding a join
  // of the event-tap thread from itself in disable().
  App &app = App::instance();
  app.getEvents()->addEvent(Event(EventTypes::Quit, nullptr, new ExitEventData(s_exitFailed)));
  return false;
}

char *OSXComputer::CFStringRefToUTF8String(CFStringRef aString)
{
  if (aString == nullptr) {
    return nullptr;
  }

  CFIndex length = CFStringGetLength(aString);
  CFIndex maxSize = CFStringGetMaximumSizeForEncoding(length, kCFStringEncodingUTF8);
  char *buffer = (char *)malloc(maxSize);

  if (!CFStringGetCString(aString, buffer, maxSize, kCFStringEncodingUTF8)) {
    free(buffer);
    buffer = nullptr;
  }

  return buffer;
}

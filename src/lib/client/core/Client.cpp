/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016, 2026 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#include "client/core/Client.h"

#include "base/IEventQueue.h"
#include "base/Log.h"
#include "client/proxy/ServerProxy1_9.h"
#include "common/Settings.h"
#include "deskflow/Computer.h"
#include "net/ISocketFactory.h"

//
// Client
//

Client::DisconnectRequest::DisconnectRequest(Kind kind, const char *message)
    : m_kind(kind),
      m_message(message != nullptr ? message : "")
{
}

Client::DisconnectRequest::DisconnectRequest(deskflow::core::ConnectionRefusal reason, const char *message)
    : m_kind(Kind::Refuse),
      m_refusalReason(reason),
      m_message(message != nullptr ? message : "")
{
}

Client::Client(
    IEventQueue *events, const std::string &name, const NetworkAddress &address, ISocketFactory *socketFactory,
    deskflow::Computer *computer
)
    : m_name(name),
      m_serverAddress(address),
      m_socketFactory(socketFactory),
      m_computer(computer),
      m_events(events),
      m_useSecureNetwork(Settings::value(Settings::Security::TlsEnabled).toBool())
{
  assert(m_socketFactory != nullptr);
  assert(m_computer != nullptr);

  // register suspend/resume event handlers
  m_events->addHandler(EventTypes::ComputerSuspend, getEventTarget(), [this](const auto &) { handleSuspend(); });
  m_events->addHandler(EventTypes::ComputerResume, getEventTarget(), [this](const auto &) { handleResume(); });
}

Client::~Client()
{
  m_events->removeHandler(EventTypes::ComputerSuspend, getEventTarget());
  m_events->removeHandler(EventTypes::ComputerResume, getEventTarget());

  cleanupTimer();
  cleanupComputer();
  cleanupConnecting();
  cleanupConnection();
  delete m_socketFactory;
}

void *Client::getEventTarget() const
{
  return m_computer->getEventTarget();
}

void Client::getShape(int32_t &x, int32_t &y, int32_t &w, int32_t &h) const
{
  m_computer->getShape(x, y, w, h);
}

void Client::getCursorPos(int32_t &x, int32_t &y) const
{
  m_computer->getCursorPos(x, y);
}

void Client::enter(int32_t xAbs, int32_t yAbs, uint32_t, KeyModifierMask mask, bool)
{
  m_active = true;
  if (m_relativeMouseMoves && m_hasRelativeRestorePosition) {
    xAbs = m_relativeRestoreX;
    yAbs = m_relativeRestoreY;
    LOG_VERBOSE("using relative restore position: %d,%d", xAbs, yAbs);
  }
  m_mouseUpSinceEnter = false;
  m_computer->mouseMove(xAbs, yAbs);
  m_computer->enter(mask);

  if (m_fileDragReturning) {
    m_fileDragReturning = false;
    std::vector<std::string> paths;
    paths.swap(m_fileDragOutPaths);
    m_leftButtonDown = true;
    m_fileDragReported = false;
    if (!m_computer->beginLocalFileDrag(paths)) {
      LOG_WARN("file drag: could not resume the original drag here");
    }
  }

  if (m_fileDragReceiver && m_fileDragReceiver->startPending()) {
    m_fileDragReceiver->startDrag();
  }
}

bool Client::leave()
{
  if (m_relativeMouseMoves) {
    saveRelativeRestorePosition();
  }
  m_active = false;

  m_computer->leave();

  if (m_enableClipboard) {
    // send clipboards that we own and that have changed
    for (ClipboardID id = 0; id < kClipboardEnd; ++id) {
      if (m_ownClipboard[id]) {
        sendClipboard(id);
      }
    }
  }

  return true;
}

void Client::keyDown(KeyID id, KeyModifierMask mask, KeyButton button, const std::string &lang)
{
  m_computer->keyDown(id, mask, button, lang);
}

void Client::keyRepeat(KeyID id, KeyModifierMask mask, int32_t count, KeyButton button, const std::string &lang)
{
  m_computer->keyRepeat(id, mask, count, button, lang);
}

void Client::keyUp(KeyID id, KeyModifierMask mask, KeyButton button)
{
  m_computer->keyUp(id, mask, button);
}

void Client::mouseDown(ButtonID id)
{
  if (id == kButtonLeft) {
    m_fileDragOutPaths.clear();
    m_fileDragReturning = false;
    m_leftButtonDown = true;
    m_fileDragCheckedAt = 0;
  }
  m_computer->mouseDown(id);
}

void Client::mouseUp(ButtonID id)
{
  m_mouseUpSinceEnter = true;
  m_computer->mouseUp(id);
  if (id == kButtonLeft) {
    m_leftButtonDown = false;
    m_fileDragOutPaths.clear();
    m_fileDragReturning = false;
    updateFileDragState(true);
  }
}

void Client::mouseMove(int32_t x, int32_t y)
{
  m_computer->mouseMove(x, y);
  if (m_leftButtonDown) {
    updateFileDragState(false);
  }
}

void Client::mouseRelativeMove(int32_t dx, int32_t dy)
{
  m_computer->mouseRelativeMove(dx, dy);
}

void Client::mouseWheel(int32_t xDelta, int32_t yDelta)
{
  m_computer->mouseWheel(xDelta, yDelta);
}

void Client::screensaver(bool activate)
{
  m_computer->screensaver(activate);
}

void Client::resetOptions()
{
  m_relativeMouseMoves = false;
  m_hasRelativeRestorePosition = false;
  m_computer->resetOptions();
}

void Client::setOptions(const OptionsList &options)
{
  if (options.size() % 2 != 0) {
    LOG_ERR("options are the incorrect size, can not process them");
    return;
  }

  for (auto index = options.begin(); index != options.end(); ++index) {
    const OptionID id = *index;
    if (id == kOptionClipboardSharing) {
      index++;
      if (index != options.end()) {
        if (!*index) {
          LOG_INFO("clipboard sharing disabled by server");
        }
        m_enableClipboard = *index;
      }
    } else if (id == kOptionClipboardSharingSize) {
      index++;
      if (index != options.end()) {
        m_maximumClipboardSize = *index;
      }
    } else if (id == kOptionRelativeMouseMoves) {
      index++;
      if (index != options.end()) {
        m_relativeMouseMoves = (*index != 0);
        if (m_relativeMouseMoves && m_ready && !m_hasRelativeRestorePosition) {
          saveRelativeRestorePosition();
        }
      }
    }
  }

  if (m_enableClipboard && !m_maximumClipboardSize) {
    m_enableClipboard = false;
    LOG_INFO("clipboard sharing is disabled because the server set the maximum clipboard size to 0");
  }

  m_computer->setOptions(options);
}

void Client::saveRelativeRestorePosition()
{
  m_computer->getCursorPos(m_relativeRestoreX, m_relativeRestoreY);
  m_hasRelativeRestorePosition = true;
  LOG_VERBOSE("saved relative restore position: %d,%d", m_relativeRestoreX, m_relativeRestoreY);
}

std::string Client::getName() const
{
  return m_name;
}

void Client::sendEvent(EventTypes type)
{
  m_events->addEvent(Event(type, getEventTarget()));
}

void Client::handleShapeChanged()
{
  LOG_DEBUG("resolution changed");
  m_server->onInfoChanged();
}

void Client::trackpadEvent(const std::string &bytes)
{
  m_computer->trackpadEvent(bytes);
}

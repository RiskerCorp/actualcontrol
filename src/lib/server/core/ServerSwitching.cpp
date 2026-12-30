/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers.
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

// Server: moving the cursor to another computer

#include "server/core/Server.h"

#include "deskflow/ScreenUnlock.h"

#include "base/Log.h"
#include "deskflow/Computer.h"
#include "server/PrimaryClient.h"

using namespace deskflow::server;

void Server::switchComputer(BaseClientProxy *dst, int32_t x, int32_t y, bool forScreensaver)
{
  assert(dst != nullptr);

  int32_t dx;
  int32_t dy;
  int32_t dw;
  int32_t dh;
  dst->getShape(dx, dy, dw, dh);

  // any of these conditions seem to trigger when the portal permission dialog
  // is visible on wayland. this was previously an assert, but that's pretty
  // annoying since it makes the mouse unusable on the server and you'll have to
  // ssh into your machine to kill it. better to just log a warning.
  if (x < dx) {
    LOG_WARN(
        "on switch, x (%d) is less than the left boundary dx (%d)", //
        x, dx
    );
  }
  if (y < dy) {
    LOG_WARN(
        "on switch, y (%d) is less than the top boundary dy (%d)", //
        y, dy
    );
  }
  if (x >= dx + dw) {
    LOG_WARN(
        "on switch, x (%d) exceeds the right boundary (dx + width = %d)", //
        x, dx + dw
    );
  }
  if (y >= dy + dh) {
    LOG_WARN(
        "on switch, y (%d) exceeds the bottom boundary (dy + height = %d)", //
        y, dy + dh
    );
  }

  assert(m_active != nullptr);

  LOG_INFO("switch from \"%s\" to \"%s\" at %d,%d", getName(m_active).c_str(), getName(dst).c_str(), x, y);

  // stop waiting to switch
  stopSwitch();

  // record new position
  m_x = x;
  m_y = y;
  m_xDelta = 0;
  m_yDelta = 0;
  m_xDelta2 = 0;
  m_yDelta2 = 0;

  // wrapping means leaving the active computer and entering it again.
  // since that's a waste of time we skip that and just warp the
  // mouse.
  if (m_active != dst) {
    // a file drag is crossing over: end it here first. the cancel key is
    // tagged so our event tap lets it through to the local app.
    std::vector<std::string> fileDragPaths;
    fileDragPaths.swap(m_fileDragPaths);
    if (!fileDragPaths.empty() &&
        (m_active != m_primaryClient || dst == m_primaryClient || !m_primaryClient->getDraggedFiles(fileDragPaths))) {
      // stale: the drag ended since the switch was first attempted
      fileDragPaths.clear();
    }
    if (!fileDragPaths.empty()) {
      m_primaryClient->cancelLocalDrag();
    }

    // our drag comes back from the client it was handed to before the drop:
    // the client ends its drag, and we drag our files again once entered
    std::vector<std::string> fileDragBackPaths;
    if (m_fileDragBack && m_active == m_fileDragOutTo && dst == m_primaryClient) {
      m_active->requestFileDragHandOver();
      fileDragBackPaths.swap(m_fileDragOutPaths);
    }
    if (m_fileDragBack && m_active == m_primaryClient && dst == m_fileDragInFrom) {
      if (m_fileDragReceiver->abortUndropped()) {
        m_primaryClient->cancelLocalDrag();
      }
      dst->returnFileDrag();
    }
    m_fileDragInFrom = nullptr;
    m_fileDragBack = false;
    m_fileDragOutTo = nullptr;
    m_fileDragOutPaths.clear();

    // a file drag comes back from a client: ask it for the files before leaving
    m_fileDragReturnExpected = false;
    if (m_fileDragReturnFrom != nullptr && m_fileDragReturnFrom == m_active && dst == m_primaryClient &&
        m_active->isDraggingFiles()) {
      m_active->requestFileDragHandOver();
      m_fileDragInFrom = m_active;
      m_fileDragReturnExpected = true;
      m_fileDragReturnReleased = false;
    }
    m_fileDragReturnFrom = nullptr;

    // leave active computer
    if (!m_active->leave()) {
      // cannot leave computer
      LOG_WARN("can't leave computer");
      return;
    }

    // update the primary client's clipboards if we're leaving the
    // primary computer.
    if (m_active == m_primaryClient && m_enableClipboard) {
      for (ClipboardID id = 0; id < kClipboardEnd; ++id) {
        const ClipboardInfo &clipboard = m_clipboards[id];
        if (clipboard.m_clipboardOwner == getName(m_primaryClient)) {
          onClipboardChanged(m_primaryClient, id, clipboard.m_clipboardSeqNum);
        }
      }
    }

#if defined(__APPLE__)
    if (dst != m_primaryClient) {
      std::string secureInputApplication = m_primaryClient->getSecureInputApp();
      if (secureInputApplication != "") {
        // display notification on the server
        m_primaryClient->secureInputNotification(secureInputApplication);
        // display notification on the client
        dst->secureInputNotification(secureInputApplication);
      }
    }
#endif

    // cut over
    m_active = dst;

    // increment enter sequence number
    ++m_seqNum;

    // announce the dragged files so the client can start the drag on enter
    if (!fileDragPaths.empty() && m_active->startFileDrag(fileDragPaths)) {
      m_fileDragOutTo = m_active;
      m_fileDragOutPaths = std::move(fileDragPaths);
    }

    // enter new computer
    m_active->enter(x, y, m_seqNum, m_primaryClient->getToggleMask(), forScreensaver);

    if (!fileDragBackPaths.empty() && !m_primaryClient->beginLocalFileDrag(fileDragBackPaths)) {
      LOG_WARN("file drag: could not drag the files again here");
    }

    // leaving the locked client: the prompt is for it only (and keeps the
    // key focus here otherwise)
    if (m_screenUnlockFor != nullptr && m_screenUnlockFor != m_active) {
      m_screenUnlockFor = nullptr;
      m_screenUnlockToken.clear();
      m_primaryClient->getComputer()->cancelUserAuthentication();
    }

    // entering a locked client: offer to unlock it with Touch ID here
    if (m_active != m_primaryClient) {
      requestScreenUnlock(m_active);
    }

    if (m_enableClipboard) {
      // send the clipboard data to new active computer
      for (ClipboardID id = 0; id < kClipboardEnd; ++id) {
        // Hackity hackity hack
        if (m_clipboards[id].m_clipboard.marshall().size() > (m_maximumClipboardSize * 1024)) {
          continue;
        }
        m_active->setClipboard(id, &m_clipboards[id].m_clipboard);
      }
    }

    auto *info = new Server::SwitchToComputerInfo(m_active->getName());
    m_events->addEvent(Event(EventTypes::ServerComputerSwitched, this, info));
  } else {
    m_active->mouseMove(x, y);
  }
}

void Server::jumpToComputer(BaseClientProxy *newComputer)
{
  assert(newComputer != nullptr);

  // record the current cursor position on the active computer
  m_active->setJumpCursorPos(m_x, m_y);

  // get the last cursor position on the target computer
  int32_t x;
  int32_t y;
  newComputer->getJumpCursorPos(x, y);

  switchComputer(newComputer, x, y, false);
}

void Server::handleSwitchToComputerEvent(const Event &event)
{
  const auto *info = static_cast<SwitchToComputerInfo *>(event.getData());

  ClientList::const_iterator index = m_clients.find(info->m_computer);
  if (index == m_clients.end()) {
    LOG_VERBOSE("computer \"%s\" not active", info->m_computer.c_str());
  } else {
    jumpToComputer(index->second);
  }
}

void Server::handleSwitchInDirectionEvent(const Event &event)
{
  const auto *info = static_cast<SwitchInDirectionInfo *>(event.getData());

  // jump to computer in chosen direction from center of this computer
  int32_t x = m_x;
  int32_t y = m_y;
  BaseClientProxy *newComputer = getNeighbor(m_active, info->m_direction, x, y);
  if (newComputer == nullptr) {
    LOG_VERBOSE("no neighbor %s", Config::dirName(info->m_direction));
  } else {
    jumpToComputer(newComputer);
  }
}

void Server::handleToggleComputerEvent(const Event &)
{
  // Get the list of connected computers in config order
  std::vector<std::string> computers;
  getClients(computers);

  if (computers.size() < 2) {
    LOG_ERR("not enough computers to toggle");
    return;
  }

  // Find the current active computer
  std::string currentComputer = getName(m_active);
  auto it = std::ranges::find(computers, currentComputer);
  if (it == computers.end()) {
    LOG_ERR("current computer not found in list");
    return;
  }

  // Find the next computer
  auto nextIt = it + 1;
  if (nextIt == computers.end()) {
    nextIt = computers.begin();
  }

  // Find the client for the next computer
  ClientList::const_iterator clientIt = m_clients.find(*nextIt);
  if (clientIt == m_clients.end()) {
    LOG_ERR("next computer not active");
    return;
  }

  jumpToComputer(clientIt->second);
}

void Server::onScreensaver(bool activated)
{
  LOG_DEBUG("onScreenSaver %s", activated ? "activated" : "deactivated");

  if (activated) {
    // save current computer and position
    m_activeSaver = m_active;
    m_xSaver = m_x;
    m_ySaver = m_y;

    // jump to primary computer
    if (m_active != m_primaryClient) {
      switchComputer(m_primaryClient, 0, 0, true);
    }
  } else {
    // jump back to previous computer and position.  we must check
    // that the position is still valid since the computer may have
    // changed resolutions while the computer saver was running.
    if (m_activeSaver != nullptr && m_activeSaver != m_primaryClient) {
      // check position
      BaseClientProxy *computer = m_activeSaver;
      int32_t x;
      int32_t y;
      int32_t w;
      int32_t h;
      computer->getShape(x, y, w, h);
      int32_t zoneSize = getJumpZoneSize(computer);
      if (m_xSaver < x + zoneSize) {
        m_xSaver = x + zoneSize;
      } else if (m_xSaver >= x + w - zoneSize) {
        m_xSaver = x + w - zoneSize - 1;
      }
      if (m_ySaver < y + zoneSize) {
        m_ySaver = y + zoneSize;
      } else if (m_ySaver >= y + h - zoneSize) {
        m_ySaver = y + h - zoneSize - 1;
      }

      // jump
      switchComputer(computer, m_xSaver, m_ySaver, false);
    }

    // reset state
    m_activeSaver = nullptr;
  }

  // send message to all clients
  for (ClientList::const_iterator index = m_clients.begin(); index != m_clients.end(); ++index) {
    BaseClientProxy *client = index->second;
    client->screensaver(activated);
  }
}

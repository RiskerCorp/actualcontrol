/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers.
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

// Server: when the cursor may leave a computer (locks, corners, double tap, delay)

#include "server/core/Server.h"

#include "base/Log.h"
#include "deskflow/OptionTypes.h"
#include "server/PrimaryClient.h"

using namespace deskflow::server;

uint32_t Server::getActivePrimarySides() const
{
  using enum DirectionMask;
  using enum Direction;
  uint32_t sides = 0;
  if (!isLockedToComputerServer()) {
    if (hasAnyNeighbor(m_primaryClient, Left)) {
      sides |= static_cast<int>(LeftMask);
    }
    if (hasAnyNeighbor(m_primaryClient, Right)) {
      sides |= static_cast<int>(RightMask);
    }
    if (hasAnyNeighbor(m_primaryClient, Top)) {
      sides |= static_cast<int>(TopMask);
    }
    if (hasAnyNeighbor(m_primaryClient, Bottom)) {
      sides |= static_cast<int>(BottomMask);
    }
  }
  return sides;
}

bool Server::isLockedToComputerServer() const
{
  // locked if scroll-lock is toggled on
  return m_lockedToComputer;
}

bool Server::isLockedToComputer() const
{
  if (m_disableLockToComputer) {
    return false;
  }

  // locked if we say we're locked
  if (isLockedToComputerServer()) {
    if (!m_defaultLockToComputerState) {
      LOG_INFO("cursor is locked to computer, check scroll lock key");
    }
    return true;
  }

  // locked if primary says we're locked
  if (m_primaryClient->isLockedToComputer()) {
    return true;
  }

  // not locked
  return false;
}

bool Server::isSwitchOkay(
    BaseClientProxy *newComputer, Direction dir, int32_t x, int32_t y, int32_t xActive, int32_t yActive
)
{
  LOG_VERBOSE("try to leave \"%s\" on %s", getName(m_active).c_str(), Config::dirName(dir));

  // is there a neighbor?
  if (newComputer == nullptr) {
    // there's no neighbor.  we don't want to switch and we don't
    // want to try to switch later.
    LOG_VERBOSE("no neighbor %s", Config::dirName(dir));
    stopSwitch();
    return false;
  }

  // should we switch or not?
  bool preventSwitch = false;
  bool allowSwitch = false;

  // note if the switch direction has changed.  save the new
  // direction and computer if so.
  bool isNewDirection = (dir != m_switchDir);
  if (isNewDirection || m_switchComputer == nullptr) {
    m_switchDir = dir;
    m_switchComputer = newComputer;
  }

  // is this a double tap and do we care?
  if (!allowSwitch && m_switchTwoTapDelay > 0.0) {
    if (isNewDirection || !isSwitchTwoTapStarted() || !shouldSwitchTwoTap()) {
      // tapping a different or new edge or second tap not
      // fast enough.  prepare for second tap.
      preventSwitch = true;
      startSwitchTwoTap();
    } else {
      // got second tap
      allowSwitch = true;
    }
  }

  // if waiting before a switch then prepare to switch later
  if (!allowSwitch && m_switchWaitDelay > 0.0) {
    if (isNewDirection || !isSwitchWaitStarted()) {
      startSwitchWait(x, y);
    }
    preventSwitch = true;
  }

  // are we in a locked corner?  first check if computer has the option set
  // and, if not, check the global options.
  const Config::ScreenOptions *options = m_config->getOptions(getName(m_active));
  if (options == nullptr || !options->contains(kOptionComputerSwitchCorners)) {
    options = m_config->getOptions("");
  }
  if (options != nullptr && options->contains(kOptionComputerSwitchCorners)) {
    // get corner mask and size
    Config::ScreenOptions::const_iterator i = options->find(kOptionComputerSwitchCorners);
    auto corners = static_cast<uint32_t>(i->second);
    i = options->find(kOptionComputerSwitchCornerSize);
    int32_t size = 0;
    if (i != options->end()) {
      size = i->second;
    }
    // see if we're in a locked corner
    if ((getCorner(m_active, xActive, yActive, size) & corners) != 0) {
      // yep, no switching
      LOG_VERBOSE("locked in corner");
      preventSwitch = true;
      stopSwitch();
    }
  }

  // ignore if mouse is locked to computer and don't try to switch later,
  // unless the user is dragging files across to a computer that takes them
  if (!preventSwitch && !canHandOverFileDrag(newComputer) && isLockedToComputer()) {
    LOG_VERBOSE("locked to computer");
    preventSwitch = true;
    stopSwitch();
  }

  return !preventSwitch;
}

void Server::noSwitch(int32_t x, int32_t y)
{
  armSwitchTwoTap(x, y);
  stopSwitchWait();
}

void Server::stopSwitch()
{
  if (m_switchComputer != nullptr) {
    m_switchComputer = nullptr;
    m_switchDir = Direction::NoDirection;
    stopSwitchTwoTap();
    stopSwitchWait();
  }
}

void Server::startSwitchTwoTap()
{
  m_switchTwoTapEngaged = true;
  m_switchTwoTapArmed = false;
  m_switchTwoTapTimer.reset();
  LOG_VERBOSE("waiting for second tap");
}

void Server::armSwitchTwoTap(int32_t x, int32_t y)
{
  if (m_switchTwoTapEngaged) {
    if (m_switchTwoTapTimer.getTime() > m_switchTwoTapDelay) {
      // second tap took too long.  disengage.
      stopSwitchTwoTap();
    } else if (!m_switchTwoTapArmed) {
      // still time for a double tap.  see if we left the tap
      // zone and, if so, arm the two tap.
      int32_t ax;
      int32_t ay;
      int32_t aw;
      int32_t ah;
      m_active->getShape(ax, ay, aw, ah);
      int32_t tapZone = m_primaryClient->getJumpZoneSize();
      if (tapZone < m_switchTwoTapZone) {
        tapZone = m_switchTwoTapZone;
      }
      if (x >= ax + tapZone && x < ax + aw - tapZone && y >= ay + tapZone && y < ay + ah - tapZone) {
        // win32 can generate bogus mouse events that appear to
        // move in the opposite direction that the mouse actually
        // moved.  try to ignore that crap here.
        switch (m_switchDir) {
          using enum Direction;
        case Left:
          m_switchTwoTapArmed = (m_xDelta > 0 && m_xDelta2 > 0);
          break;

        case Right:
          m_switchTwoTapArmed = (m_xDelta < 0 && m_xDelta2 < 0);
          break;

        case Top:
          m_switchTwoTapArmed = (m_yDelta > 0 && m_yDelta2 > 0);
          break;

        case Bottom:
          m_switchTwoTapArmed = (m_yDelta < 0 && m_yDelta2 < 0);
          break;

        default:
          break;
        }
      }
    }
  }
}

void Server::stopSwitchTwoTap()
{
  m_switchTwoTapEngaged = false;
  m_switchTwoTapArmed = false;
}

bool Server::isSwitchTwoTapStarted() const
{
  return m_switchTwoTapEngaged;
}

bool Server::shouldSwitchTwoTap() const
{
  // this is the second tap if two-tap is armed and this tap
  // came fast enough
  return (m_switchTwoTapArmed && m_switchTwoTapTimer.getTime() <= m_switchTwoTapDelay);
}

void Server::startSwitchWait(int32_t x, int32_t y)
{
  stopSwitchWait();
  m_switchWaitX = x;
  m_switchWaitY = y;
  m_switchWaitTimer = m_events->newOneShotTimer(m_switchWaitDelay, this);
  LOG_VERBOSE("waiting to switch");
}

void Server::stopSwitchWait()
{
  if (m_switchWaitTimer != nullptr) {
    m_events->deleteTimer(m_switchWaitTimer);
    m_switchWaitTimer = nullptr;
  }
}

bool Server::isSwitchWaitStarted() const
{
  return (m_switchWaitTimer != nullptr);
}

uint32_t Server::getCorner(const BaseClientProxy *client, int32_t x, int32_t y, int32_t size) const
{
  assert(client != nullptr);

  // get client computer shape
  int32_t ax;
  int32_t ay;
  int32_t aw;
  int32_t ah;
  client->getShape(ax, ay, aw, ah);

  // check for x,y on the left or right
  int32_t xSide;
  if (x <= ax) {
    xSide = -1;
  } else if (x >= ax + aw - 1) {
    xSide = 1;
  } else {
    xSide = 0;
  }

  // check for x,y on the top or bottom
  int32_t ySide;
  if (y <= ay) {
    ySide = -1;
  } else if (y >= ay + ah - 1) {
    ySide = 1;
  } else {
    ySide = 0;
  }

  // a corner is where the display ends within size. of a client only the
  // rectangle around all its displays is known
  const auto isOnDisplay = [&](int32_t px, int32_t py) {
    if (client == m_primaryClient) {
      return m_primaryClient->isOnDisplay(px, py);
    }
    return px >= ax && px < ax + aw && py >= ay && py < ay + ah;
  };

  // if against the left or right then check if y is within size
  if (xSide != 0) {
    if (!isOnDisplay(x, y - size)) {
      return (xSide < 0) ? s_topLeftCornerMask : s_topRightCornerMask;
    } else if (!isOnDisplay(x, y + size)) {
      return (xSide < 0) ? s_bottomLeftCornerMask : s_bottomRightCornerMask;
    }
  }

  // if against the top or bottom then check if x is within size
  if (ySide != 0) {
    if (!isOnDisplay(x - size, y)) {
      return (ySide < 0) ? s_topLeftCornerMask : s_bottomLeftCornerMask;
    } else if (!isOnDisplay(x + size, y)) {
      return (ySide < 0) ? s_topRightCornerMask : s_bottomRightCornerMask;
    }
  }

  return s_noCornerMask;
}

void Server::handleSwitchWaitTimeout()
{
  // ignore if mouse is locked to computer
  if (!canHandOverFileDrag(m_switchComputer) && isLockedToComputer()) {
    LOG_VERBOSE("locked to computer");
    stopSwitch();
    return;
  }

  // switch computer
  switchComputer(m_switchComputer, m_switchWaitX, m_switchWaitY, false);
}

void Server::handleLockCursorToComputerEvent(const Event &event)
{
  const auto *info = static_cast<LockCursorToComputerInfo *>(event.getData());

  // choose new state
  bool newState;
  switch (info->m_state) {
  default:
  case LockCursorToComputerInfo::kOn:
    newState = true;
    break;

  case LockCursorToComputerInfo::kOff:
    newState = false;
    break;

  case LockCursorToComputerInfo::kToggle:
    newState = !m_lockedToComputer;
    break;
  }

  // enter new state
  if (newState != m_lockedToComputer) {
    m_lockedToComputer = newState;
    LOG_INFO("cursor %s current computer", m_lockedToComputer ? "locked to" : "unlocked from");

    m_primaryClient->reconfigure(getActivePrimarySides());
    if (!isLockedToComputerServer()) {
      stopRelativeMoves();
    }
  }
}

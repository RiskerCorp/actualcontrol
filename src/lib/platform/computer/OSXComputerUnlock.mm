/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2004 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

// OSXComputer: Touch ID and the lock screen

#include "platform/computer/OSXComputer.h"

#include "base/Event.h"
#include "base/Log.h"
#include "deskflow/ScreenUnlock.h"
#include "platform/OSXScreenUnlock.h"

//
// screen unlock (see deskflow/ScreenUnlock.h)
//

uint32_t OSXComputer::requestUserAuthentication(const std::string &reason)
{
  auto *events = m_events;
  void *target = getEventTarget();
  return deskflow::screenunlock::osx::authenticate(reason, [events, target](uint32_t request, bool success) {
    events->addEvent(Event(
        EventTypes::PrimaryComputerUserAuthenticated, target,
        new deskflow::screenunlock::UserAuthenticationData(request, success)
    ));
  });
}

void OSXComputer::cancelUserAuthentication()
{
  deskflow::screenunlock::osx::cancelAuthentication();
}

bool OSXComputer::isScreenLocked() const
{
  return deskflow::screenunlock::osx::isScreenLocked();
}

bool OSXComputer::hasScreenUnlockPassword() const
{
  return deskflow::screenunlock::osx::hasPassword();
}

bool OSXComputer::loadScreenUnlockPassword(std::string &password) const
{
  return deskflow::screenunlock::osx::loadPassword(password);
}

void OSXComputer::wakeDisplay()
{
  const auto result = IOPMAssertionDeclareUserActivity(
      CFSTR("Actual Control screen unlock"), kIOPMUserActiveLocal, &m_userActivityAssertionID
  );
  if (result != kIOReturnSuccess) {
    LOG_WARN("screen unlock: failed to declare user activity: %d", result);
  }
}

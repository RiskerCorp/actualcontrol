/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2004 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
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
  auto post = [events, target](uint32_t request, bool success) {
    events->addEvent(Event(
        EventTypes::PrimaryComputerUserAuthenticated, target,
        new deskflow::screenunlock::UserAuthenticationData(request, success)
    ));
  };

  // in the gui's menu bar icon, if the gui is there to show it
  if (m_touchIdInMenuBar && deskflow::screenunlock::menubar::available()) {
    deskflow::screenunlock::osx::cancelAuthentication();
    const auto request = deskflow::screenunlock::osx::nextRequest();
    deskflow::screenunlock::menubar::request(reason, [post, request, reason](auto answer) {
      using deskflow::screenunlock::menubar::Answer;
      if (answer != Answer::NotShown) {
        post(request, answer == Answer::Succeeded);
        return;
      }
      // the icon is folded behind the menu bar's « and Control Center's
      // icon could not be found: the panel instead
      LOG_DEBUG("screen unlock: no menu bar icon in sight, touch id in the panel");
      if (deskflow::screenunlock::osx::authenticate(reason, post, request) == 0) {
        post(request, false);
      }
    });
    return request;
  }
  deskflow::screenunlock::menubar::cancel();
  return deskflow::screenunlock::osx::authenticate(reason, post);
}

void OSXComputer::cancelUserAuthentication()
{
  deskflow::screenunlock::osx::cancelAuthentication();
  deskflow::screenunlock::menubar::cancel();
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

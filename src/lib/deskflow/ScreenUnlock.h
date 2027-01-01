/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-02 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "base/Event.h"

#include <cstdint>

/*!
Unlocking a locked client with Touch ID on the server.

The client tells the server when its screen locks (kMsgDScreenLockState) and
offers a one-time token if its user stored the login password in the client's
own Keychain. When the cursor enters that client the server asks for Touch ID
and sends the token back (kMsgCScreenUnlock); the client then types its
password into its lock screen. The password never leaves the client.

When the server is locked too, its own lock screen takes the Touch ID: once
the server unlocks, it sends the token to the client the cursor is on (or
was on, before the server's screen saver brought it back).
*/
namespace deskflow::screenunlock {

//! Keychain item (generic password) holding the client's login password
inline constexpr const char *kKeychainService = "Actual Control screen unlock";

//! kMsgDScreenLockState states
enum State : uint8_t
{
  Unlocked = 0,
  Locked = 1,
  //! locked, and the server may unlock it with the token
  Unlockable = 2,
};

//! Event data of EventTypes::PrimaryComputerUserAuthenticated
class UserAuthenticationData : public EventData
{
public:
  UserAuthenticationData(uint32_t request, bool success) : m_request(request), m_success(success)
  {
  }
  //! the number requestUserAuthentication() returned
  uint32_t m_request;
  bool m_success;
};

} // namespace deskflow::screenunlock

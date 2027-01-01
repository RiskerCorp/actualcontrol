/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016, 2026 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

// Client: unlocking this Mac for the server

#include "client/core/Client.h"

#include "arch/Arch.h"
#include "base/Log.h"
#include "base/Unicode.h"
#include "client/proxy/ServerProxy1_10.h"
#include "deskflow/Computer.h"
#include "deskflow/PacketStreamFilter.h"
#include "deskflow/ScreenUnlock.h"

#include <random>

//
// screen unlock with Touch ID on the server (see deskflow/ScreenUnlock.h)
//

namespace {

// a server key id no keyboard sends, for the typed password
const KeyButton kUnlockKeyButton = 0x1FE;

// after the display wakes (and a screen saver goes), the lock screen needs a
// moment before a click shows its password field, which then animates in
const double kUnlockClickDelay = 0.5;
const double kUnlockWakeDelay = 1.0;
const double kUnlockKeyInterval = 0.02;

std::string newScreenUnlockToken()
{
  std::random_device random;
  std::string token;
  static const char *const kHex = "0123456789abcdef";
  for (int i = 0; i < 32; ++i) {
    token += kHex[random() & 0xF];
  }
  return token;
}

} // namespace

void Client::setupScreenLock()
{
  const auto *proxy = dynamic_cast<ServerProxy1_10 *>(m_server);
  if (proxy == nullptr || !proxy->supportsScreenUnlock() || m_screenLockTimer != nullptr) {
    return;
  }
  m_screenLockState = -1;
  m_screenUnlockRetryAt = 0;
  m_screenLockTimer = m_events->newTimer(1.0, nullptr);
  m_events->addHandler(EventTypes::Timer, m_screenLockTimer, [this](const auto &) { checkScreenLock(); });
  checkScreenLock();
}

void Client::cleanupScreenLock()
{
  stopUnlockTyping();
  if (m_screenLockTimer != nullptr) {
    m_events->removeHandler(EventTypes::Timer, m_screenLockTimer);
    m_events->deleteTimer(m_screenLockTimer);
    m_screenLockTimer = nullptr;
  }
  m_screenUnlockToken.clear();
  m_screenLockState = -1;
}

void Client::checkScreenLock()
{
  auto *proxy = dynamic_cast<ServerProxy1_10 *>(m_server);
  if (proxy == nullptr || m_unlockTypeTimer != nullptr) {
    return;
  }

  using namespace deskflow::screenunlock;
  int state = Unlocked;
  if (m_computer->isScreenLocked()) {
    // only over TLS, and once the user stored the password here
    const bool unlockable =
        m_useSecureNetwork && Arch::time() >= m_screenUnlockRetryAt && m_computer->hasScreenUnlockPassword();
    state = unlockable ? Unlockable : Locked;
  }
  if (state == m_screenLockState) {
    return;
  }

  m_screenLockState = state;
  m_screenUnlockToken = state == Unlockable ? newScreenUnlockToken() : std::string();
  LOG_INFO(
      "screen unlock: screen %s",
      state == Unlocked ? "unlocked" : (state == Unlockable ? "locked, unlockable" : "locked")
  );
  proxy->sendScreenLockState(static_cast<uint8_t>(state), m_screenUnlockToken);
}

void Client::unlockScreen(const std::string &token)
{
  using namespace deskflow::screenunlock;
  if (token.empty() || token != m_screenUnlockToken || m_screenLockState != Unlockable) {
    LOG_WARN("screen unlock: ignored an unlock request with a stale token");
    return;
  }
  // a token is used once; offer a new one a little later if still locked
  m_screenUnlockToken.clear();
  m_screenUnlockRetryAt = Arch::time() + 5.0;

  if (!m_computer->isScreenLocked()) {
    LOG_INFO("screen unlock: already unlocked");
    return;
  }

  std::string password;
  if (!m_computer->loadScreenUnlockPassword(password)) {
    return;
  }
  stopUnlockTyping();
  m_unlockKeys = Unicode::UTF8ToUTF32(password);
  std::fill(password.begin(), password.end(), '\0');
  m_unlockKeys.push_back(kKeyReturn);
  m_unlockKeyIndex = 0;

  LOG_INFO("screen unlock: Touch ID confirmed on the server, unlocking");
  m_computer->wakeDisplay();
  dismissScreenSaver();
  const double now = Arch::time();
  m_unlockClickAt = now + kUnlockClickDelay;
  m_unlockTypeFrom = now + kUnlockWakeDelay;
  m_unlockTypeTimer = m_events->newTimer(kUnlockKeyInterval, nullptr);
  m_events->addHandler(EventTypes::Timer, m_unlockTypeTimer, [this](const auto &) { typeUnlockKey(); });
}

void Client::dismissScreenSaver()
{
  // A screen saver over the lock screen eats the first input it gets, and
  // waking the display does not dismiss it: a little mouse move does,
  // without typing anything.
  m_computer->mouseRelativeMove(2, 0);
  m_computer->mouseRelativeMove(-2, 0);
}

void Client::showPasswordField()
{
  // The lock screen hides its password field until a key or a click: typed
  // keys would show it but get lost while it animates in. Click where the
  // cursor is.
  m_computer->mouseDown(kButtonLeft);
  m_computer->mouseUp(kButtonLeft);
}

void Client::typeUnlockKey()
{
  if (m_unlockKeyIndex >= m_unlockKeys.size()) {
    stopUnlockTyping();
    LOG_DEBUG("screen unlock: password typed");
    return;
  }
  if (!m_computer->isScreenLocked()) {
    // Unlocked meanwhile, as with Touch ID on this computer itself: the click
    // and the rest of the password would go to whatever app is in front.
    stopUnlockTyping();
    LOG_INFO("screen unlock: unlocked meanwhile, not typing the password");
    return;
  }
  if (m_unlockClickAt != 0 && Arch::time() >= m_unlockClickAt) {
    m_unlockClickAt = 0;
    showPasswordField();
  }
  if (Arch::time() < m_unlockTypeFrom) {
    // the lock screen is not showing its password field yet
    return;
  }
  const KeyID id = m_unlockKeys[m_unlockKeyIndex];
  m_unlockKeys[m_unlockKeyIndex] = 0;
  ++m_unlockKeyIndex;
  // the key path logs key ids at debug levels: none of the password's
  const auto level = CLOG->getFilter();
  if (level > LogLevel::Level::Info) {
    CLOG->setFilter(LogLevel::Level::Info);
  }
  m_computer->keyDown(id, 0, kUnlockKeyButton, "");
  m_computer->keyUp(id, 0, kUnlockKeyButton);
  if (level > LogLevel::Level::Info) {
    CLOG->setFilter(level);
  }
}

void Client::stopUnlockTyping()
{
  if (m_unlockTypeTimer != nullptr) {
    m_events->removeHandler(EventTypes::Timer, m_unlockTypeTimer);
    m_events->deleteTimer(m_unlockTypeTimer);
    m_unlockTypeTimer = nullptr;
  }
  std::fill(m_unlockKeys.begin(), m_unlockKeys.end(), 0);
  m_unlockKeys.clear();
  m_unlockKeyIndex = 0;
  m_unlockClickAt = 0;
}

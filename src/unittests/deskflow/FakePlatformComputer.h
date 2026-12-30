/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "deskflow/IPlatformComputer.h"

#include <string>
#include <vector>

//! A computer of 1000x800 that records input instead of making it
class FakePlatformComputer : public IPlatformComputer
{
public:
  FakePlatformComputer(IEventQueue *events, bool isPrimary) : IPlatformComputer(events), m_isPrimary(isPrimary)
  {
  }

  bool m_locked = false;
  std::string m_unlockPassword;
  std::vector<KeyID> m_typedKeys;
  int m_clicks = 0;

  // IComputer overrides
  void *getEventTarget() const override
  {
    return const_cast<FakePlatformComputer *>(this);
  }
  bool getClipboard(ClipboardID, IClipboard *) const override
  {
    return false;
  }
  void getShape(int32_t &x, int32_t &y, int32_t &width, int32_t &height) const override
  {
    x = 0;
    y = 0;
    width = 1000;
    height = 800;
  }
  void getCursorPos(int32_t &x, int32_t &y) const override
  {
    getCursorCenter(x, y);
  }

  // IPrimaryComputer overrides
  void reconfigure(uint32_t) override
  {
  }
  uint32_t activeSides() override
  {
    return 0;
  }
  void warpCursor(int32_t, int32_t) override
  {
  }
  uint32_t registerHotKey(KeyID, KeyModifierMask) override
  {
    return 0;
  }
  void unregisterHotKey(uint32_t) override
  {
  }
  void fakeInputBegin() override
  {
  }
  void fakeInputEnd() override
  {
  }
  int32_t getJumpZoneSize() const override
  {
    return 1;
  }
  bool isAnyMouseButtonDown(uint32_t &) const override
  {
    return false;
  }
  void getCursorCenter(int32_t &x, int32_t &y) const override
  {
    x = 500;
    y = 400;
  }

  // ISecondaryComputer overrides
  void fakeMouseButton(ButtonID, bool press) override
  {
    if (press) {
      ++m_clicks;
    }
  }
  void fakeMouseMove(int32_t, int32_t) override
  {
  }
  void fakeMouseRelativeMove(int32_t, int32_t) const override
  {
  }
  void fakeMouseWheel(ScrollDelta) const override
  {
  }

  // IKeyState overrides
  void updateKeyMap() override
  {
  }
  void updateKeyState() override
  {
  }
  void setHalfDuplexMask(KeyModifierMask) override
  {
  }
  void fakeKeyDown(KeyID id, KeyModifierMask, KeyButton, const std::string &) override
  {
    m_typedKeys.push_back(id);
  }
  bool fakeKeyRepeat(KeyID, KeyModifierMask, int32_t, KeyButton, const std::string &) override
  {
    return true;
  }
  bool fakeKeyUp(KeyButton) override
  {
    return true;
  }
  void fakeAllKeysUp() override
  {
  }
  bool fakeCtrlAltDel() override
  {
    return false;
  }
  bool fakeMediaKey(KeyID) override
  {
    return false;
  }
  bool isKeyDown(KeyButton) const override
  {
    return false;
  }
  KeyModifierMask getActiveModifiers() const override
  {
    return 0;
  }
  KeyModifierMask pollActiveModifiers() const override
  {
    return 0;
  }
  int32_t pollActiveGroup() const override
  {
    return 0;
  }
  void pollPressedKeys(KeyButtonSet &) const override
  {
  }
  void clearStaleModifiers() override
  {
  }

  // IPlatformComputer overrides
  void enable() override
  {
  }
  void disable() override
  {
  }
  void enter() override
  {
  }
  bool canLeave() override
  {
    return true;
  }
  void leave() override
  {
  }
  bool setClipboard(ClipboardID, const IClipboard *) override
  {
    return true;
  }
  void checkClipboards() override
  {
  }
  void openScreensaver(bool) override
  {
  }
  void closeScreensaver() override
  {
  }
  void screensaver(bool) override
  {
  }
  void resetOptions() override
  {
  }
  void setOptions(const OptionsList &) override
  {
  }
  void setSequenceNumber(uint32_t) override
  {
  }
  std::string getSecureInputApp() const override
  {
    return {};
  }
  bool isPrimary() const override
  {
    return m_isPrimary;
  }
  bool isScreenLocked() const override
  {
    return m_locked;
  }
  bool hasScreenUnlockPassword() const override
  {
    return !m_unlockPassword.empty();
  }
  bool loadScreenUnlockPassword(std::string &password) const override
  {
    password = m_unlockPassword;
    return !m_unlockPassword.empty();
  }

private:
  void handleSystemEvent(const Event &) override
  {
  }

  bool m_isPrimary;
};

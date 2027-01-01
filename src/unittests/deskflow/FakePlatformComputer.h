/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "deskflow/IClipboard.h"
#include "deskflow/IPlatformComputer.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

//! A computer of 1000x800 that records input instead of making it
struct Display
{
  int x;
  int y;
  int width;
  int height;
};

class FakePlatformComputer : public IPlatformComputer
{
public:
  FakePlatformComputer(IEventQueue *events, bool isPrimary) : IPlatformComputer(events), m_isPrimary(isPrimary)
  {
  }

  std::vector<Display> m_displays = {{0, 0, 1000, 800}};
  bool m_locked = false;
  std::string m_unlockPassword;
  std::vector<KeyID> m_typedKeys;
  int m_clicks = 0;
  int m_timesKeysReleased = 0;
  int m_timesWoken = 0;
  bool m_buttonDown = false;
  uint32_t m_activeSides = 0;
  std::pair<int32_t, int32_t> m_cursor = {500, 400};

  //! what is on the clipboard here, and when it was put there
  std::string m_clipboardText;
  IClipboard::Time m_clipboardTime = 1;

  //! the number of Touch ID prompts so far, and if the last one still shows
  uint32_t m_touchIdPrompts = 0;
  bool m_touchIdShows = false;

  // IComputer overrides
  void *getEventTarget() const override
  {
    return const_cast<FakePlatformComputer *>(this);
  }
  bool getClipboard(ClipboardID id, IClipboard *clipboard) const override
  {
    if (id != kClipboardClipboard || !clipboard->open(m_clipboardTime)) {
      return false;
    }
    clipboard->empty();
    if (!m_clipboardText.empty()) {
      clipboard->add(IClipboard::Format::Text, m_clipboardText);
    }
    clipboard->close();
    return true;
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
  void reconfigure(uint32_t activeSides) override
  {
    m_activeSides = activeSides;
  }
  uint32_t activeSides() override
  {
    return 0;
  }
  void warpCursor(int32_t x, int32_t y) override
  {
    m_cursor = {x, y};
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
    return m_buttonDown;
  }
  void getCursorCenter(int32_t &x, int32_t &y) const override
  {
    x = 500;
    y = 400;
  }
  bool isOnDisplay(int32_t x, int32_t y) const override
  {
    return std::ranges::any_of(m_displays, [x, y](const Display &display) {
      return x >= display.x && x < display.x + display.width && y >= display.y && y < display.y + display.height;
    });
  }

  // ISecondaryComputer overrides
  void fakeMouseButton(ButtonID, bool press) override
  {
    if (press) {
      ++m_clicks;
    }
  }
  void fakeMouseMove(int32_t x, int32_t y) override
  {
    m_cursor = {x, y};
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
    ++m_timesKeysReleased;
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
  bool setClipboard(ClipboardID id, const IClipboard *clipboard) override
  {
    if (id == kClipboardClipboard) {
      // null: another computer has the clipboard now
      m_clipboardText.clear();
      if (clipboard != nullptr && clipboard->open(0)) {
        m_clipboardText = clipboard->get(IClipboard::Format::Text);
        clipboard->close();
      }
    }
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
  uint32_t requestUserAuthentication(const std::string &) override
  {
    m_touchIdShows = true;
    return ++m_touchIdPrompts;
  }
  void cancelUserAuthentication() override
  {
    m_touchIdShows = false;
  }
  void wakeDisplay() override
  {
    ++m_timesWoken;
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

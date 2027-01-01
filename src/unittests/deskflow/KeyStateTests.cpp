/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2011 Nick Bolton
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "arch/Arch.h"
#include "base/EventQueue.h"
#include "base/Log.h"
#include "deskflow/keyboard/KeyMap.h"

#include "MockEventQueue.h"
#include "MockKeyMap.h"
#include "MockKeyState.h"

#include <algorithm>
#include <atomic>
#include <thread>

#include "arch/Arch.h"
#include "base/Log.h"
#include "deskflow/keyboard/KeyMap.h"

namespace {

Arch s_arch;
Log s_log;
deskflow::KeyMap s_keymap;

} // namespace

namespace {

//! KeyState that records the keystrokes it is asked to synthesize.
class RecordingKeyState : public KeyState
{
public:
  RecordingKeyState(IEventQueue *events, deskflow::KeyMap &keyMap, std::vector<std::string> layouts, bool langSync)
      : KeyState(events, keyMap, std::move(layouts), langSync)
  {
  }

  int32_t pollActiveGroup() const override
  {
    return m_activeGroup;
  }
  KeyModifierMask pollActiveModifiers() const override
  {
    return 0;
  }
  bool fakeCtrlAltDel() override
  {
    return false;
  }
  void getKeyMap(deskflow::KeyMap &) override
  {
  }
  bool fakeMediaKey(KeyID) override
  {
    return false;
  }
  void pollPressedKeys(KeyButtonSet &) const override
  {
  }
  void fakeKey(const Keystroke &keystroke) override
  {
    m_faked.push_back(keystroke);
  }

  int countStrokes(Keystroke::KeyType type) const
  {
    return static_cast<int>(std::count_if(m_faked.begin(), m_faked.end(), [type](const Keystroke &k) {
      return k.m_type == type;
    }));
  }

  int32_t m_activeGroup = 0;
  std::vector<Keystroke> m_faked;
};

//! Two groups on one button: a latin key in group 0 ("en"), a thai key in group 1 ("th").
void buildTwoGroupKeyMap(deskflow::KeyMap &keyMap, KeyID enKey, KeyID thKey, KeyButton button)
{
  deskflow::KeyMap::KeyItem item;
  item.m_button = button;

  item.m_id = enKey;
  item.m_group = 0;
  keyMap.addKeyEntry(item);

  item.m_id = thKey;
  item.m_group = 1;
  keyMap.addKeyEntry(item);

  keyMap.finish();
}

constexpr KeyID kLatinA = 'a';
constexpr KeyID kThaiFoFan = 0x0e1f; // ฟ, the same physical key as 'a' on a thai layout
constexpr KeyButton kSharedButton = 1;

} // namespace

SETUP()
{
  s_arch.init();
}

TEST(keyDown)
{
  deskflow::KeyMap keyMap;
  EventQueue eventQueue;
  MockKeyState keyState(eventQueue, keyMap);

  keyState.onKey(1, true, KeyModifierAlt);

  CHECK(keyState.getKeyState(1));
}

TEST(keyUp)
{
  MockEventQueue eventQueue;
  MockKeyState keyState(eventQueue, s_keymap);
  CHECK(!keyState.getKeyState(1));
}

TEST(invalidKey)
{
  MockEventQueue eventQueue;
  MockKeyState keyState(eventQueue, s_keymap);

  keyState.onKey(0, true, KeyModifierAlt);

  CHECK(!keyState.getKeyState(0));
}

TEST(onKey_aKeyDown_keyStateOne)
{
  MockEventQueue eventQueue;
  MockKeyState keyState(eventQueue, s_keymap);

  keyState.onKey(1, true, KeyModifierAlt);

  CHECK(keyState.getKeyState(1));
}

TEST(onKey_aKeyUp_keyStateZero)
{
  MockEventQueue eventQueue;
  MockKeyState keyState(eventQueue, s_keymap);

  keyState.onKey(1, false, KeyModifierAlt);

  CHECK(!keyState.getKeyState(1));
}

TEST(onKey_invalidKey_keyStateZero)
{
  MockEventQueue eventQueue;
  MockKeyState keyState(eventQueue, s_keymap);

  keyState.onKey(0, true, KeyModifierAlt);

  CHECK(!keyState.getKeyState(0));
}

TEST(updateKeyState_pollDoesNothing_keyNotSet)
{
  MockEventQueue eventQueue;
  MockKeyState keyState(eventQueue, s_keymap);

  keyState.updateKeyState();

  CHECK(!keyState.isKeyDown(1));
}

TEST(updateKeyState_activeModifiers_maskNotSet)
{
  MockEventQueue eventQueue;
  MockKeyState keyState(eventQueue, s_keymap);

  keyState.updateKeyState();

  CHECK_EQUAL(0, keyState.getActiveModifiers());
}

TEST(fakeKeyRepeat_invalidKey_returnsFalse)
{
  MockEventQueue eventQueue;
  MockKeyState keyState(eventQueue, s_keymap);

  CHECK(!keyState.fakeKeyRepeat(0, 0, 0, 0, "en"));
}

TEST(fakeKeyUp_buttonNotDown_returnsFalse)
{
  MockEventQueue eventQueue;
  MockKeyState keyState(eventQueue, s_keymap);

  CHECK(!keyState.fakeKeyUp(0));
}

TEST(isKeyDown_noKeysDown_returnsFalse)
{
  MockEventQueue eventQueue;
  MockKeyState keyState(eventQueue, s_keymap);

  CHECK(!keyState.isKeyDown(1));
}

TEST(isKeyDown_keyDown_retrunsTrue)
{
  MockKeyMap keyMap;
  MockEventQueue eventQueue;
  MockKeyState keyState(eventQueue, keyMap);

  deskflow::KeyMap::KeyItem key;
  key.m_button = 1;
  keyState.fakeKeyDown(1, 0, 1, "en");

  CHECK(keyState.isKeyDown(1));
}

TEST(updateKeyState_pollInsertsSingleKey_keyIsDown)
{
  MockKeyMap keyMap;
  MockEventQueue eventQueue;
  MockKeyState keyState(eventQueue, keyMap);

  deskflow::KeyMap::KeyItem key;
  key.m_button = 1;
  keyState.fakeKeyDown(1, 0, 1, "en");

  keyState.updateKeyState();
  CHECK(keyState.isKeyDown(1));
}

TEST(fakeKeyDown_langSyncEnabled_switchesToServerGroup)
{
  MockEventQueue eventQueue;
  deskflow::KeyMap keyMap;
  buildTwoGroupKeyMap(keyMap, kLatinA, kThaiFoFan, kSharedButton);

  RecordingKeyState keyState(&eventQueue, keyMap, {"en", "th"}, true);
  keyState.fakeKeyDown(kThaiFoFan, 0, kSharedButton, "th");

  CHECK_EQUAL(keyState.countStrokes(deskflow::KeyMap::Keystroke::KeyType::Group), 1);
  const auto group = std::find_if(keyState.m_faked.begin(), keyState.m_faked.end(), [](const auto &k) {
    return k.m_type == deskflow::KeyMap::Keystroke::KeyType::Group;
  });
  CHECK_EQUAL(group->m_data.m_group.m_group, 1);
}

TEST(fakeKeyDown_langSyncDisabled_keepsLocalGroup)
{
  MockEventQueue eventQueue;
  deskflow::KeyMap keyMap;
  buildTwoGroupKeyMap(keyMap, kLatinA, kThaiFoFan, kSharedButton);

  RecordingKeyState keyState(&eventQueue, keyMap, {"en", "th"}, false);
  keyState.fakeKeyDown(kThaiFoFan, 0, kSharedButton, "th");

  // the local layout must be left alone, but the key itself is still pressed by position
  CHECK_EQUAL(keyState.countStrokes(deskflow::KeyMap::Keystroke::KeyType::Group), 0);
  CHECK(keyState.countStrokes(deskflow::KeyMap::Keystroke::KeyType::Button) > 0);
  CHECK_EQUAL(keyState.m_faked.front().m_data.m_button.m_button, kSharedButton);
}

// On the server the keys come in on a thread of their own, while the event thread
// takes the state anew each time the cursor leaves, and with each change of the
// settings.
TEST(keys_whileOtherThreadUpdatesState_stayIntact)
{
  MockEventQueue eventQueue;
  deskflow::KeyMap keyMap;
  buildTwoGroupKeyMap(keyMap, kLatinA, kThaiFoFan, kSharedButton);
  RecordingKeyState keyState(&eventQueue, keyMap, {"en", "th"}, true);

  std::atomic<bool> typing = true;
  std::thread keys([&] {
    for (int i = 0; i < 20'000; ++i) {
      const bool down = i % 2 == 0;
      keyState.onKey(kSharedButton, down, down ? KeyModifierShift : 0);
      keyState.sendKeyEvent(&eventQueue, down, false, kLatinA, keyState.getActiveModifiers(), 1, kSharedButton);
    }
    typing = false;
  });
  while (typing) {
    keyState.setHalfDuplexMask(KeyModifierCapsLock | KeyModifierNumLock | KeyModifierScrollLock);
    keyState.updateKeyState();
  }
  keys.join();

  // the last key went up
  CHECK(!keyState.isKeyDown(kSharedButton));
  CHECK_EQUAL(keyState.getActiveModifiers(), KeyModifierMask(0));
}

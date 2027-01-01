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
#include "base/Log.h"
#include "platform/keyboard/OSXKeyState.h"

#include "base/EventQueue.h"

namespace {

Arch s_arch;
Log s_log;

} // namespace

namespace {

//! Records the keys it would press, instead of pressing them on this Mac
class RecordingKeyState : public OSXKeyState
{
public:
  using OSXKeyState::OSXKeyState;

  //! The presses (+) and releases (-) since the last call, as "+57 +1"
  std::string takeKeys()
  {
    return std::exchange(m_keys, {});
  }

protected:
  void fakeKey(const Keystroke &keystroke) override
  {
    if (keystroke.m_type == Keystroke::KeyType::Button) {
      const auto &button = keystroke.m_data.m_button;
      m_keys += (m_keys.empty() ? "" : " ") + std::string(button.m_press ? "+" : "-") + std::to_string(button.m_button);
    }
  }

private:
  std::string m_keys;
};

} // namespace

SETUP()
{
  s_arch.init();
  s_log.setFilter(LogLevel::Level::Verbose);
}

TEST(mapModifiersFromOSX_OSXMask)
{
  deskflow::KeyMap keyMap;
  EventQueue eventQueue;
  OSXKeyState keyState(&eventQueue, keyMap, {"en"}, true);

  KeyModifierMask outMask = 0;

  uint32_t shiftMask = 0 | kCGEventFlagMaskShift;
  outMask = keyState.mapModifiersFromOSX(shiftMask);
  CHECK_EQUAL(outMask, KeyModifierShift);

  uint32_t ctrlMask = 0 | kCGEventFlagMaskControl;
  outMask = keyState.mapModifiersFromOSX(ctrlMask);
  CHECK_EQUAL(outMask, KeyModifierControl);

  uint32_t altMask = 0 | kCGEventFlagMaskAlternate;
  outMask = keyState.mapModifiersFromOSX(altMask);
  CHECK_EQUAL(outMask, KeyModifierAlt);

  uint32_t cmdMask = 0 | kCGEventFlagMaskCommand;
  outMask = keyState.mapModifiersFromOSX(cmdMask);
  CHECK_EQUAL(outMask, KeyModifierSuper);

  uint32_t capsMask = 0 | kCGEventFlagMaskAlphaShift;
  outMask = keyState.mapModifiersFromOSX(capsMask);
  CHECK_EQUAL(outMask, KeyModifierCapsLock);

  uint32_t numMask = 0 | kCGEventFlagMaskNumericPad;
  outMask = keyState.mapModifiersFromOSX(numMask);
  CHECK_EQUAL(outMask, KeyModifierNumLock);
}

TEST(fakeKey_pressesAndReleasesButtons)
{
  // no shift is down here: it is pressed for this key only
  struct Case
  {
    const char *name;
    int key;
    int modifiers;
    const char *down;
    const char *up;
  };
  const Case cases[] = {
      {"left shift", int(kKeyShift_L), 0, "+57", "-57"},
      {"right shift", int(kKeyShift_R), 0, "+61", "-61"},
      {"a", int('a'), 0, "+1", "-1"},
      {"A", int('A'), int(KeyModifierShift), "+57 +1 -57", "-1"},
  };
  for (const auto &[caseName, key, modifiers, down, up] : cases) {
    const test::Case named(caseName);
    deskflow::KeyMap keyMap;
    EventQueue eventQueue;
    RecordingKeyState keyState(&eventQueue, keyMap, {"en"}, true);
    keyState.updateKeyMap();

    keyState.fakeKeyDown(key, modifiers, 1, "en");
    CHECK_EQUAL(keyState.takeKeys(), down);

    keyState.fakeKeyUp(1);
    CHECK_EQUAL(keyState.takeKeys(), up);
  }
}

TEST(fakeKey_shiftHeld_isNotPressedAgain)
{
  deskflow::KeyMap keyMap;
  EventQueue eventQueue;
  RecordingKeyState keyState(&eventQueue, keyMap, {"en"}, true);
  keyState.updateKeyMap();

  keyState.fakeKeyDown(kKeyShift_L, 0, 1, "en");
  keyState.fakeKeyDown('A', KeyModifierShift, 2, "en");
  keyState.fakeKeyUp(2);
  keyState.fakeKeyUp(1);

  CHECK_EQUAL(keyState.takeKeys(), "+57 +1 -1 -57");
}

/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2011 Nick Bolton
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "OSXKeyStateTests.h"

#include "base/EventQueue.h"

#include <QStringList>

namespace {

//! Records the keys it would press, instead of pressing them on this Mac
class RecordingKeyState : public OSXKeyState
{
public:
  using OSXKeyState::OSXKeyState;

  //! The presses (+) and releases (-) since the last call, as "+57 +1"
  QString takeKeys()
  {
    QStringList keys;
    keys.swap(m_keys);
    return keys.join(' ');
  }

protected:
  void fakeKey(const Keystroke &keystroke) override
  {
    if (keystroke.m_type == Keystroke::KeyType::Button) {
      const auto &button = keystroke.m_data.m_button;
      m_keys.append((button.m_press ? "+" : "-") + QString::number(button.m_button));
    }
  }

private:
  QStringList m_keys;
};

} // namespace

void OSXKeyStateTests::initTestCase()
{
  m_arch.init();
  m_log.setFilter(LogLevel::Level::Verbose);
}

void OSXKeyStateTests::mapModifiersFromOSX_OSXMask()
{
  deskflow::KeyMap keyMap;
  EventQueue eventQueue;
  OSXKeyState keyState(&eventQueue, keyMap, {"en"}, true);

  KeyModifierMask outMask = 0;

  uint32_t shiftMask = 0 | kCGEventFlagMaskShift;
  outMask = keyState.mapModifiersFromOSX(shiftMask);
  QCOMPARE(outMask, KeyModifierShift);

  uint32_t ctrlMask = 0 | kCGEventFlagMaskControl;
  outMask = keyState.mapModifiersFromOSX(ctrlMask);
  QCOMPARE(outMask, KeyModifierControl);

  uint32_t altMask = 0 | kCGEventFlagMaskAlternate;
  outMask = keyState.mapModifiersFromOSX(altMask);
  QCOMPARE(outMask, KeyModifierAlt);

  uint32_t cmdMask = 0 | kCGEventFlagMaskCommand;
  outMask = keyState.mapModifiersFromOSX(cmdMask);
  QCOMPARE(outMask, KeyModifierSuper);

  uint32_t capsMask = 0 | kCGEventFlagMaskAlphaShift;
  outMask = keyState.mapModifiersFromOSX(capsMask);
  QCOMPARE(outMask, KeyModifierCapsLock);

  uint32_t numMask = 0 | kCGEventFlagMaskNumericPad;
  outMask = keyState.mapModifiersFromOSX(numMask);
  QCOMPARE(outMask, KeyModifierNumLock);
}

void OSXKeyStateTests::fakeKey_pressesAndReleasesButtons_data()
{
  QTest::addColumn<int>("key");
  QTest::addColumn<int>("modifiers");
  QTest::addColumn<QString>("down");
  QTest::addColumn<QString>("up");

  QTest::newRow("left shift") << int(kKeyShift_L) << 0 << "+57" << "-57";
  QTest::newRow("right shift") << int(kKeyShift_R) << 0 << "+61" << "-61";
  QTest::newRow("a") << int('a') << 0 << "+1" << "-1";
  // no shift is down here: it is pressed for this key only
  QTest::newRow("A") << int('A') << int(KeyModifierShift) << "+57 +1 -57" << "-1";
}

void OSXKeyStateTests::fakeKey_pressesAndReleasesButtons()
{
  QFETCH(int, key);
  QFETCH(int, modifiers);
  QFETCH(QString, down);
  QFETCH(QString, up);

  deskflow::KeyMap keyMap;
  EventQueue eventQueue;
  RecordingKeyState keyState(&eventQueue, keyMap, {"en"}, true);
  keyState.updateKeyMap();

  keyState.fakeKeyDown(key, modifiers, 1, "en");
  QCOMPARE(keyState.takeKeys(), down);

  keyState.fakeKeyUp(1);
  QCOMPARE(keyState.takeKeys(), up);
}

void OSXKeyStateTests::fakeKey_shiftHeld_isNotPressedAgain()
{
  deskflow::KeyMap keyMap;
  EventQueue eventQueue;
  RecordingKeyState keyState(&eventQueue, keyMap, {"en"}, true);
  keyState.updateKeyMap();

  keyState.fakeKeyDown(kKeyShift_L, 0, 1, "en");
  keyState.fakeKeyDown('A', KeyModifierShift, 2, "en");
  keyState.fakeKeyUp(2);
  keyState.fakeKeyUp(1);

  QCOMPARE(keyState.takeKeys(), "+57 +1 -1 -57");
}

QTEST_MAIN(OSXKeyStateTests)

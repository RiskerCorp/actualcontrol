/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */
#include "base/Log.h"

#include "arch/Arch.h"
#include "platform/keyboard/OSXKeyState.h"

#include <QTest>

class OSXKeyStateTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void mapModifiersFromOSX_OSXMask();
  void fakeKey_pressesAndReleasesButtons();
  void fakeKey_pressesAndReleasesButtons_data();
  void fakeKey_shiftHeld_isNotPressedAgain();

private:
  Arch m_arch;
  Log m_log;
};

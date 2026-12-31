/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "arch/Arch.h"
#include "base/Log.h"

#include <QTest>

//! When the cursor goes to another computer, and where it arrives
class ServerSwitchingTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void cursor_crossesEdge_arrivesOpposite_data();
  void cursor_crossesEdge_arrivesOpposite();
  void cursor_sharedEdge_entersClientAtThatHeight();
  void cursor_clientInBetweenIsOff_skipsIt();
  void cursor_onClient_stopsAtOuterEdges();
  void cursor_lockedToServer_staysUntilUnlocked();
  void cursor_mouseButtonHeld_staysOnServer();
  void cursor_inDeadCorner_staysOnServer();
  void cursor_inDeadCornerOfOneDisplay_staysOnServer();
  void cursor_lockedOnClientWithRelativeMoves_sendsRawMotion();
  void doubleTap_secondTapInTime_entersClient();
  void doubleTap_secondTapTooLate_staysOnServer();
  void switchDelay_clientStays_entersClient();
  void switchDelay_clientDisconnects_staysOnServer();
  void switchDelay_cursorLeavesServerEdge_staysOnServer();
  void switchDelay_onClient_waitsWhileAtEdge_data();
  void switchDelay_onClient_waitsWhileAtEdge();
  void switchDelay_cursorLockedMeanwhile_staysOnServer();
  void hotkey_switchesBack_toLastPosition();

private:
  Arch m_arch;
  Log m_log;
};

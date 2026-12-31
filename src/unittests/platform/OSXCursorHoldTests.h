/*
 * Actual Control -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include <QTest>

class OSXCursorHoldTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void ownJumpIsNoMotion();
  void moveBeforeTheMarker();
  void slowMotionAddsUp();
  void neverTheSamePlaceTwice();
};

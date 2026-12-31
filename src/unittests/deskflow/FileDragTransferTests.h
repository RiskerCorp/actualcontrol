/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#include "base/Log.h"

#include <QTemporaryDir>
#include <QTest>

//! Reading files, writing them, and how much is on its way
class FileDragTransferTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void readerToWriterRoundTripWithFolders();
  void readerToWriterRoundTripKeepsAppBundle();
  void writerRejectsTooMuchData();
  void writerRejectsShortFile();
  void writerDiscardRemovesStaging();
  void senderGoneDuringScan_isLeftAlone();
  void windowGrowsWhileDelayStaysLow();
  void windowHoldsWhenNotLimited();
  void windowShrinksWhenDelayRises();
  void windowStaysWithinBounds();

private:
  Log m_log;
  QTemporaryDir m_tmp;
};

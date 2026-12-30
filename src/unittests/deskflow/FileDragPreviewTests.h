/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#include "base/Log.h"

#include <QTemporaryDir>
#include <QTest>

//! Drags between computers, before and while the files arrive
class FileDragPreviewTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void previewCanBeDroppedBeforeManifest();
  void cancelledPreviewStaysCancelled();
  void previewRejectsChangedItems();
  void previewCompletesEmptyFolder();
  void clientDragReturnsAcrossEdge_data();
  void clientDragReturnsAcrossEdge();

private:
  Log m_log;
  QTemporaryDir m_tmp;
};

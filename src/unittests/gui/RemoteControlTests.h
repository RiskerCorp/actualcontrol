/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include <QTemporaryDir>
#include <QTest>

class RemoteControlTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void whatToAsk_data();
  void whatToAsk();
  void rightCode();
  void codeAfterAWrongOne();
  void wrongCodes();
  void wrongCodesOverSeveralRequests();
  void codePassedOnByAnotherComputer();
  void okWithoutTheCode();
  void confirmingIsNotACode();
  void confirming();
  void cancelling();
  void oneAtATime();

private:
  QTemporaryDir m_folder;
  QString m_here;
  QString m_there;
};

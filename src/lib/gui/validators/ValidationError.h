/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2024 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <QObject>
#include <QString>

class QLabel;

namespace validators {

class ValidationError : public QObject
{
public:
  explicit ValidationError(QObject *parent, QLabel *label = nullptr);
  void setMessage(const QString &message);

private:
  void clear();
  QString m_message;
  QLabel *m_label = nullptr;
};

} // namespace validators

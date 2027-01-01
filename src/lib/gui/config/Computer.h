/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "ComputerConfig.h"

#include "common/KeyboardModifier.h"
#include "common/QSettingsProxy.h"

#include <QList>
#include <QString>
#include <QStringList>

class Computer : public ComputerConfig
{
public:
  explicit Computer(const QString &name = QString());

  [[nodiscard]] const QString &name() const
  {
    return m_Name;
  }
  [[nodiscard]] const QStringList &aliases() const
  {
    return m_Aliases;
  }

  [[nodiscard]] bool isNull() const
  {
    return m_Name.isEmpty();
  }
  //! The cursor does not cross to another computer there
  [[nodiscard]] bool isDeadCorner(SwitchCorner corner) const
  {
    return m_SwitchCornerSize > 0 && m_SwitchCorners[static_cast<int>(corner)];
  }
  void setDeadCorner(SwitchCorner corner, bool dead);

  void loadSettings(QSettingsProxy &settings);
  void saveSettings(QSettingsProxy &settings) const;

  void setName(const QString &name)
  {
    m_Name = name;
  }
  [[nodiscard]] bool isServer() const
  {
    return m_isServer;
  }
  void markAsServer()
  {
    m_isServer = true;
  }

  bool operator==(const Computer &computer) const;

private:
  //! Corners get this size when the settings give none
  static constexpr int kDeadCornerSize = 50;

  void setModifier(const KeyboardModifier m, const int n)
  {
    m_Modifiers[static_cast<int8_t>(m)] = n;
  }

  QString m_Name = {};
  QStringList m_Aliases = {};
  QList<int> m_Modifiers = {0, 1, 2, 3, 4, 5, 6};
  QList<bool> m_SwitchCorners = {false, false, false, false};
  int m_SwitchCornerSize = 0;
  QList<bool> m_Fixes{false, false, false};
  bool m_isServer = false;
};

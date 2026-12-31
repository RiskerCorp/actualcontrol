/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <QJsonObject>
#include <QObject>

#include <memory>

//! The menu bar panel (SwiftUI, see gui/panel)
/*!
Actual Control is a menu bar app: clicking its menu bar icon shows this panel, which
holds the whole interface. Actual Control sends it the state to show with setState();
the panel asks for changes with actionRequested().
*/
class ActualControlPanel : public QObject
{
  Q_OBJECT

public:
  explicit ActualControlPanel(QObject *parent = nullptr);
  ~ActualControlPanel() override;

  //! Put Actual Control's icon in the menu bar (macOS); clicking it opens the panel
  void installStatusItem();
  void setState(const QJsonObject &state);
  void toggle();
  void show();
  void hide();

  //! Show Touch ID in the menu bar icon to unlock a client; answered with
  //! touchIdFinished(), or touchIdNotShown() if the icon is not in sight
  void beginTouchId(const QString &nonce, const QString &reason);
  void cancelTouchId(const QString &nonce);

  //! Show @p code large on this computer's screen, to type on @p computer.
  //! It stays until hideCode()
  void showCode(const QString &code, const QString &computer);
  void hideCode();

Q_SIGNALS:
  //! @p name: see PanelAction.swift
  void actionRequested(const QString &name, const QJsonObject &arguments);
  void touchIdFinished(const QString &nonce, bool success);
  void touchIdNotShown(const QString &nonce);
  //! The user closed the code of showCode()
  void codeCancelled();

private:
  struct Impl;
  std::unique_ptr<Impl> m_impl;
};

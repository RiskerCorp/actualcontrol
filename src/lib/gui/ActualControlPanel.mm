/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "ActualControlPanel.h"

#import "ActualControlPanel-Swift.h"
#import <AppKit/AppKit.h>

#include <QJsonDocument>
#include <QPointer>

struct ActualControlPanel::Impl
{
  ActualControlPanelController *controller = nil; // ARC keeps it alive
};

ActualControlPanel::ActualControlPanel(QObject *parent) : QObject(parent), m_impl(std::make_unique<Impl>())
{
  m_impl->controller = [[ActualControlPanelController alloc] init];
  QPointer<ActualControlPanel> self = this;
  m_impl->controller.onAction = ^(NSString *name, NSString *arguments) {
    if (!self)
      return;
    const auto json = QJsonDocument::fromJson(QByteArray::fromNSData([arguments dataUsingEncoding:NSUTF8StringEncoding]));
    Q_EMIT self->actionRequested(QString::fromNSString(name), json.object());
  };
  m_impl->controller.onTouchIdResult = ^(NSString *nonce, BOOL success) {
    if (self)
      Q_EMIT self->touchIdFinished(QString::fromNSString(nonce), success);
  };
  m_impl->controller.onTouchIdNotShown = ^(NSString *nonce) {
    if (self)
      Q_EMIT self->touchIdNotShown(QString::fromNSString(nonce));
  };
  m_impl->controller.onCodeCancelled = ^{
    if (self)
      Q_EMIT self->codeCancelled();
  };
}

ActualControlPanel::~ActualControlPanel()
{
  m_impl->controller.onAction = nil;
  m_impl->controller.onTouchIdResult = nil;
  m_impl->controller.onTouchIdNotShown = nil;
  m_impl->controller.onCodeCancelled = nil;
  [m_impl->controller hideCode];
  [m_impl->controller hide];
}

void ActualControlPanel::setState(const QJsonObject &state)
{
  const auto json = QJsonDocument(state).toJson(QJsonDocument::Compact);
  [m_impl->controller update:json.toNSData() ? [[NSString alloc] initWithData:json.toNSData() encoding:NSUTF8StringEncoding] : @"{}"];
}

void ActualControlPanel::installStatusItem()
{
  [m_impl->controller installStatusItem];
}

void ActualControlPanel::toggle()
{
  [m_impl->controller toggle];
}

void ActualControlPanel::show()
{
  [m_impl->controller show];
}

void ActualControlPanel::hide()
{
  [m_impl->controller hide];
}

void ActualControlPanel::beginTouchId(const QString &nonce, const QString &reason)
{
  [m_impl->controller beginTouchId:nonce.toNSString() reason:reason.toNSString()];
}

void ActualControlPanel::cancelTouchId(const QString &nonce)
{
  [m_impl->controller cancelTouchId:nonce.toNSString()];
}

void ActualControlPanel::showCode(const QString &code, const QString &computer)
{
  [m_impl->controller showCode:code.toNSString() computer:computer.toNSString()];
}

void ActualControlPanel::hideCode()
{
  [m_impl->controller hideCode];
}

/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "ActualControlStatusIcon.h"

#include "ActualControlLogo.h"

#include <QPainter>
#include <QTimer>

#include <cmath>
#include <numbers>

namespace {

constexpr int kLeftPadding = 8;
constexpr int kRightPadding = 4;
constexpr int kFrameInterval = 33; // ms, about 30 frames per second
constexpr qreal kSecondsPerMove = 2.4;
constexpr qreal kMoveRoom = 2; // for the pointer, right of and under the logo

} // namespace

ActualControlStatusIcon::ActualControlStatusIcon(QWidget *parent) : QWidget(parent), m_timer(new QTimer(this))
{
  setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  m_timer->setInterval(kFrameInterval);
  connect(m_timer, &QTimer::timeout, this, [this] {
    // out and back, slowing down at both ends
    const qreal turns = m_clock.elapsed() / 1000.0 / kSecondsPerMove;
    m_reach = (1 - std::cos(2 * std::numbers::pi * turns)) / 2;
    update();
  });
}

void ActualControlStatusIcon::setState(State state)
{
  if (m_state == state)
    return;
  m_state = state;

  const bool moving = state == State::Connecting || state == State::Connected;
  if (moving && !m_timer->isActive()) {
    m_clock.restart();
    m_timer->start();
  } else if (!moving) {
    m_timer->stop();
    m_reach = 0;
  }
  update();
  Q_EMIT stateChanged(state);
}

int ActualControlStatusIcon::iconSide() const
{
  return fontMetrics().height() + 4;
}

QSize ActualControlStatusIcon::sizeHint() const
{
  return {kLeftPadding + iconSide() + kRightPadding, iconSide()};
}

QSize ActualControlStatusIcon::minimumSizeHint() const
{
  return sizeHint();
}

void ActualControlStatusIcon::paintEvent(QPaintEvent *)
{
  QPainter painter(this);
  const int side = iconSide();
  const QRectF area(kLeftPadding, (height() - side) / 2.0, side - kMoveRoom, side - kMoveRoom);

  const bool green = m_state == State::Waiting || m_state == State::Connected;
  const QColor color = green ? actualcontrol::logo::green(palette()) : palette().color(QPalette::WindowText);
  actualcontrol::logo::paint(painter, area, {color, color}, m_reach);
}

/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "ActualControlLogo.h"

#include <QPainter>
#include <QPainterPath>

namespace actualcontrol::logo {

namespace {

// The mark spans 2..18 on both axes. The shapes are the Nucleo icon
// "square-pointer", Copyright (c) Nucleo, https://nucleoapp.com/license
constexpr double kOrigin = 2;
constexpr double kSize = 16;
constexpr double kTravel = 1.5;

QPainterPath screenPath()
{
  QPainterPath path;
  path.moveTo(7.656, 10.957);
  path.cubicTo(7.311, 10.001, 7.54, 8.966, 8.256, 8.252);
  path.cubicTo(8.745, 7.766, 9.388, 7.5, 10.069, 7.5);
  path.cubicTo(10.368, 7.5, 10.664, 7.552, 10.948, 7.654);
  path.lineTo(16, 9.499);
  path.lineTo(16, 4.75);
  path.cubicTo(16, 3.233, 14.767, 2, 13.25, 2);
  path.lineTo(4.75, 2);
  path.cubicTo(3.234, 2, 2, 3.233, 2, 4.75);
  path.lineTo(2, 13.25);
  path.cubicTo(2, 14.767, 3.234, 16, 4.75, 16);
  path.lineTo(9.5, 16);
  path.lineTo(7.656, 10.957);
  path.closeSubpath();
  return path;
}

QPainterPath pointerPath()
{
  QPainterPath path;
  path.moveTo(17.296, 11.569);
  path.lineTo(10.441, 9.065);
  path.cubicTo(10.043, 8.922, 9.614, 9.017, 9.316, 9.313);
  path.cubicTo(9.017, 9.612, 8.921, 10.043, 9.066, 10.441);
  path.lineTo(11.57, 17.295);
  path.cubicTo(11.725, 17.719, 12.128, 18, 12.577, 18);
  path.cubicTo(12.585, 18, 12.592, 18, 12.599, 18);
  path.cubicTo(13.058, 17.991, 13.459, 17.691, 13.599, 17.254);
  path.lineTo(14.485, 14.486);
  path.lineTo(17.256, 13.598);
  path.cubicTo(17.691, 13.459, 17.99, 13.057, 18, 12.599);
  path.cubicTo(18.01, 12.141, 17.727, 11.728, 17.296, 11.569);
  path.closeSubpath();
  return path;
}

} // namespace

void paint(QPainter &painter, const QRectF &area, const Colors &colors, qreal reach)
{
  painter.save();
  painter.setRenderHint(QPainter::Antialiasing);
  painter.translate(area.topLeft());
  painter.scale(area.width() / kSize, area.height() / kSize);
  painter.translate(-kOrigin, -kOrigin);

  painter.fillPath(screenPath(), colors.screen);
  painter.translate(reach * kTravel, reach * kTravel);
  painter.fillPath(pointerPath(), colors.pointer);

  painter.restore();
}

QColor green(const QPalette &palette)
{
  const bool dark = palette.color(QPalette::Window).lightness() < 128;
  return dark ? QColor(0x30, 0xd1, 0x58) : QColor(0x28, 0xa7, 0x45);
}

} // namespace actualcontrol::logo

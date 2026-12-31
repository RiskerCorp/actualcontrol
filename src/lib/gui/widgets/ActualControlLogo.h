/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <QColor>
#include <QPalette>
#include <QRectF>

class QPainter;

//! Drawing the Actual Control logo: a mouse pointer that leaves a screen
namespace actualcontrol::logo {

struct Colors
{
  QColor pointer; //!< the mouse pointer (the server)
  QColor screen;  //!< the screen it leaves (the client)
};

//! Paint the logo, filling the square @p area. @p reach moves the pointer out
//! of the screen: 0 at rest, 1 at its furthest, a tenth of the area outside it.
void paint(QPainter &painter, const QRectF &area, const Colors &colors, qreal reach = 0);

//! The macOS system green, for light or dark backgrounds
QColor green(const QPalette &palette);

} // namespace actualcontrol::logo

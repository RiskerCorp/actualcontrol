/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2024 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "Diagnostic.h"

#include "common/Settings.h"

#include <QDir>

namespace deskflow::gui::diagnostic {

void clearSettings()
{
  qDebug("clearing settings");
  Settings::proxy().clear();

  // save but do not emit saving signal which will prevent the current state of
  // the app config and server configs from being applied.
  Settings::save(false);

  auto profileDir = QDir(Settings::settingsPath());
  qDebug("removing profile dir: %s", qPrintable(profileDir.absolutePath()));
  profileDir.removeRecursively();
  // an empty folder: without one the next start takes over Orbit's settings again
  profileDir.mkpath(".");
}

} // namespace deskflow::gui::diagnostic

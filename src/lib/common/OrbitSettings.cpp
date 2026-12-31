/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "OrbitSettings.h"

#include "common/Constants.h"

#include <QFileInfo>
#include <QMap>
#include <QSettings>

#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

bool importOrbitSettings(const QString &orbitDir, const QString &newDir)
{
  if (QFileInfo::exists(newDir) || !QFileInfo::exists(QStringLiteral("%1/Orbit.conf").arg(orbitDir)))
    return false;

  const auto settingsName = QStringLiteral("%1.conf").arg(kAppName);
  const QMap<QString, QString> newNames = {
      {QStringLiteral("Orbit.conf"), settingsName},
      {QStringLiteral("orbit-server.conf"), QStringLiteral("%1-server.conf").arg(kAppId)},
      {QStringLiteral("tls/orbit.pem"), QStringLiteral("tls/%1.pem").arg(kAppId)}
  };

  // Work in a folder next to it: newDir appears complete or not at all
  const auto workDir = QStringLiteral("%1.import").arg(newDir);
  const fs::path work = workDir.toStdString();
  std::error_code error;
  fs::remove_all(work, error);
  fs::copy(orbitDir.toStdString(), work, fs::copy_options::recursive, error);
  for (const auto [oldName, newName] : newNames.asKeyValueRange()) {
    if (!error && fs::exists(work / oldName.toStdString()))
      fs::rename(work / oldName.toStdString(), work / newName.toStdString(), error);
  }

  if (!error) {
    // settings that point to a file in the old folder
    QSettings settings(QStringLiteral("%1/%2").arg(workDir, settingsName), QSettings::IniFormat);
    const auto oldPrefix = QStringLiteral("%1/").arg(orbitDir);
    const auto keys = settings.allKeys();
    for (const auto &key : keys) {
      const auto value = settings.value(key).toString();
      if (!value.startsWith(oldPrefix))
        continue;
      const auto file = value.mid(oldPrefix.size());
      settings.setValue(key, QStringLiteral("%1/%2").arg(newDir, newNames.value(file, file)));
    }
  }

  if (!error)
    fs::rename(work, newDir.toStdString(), error);
  if (error) {
    qWarning("could not take over the settings of Orbit: %s", error.message().c_str());
    fs::remove_all(work, error);
    return false;
  }

  qInfo().noquote() << "took over the settings of Orbit from:" << orbitDir;
  return true;
}

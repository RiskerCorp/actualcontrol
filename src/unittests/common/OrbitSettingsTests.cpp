/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "OrbitSettingsTests.h"

#include "common/OrbitSettings.h"
#include "common/Settings.h"

#include <QTemporaryDir>

namespace {

void write(const QString &path, const QByteArray &content)
{
  QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
  QFile file(path);
  QVERIFY(file.open(QFile::WriteOnly));
  file.write(content);
}

QByteArray read(const QString &path)
{
  QFile file(path);
  return file.open(QFile::ReadOnly) ? file.readAll() : QByteArray("(no file)");
}

//! The folder of an Orbit that is in use, with files in the default places
void writeOrbitFolder(const QString &dir)
{
  write(
      dir + "/Orbit.conf", "[client]\nremoteHost=mini.local\n\n[security]\ncertificate=" + dir.toUtf8() +
                               "/tls/orbit.pem\n\n[server]\nexternalConfigFile=/elsewhere/orbit-server.conf\n"
  );
  write(dir + "/orbit-server.conf", "section: links\nend\n");
  write(dir + "/tls/orbit.pem", "certificate");
  write(dir + "/tls/trusted-clients", "client");
  write(dir + "/tls/trusted-servers", "server");
}

} // namespace

void OrbitSettingsTests::takesOverEverything()
{
  const QTemporaryDir home;
  const auto orbit = home.filePath("Orbit");
  const auto renamed = home.filePath("Actual Control");
  writeOrbitFolder(orbit);
  const auto before = read(orbit + "/Orbit.conf");

  QVERIFY(importOrbitSettings(orbit, renamed));

  QCOMPARE(read(renamed + "/actualcontrol-server.conf"), "section: links\nend\n");
  QCOMPARE(read(renamed + "/tls/actualcontrol.pem"), "certificate");
  QCOMPARE(read(renamed + "/tls/trusted-clients"), "client");
  QCOMPARE(read(renamed + "/tls/trusted-servers"), "server");

  const QSettings settings(renamed + "/Actual Control.conf", QSettings::IniFormat);
  QCOMPARE(settings.value(Settings::Client::RemoteHost).toString(), "mini.local");
  // a path into the old folder follows, any other path stays
  QCOMPARE(settings.value(Settings::Security::Certificate).toString(), renamed + "/tls/actualcontrol.pem");
  QCOMPARE(settings.value(Settings::Server::ExternalConfigFile).toString(), "/elsewhere/orbit-server.conf");

  // Orbit still works, and no half-finished copy is left behind
  QCOMPARE(read(orbit + "/Orbit.conf"), before);
  QCOMPARE(read(orbit + "/tls/orbit.pem"), "certificate");
  QCOMPARE(QDir(home.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size(), 2);
}

void OrbitSettingsTests::leavesExistingSettingsAlone()
{
  const QTemporaryDir home;
  const auto orbit = home.filePath("Orbit");
  const auto renamed = home.filePath("Actual Control");
  writeOrbitFolder(orbit);

  // an empty folder is what clearing the settings leaves (see Diagnostic.cpp)
  QVERIFY(QDir().mkpath(renamed));
  QVERIFY(!importOrbitSettings(orbit, renamed));
  QVERIFY(QDir(renamed).isEmpty());
}

void OrbitSettingsTests::appStartsWithOrbitSettings()
{
  // see TestSettings.cpp: a folder of this test's own
  const auto configHome = qEnvironmentVariable("XDG_CONFIG_HOME");
  QVERIFY(!configHome.isEmpty());
  writeOrbitFolder(configHome + "/Orbit");

  // the first use of Settings in this program
  QCOMPARE(Settings::value(Settings::Client::RemoteHost).toString(), "mini.local");
  QCOMPARE(Settings::settingsFile(), QFileInfo(configHome + "/Actual Control/Actual Control.conf").absoluteFilePath());
  QCOMPARE(read(Settings::value(Settings::Security::Certificate).toString()), "certificate");
}

QTEST_MAIN(OrbitSettingsTests)

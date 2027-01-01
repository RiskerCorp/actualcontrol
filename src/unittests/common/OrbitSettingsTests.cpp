/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "common/OrbitSettings.h"
#include "common/Settings.h"

namespace {

//! The folder of an Orbit that is in use, with files in the default places
void writeOrbitFolder(const std::string &dir)
{
  test::writeFile(
      dir + "/Orbit.conf", "[client]\nremoteHost=mini.local\n\n[security]\ncertificate=" + dir +
                               "/tls/orbit.pem\n\n[server]\nexternalConfigFile=/elsewhere/orbit-server.conf\n"
  );
  test::writeFile(dir + "/orbit-server.conf", "section: links\nend\n");
  test::writeFile(dir + "/tls/orbit.pem", "certificate");
  test::writeFile(dir + "/tls/trusted-clients", "client");
  test::writeFile(dir + "/tls/trusted-servers", "server");
}

} // namespace

TEST(takesOverEverything)
{
  const test::TempFolder home;
  const auto orbit = (home / "Orbit").string();
  const auto renamed = (home / "Actual Control").string();
  writeOrbitFolder(orbit);
  const auto before = test::readFile(orbit + "/Orbit.conf");

  CHECK(importOrbitSettings(orbit, renamed));

  CHECK_EQUAL(test::readFile(renamed + "/actualcontrol-server.conf"), "section: links\nend\n");
  CHECK_EQUAL(test::readFile(renamed + "/tls/actualcontrol.pem"), "certificate");
  CHECK_EQUAL(test::readFile(renamed + "/tls/trusted-clients"), "client");
  CHECK_EQUAL(test::readFile(renamed + "/tls/trusted-servers"), "server");

  auto entries = IniFile::read(renamed + "/Actual Control.conf").value();
  const auto value = [&entries](std::string_view key) { return IniFile::decode(entries[std::string(key)]).front(); };
  CHECK_EQUAL(value(Settings::Client::RemoteHost), "mini.local");
  // a path into the old folder follows, any other path stays
  CHECK_EQUAL(value(Settings::Security::Certificate), renamed + "/tls/actualcontrol.pem");
  CHECK_EQUAL(value(Settings::Server::ExternalConfigFile), "/elsewhere/orbit-server.conf");

  // Orbit still works, and no half-finished copy is left behind
  CHECK_EQUAL(test::readFile(orbit + "/Orbit.conf"), before);
  CHECK_EQUAL(test::readFile(orbit + "/tls/orbit.pem"), "certificate");
  CHECK_EQUAL(std::distance(std::filesystem::directory_iterator(home.path()), {}), 2);
}

TEST(leavesExistingSettingsAlone)
{
  const test::TempFolder home;
  const auto orbit = (home / "Orbit").string();
  const auto renamed = (home / "Actual Control").string();
  writeOrbitFolder(orbit);

  // an empty folder is what clearing the settings leaves
  CHECK(std::filesystem::create_directory(renamed));
  CHECK(!importOrbitSettings(orbit, renamed));
  CHECK(std::filesystem::is_empty(renamed));
}

TEST(appStartsWithOrbitSettings)
{
  // see TestSettings.cpp: a folder of this test's own
  const std::string configHome = std::getenv("XDG_CONFIG_HOME");
  writeOrbitFolder(configHome + "/Orbit");

  // the first use of Settings in this program
  CHECK_EQUAL(Settings::value(Settings::Client::RemoteHost).toString(), "mini.local");
  CHECK_EQUAL(Settings::settingsFile(), configHome + "/Actual Control/Actual Control.conf");
  CHECK_EQUAL(test::readFile(Settings::value(Settings::Security::Certificate).toString()), "certificate");
}

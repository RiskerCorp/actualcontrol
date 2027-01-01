/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "OrbitSettings.h"

#include "base/Log.h"
#include "common/Constants.h"
#include "common/IniFile.h"

#include <filesystem>
#include <map>
#include <system_error>

namespace fs = std::filesystem;

bool importOrbitSettings(const std::string &orbitDir, const std::string &newDir)
{
  if (fs::exists(newDir) || !fs::exists(orbitDir + "/Orbit.conf"))
    return false;

  const auto settingsName = std::string(kAppName) + ".conf";
  const std::map<std::string, std::string> newNames = {
      {"Orbit.conf", settingsName},
      {"orbit-server.conf", std::string(kAppId) + "-server.conf"},
      {"tls/orbit.pem", std::string("tls/") + kAppId + ".pem"}
  };

  // Work in a folder next to it: newDir appears complete or not at all
  const fs::path work = newDir + ".import";
  std::error_code error;
  fs::remove_all(work, error);
  fs::copy(orbitDir, work, fs::copy_options::recursive, error);
  for (const auto &[oldName, newName] : newNames) {
    if (!error && fs::exists(work / oldName))
      fs::rename(work / oldName, work / newName, error);
  }

  if (!error) {
    // settings that point to a file in the old folder
    const auto file = (work / settingsName).string();
    const auto oldPrefix = orbitDir + "/";
    const auto before = IniFile::read(file);
    auto entries = before.value_or(IniFile::Entries());
    for (auto &[key, value] : entries) {
      const auto texts = IniFile::decode(value);
      if (texts.size() != 1 || !texts.front().starts_with(oldPrefix))
        continue;
      const auto oldName = texts.front().substr(oldPrefix.size());
      const auto newName = newNames.find(oldName);
      value = IniFile::encode(newDir + "/" + (newName == newNames.end() ? oldName : newName->second));
    }
    if (!before || !IniFile::write(file, entries))
      error = std::make_error_code(std::errc::io_error);
  }

  if (!error)
    fs::rename(work, newDir, error);
  if (error) {
    LOG_WARN("could not take over the settings of Orbit: %s", error.message().c_str());
    fs::remove_all(work, error);
    return false;
  }

  LOG_INFO("took over the settings of Orbit from: %s", orbitDir.c_str());
  return true;
}

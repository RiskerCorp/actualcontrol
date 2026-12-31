/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

#include <unistd.h>

namespace {

//! Gives a test program settings of its own
/*!
Part of every test (see create_test). Settings reads these variables the first
time it is used, which is after this. Without them a test loads the settings
of the Actual Control installed here and writes them back.
*/
class TestSettings
{
public:
  TestSettings()
  {
    auto pattern = (std::filesystem::temp_directory_path() / "actualcontrol-test-XXXXXX").string();
    if (mkdtemp(pattern.data()) == nullptr) {
      std::perror("no folder for the test settings");
      std::abort();
    }
    m_folder = pattern;
    setenv("XDG_CONFIG_HOME", m_folder.c_str(), 1);
    setenv("XDG_STATE_HOME", m_folder.c_str(), 1);
  }

  ~TestSettings()
  {
    std::error_code ignored;
    std::filesystem::remove_all(m_folder, ignored);
  }

  TestSettings(const TestSettings &) = delete;
  TestSettings &operator=(const TestSettings &) = delete;

private:
  std::string m_folder;
};

const TestSettings s_testSettings;

} // namespace

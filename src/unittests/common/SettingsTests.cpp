/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "common/Settings.h"

#include <sys/wait.h>
#include <unistd.h>

namespace {

const test::TempFolder s_folder;
const std::string s_file = s_folder / "Test.conf";

} // namespace

SETUP()
{
  Settings::setSettingsFile(s_file);
}

TEST(filesAreNextToTheSettings)
{
  const auto folder = s_folder.path().string();
  CHECK_EQUAL(Settings::settingsFile(), s_file);
  CHECK_EQUAL(Settings::settingsPath(), folder);
  CHECK_EQUAL(Settings::tlsDir(), folder + "/tls");
  CHECK_EQUAL(Settings::tlsTrustedServersDb(), folder + "/tls/trusted-servers");
  CHECK_EQUAL(Settings::tlsTrustedClientsDb(), folder + "/tls/trusted-clients");
}

TEST(everySetting_goesToTheFileAndBackToItsDefault)
{
  for (const auto key : Settings::validKeys()) {
    if (key == Settings::Core::ComputerName)
      continue; // see cleanComputerName
    const test::Case named{std::string(key)};
    const auto before = Settings::value(key);
    CHECK_EQUAL(before.toString(), Settings::defaultValue(key).toString());

    Settings::setValue(key, "new value");
    Settings::reload();
    CHECK_EQUAL(Settings::value(key).toString(), "new value");

    Settings::setValue(key);
    Settings::reload();
    CHECK_EQUAL(Settings::value(key).toString(), before.toString());
  }
}

TEST(reload_takesWhatTheOtherProgramSet)
{
  Settings::setValue(Settings::Core::Port, 24801);
  auto entries = IniFile::read(s_file).value();
  CHECK_EQUAL(entries["core/port"], "24801");
  entries["core/port"] = "24802";
  CHECK(IniFile::write(s_file, entries));

  CHECK_EQUAL(Settings::value(Settings::Core::Port).toInt(), 24801);
  Settings::reload();
  CHECK_EQUAL(Settings::value(Settings::Core::Port).toInt(), 24802);
  Settings::setValue(Settings::Core::Port);
}

TEST(fileThatCantBeRead_isNotReplaced)
{
  using std::filesystem::perms;
  Settings::setValue(Settings::Client::RemoteHost, "mini.local");
  const auto before = test::readFile(s_file);

  std::filesystem::permissions(s_file, perms::owner_write);
  Settings::reload();
  CHECK_EQUAL(Settings::value(Settings::Client::RemoteHost).toString(), "mini.local");
  Settings::setValue(Settings::Core::Port, 24801);
  std::filesystem::permissions(s_file, perms::owner_read | perms::owner_write);

  CHECK_EQUAL(test::readFile(s_file), before);
  Settings::setValue(Settings::Client::RemoteHost);
  Settings::setValue(Settings::Core::Port);
}

TEST(twoPrograms_keepWhatTheOtherSets)
{
  constexpr int count = 200;
  const auto setAll = [](const std::string &program) {
    for (int i = 0; i < count; ++i)
      Settings::setValue(Settings::Computer::key(program, std::to_string(i)), i);
  };
  const auto other = fork();
  if (other == 0) {
    setAll("core");
    _exit(0);
  }
  setAll("app");
  CHECK_EQUAL(waitpid(other, nullptr, 0), other);

  const auto entries = IniFile::read(s_file).value();
  for (const std::string program : {"core", "app"}) {
    for (int i = 0; i < count; ++i)
      CHECK(entries.contains(Settings::Computer::key(program, std::to_string(i))));
  }
}

TEST(replaceGroup_leavesNothingOfTheOldOne)
{
  Settings::replaceGroup("internalConfig/screens", {{"size", 2}, {"1/name", "mini"}, {"2/name", "iMac"}});
  Settings::replaceGroup("internalConfig/screens", {{"size", 1}, {"1/name", "book"}});

  CHECK_EQUAL(Settings::value("internalConfig/screens/1/name").toString(), "book");
  CHECK_EQUAL(IniFile::read(s_file)->contains("internalConfig/screens/2/name"), false);
}

TEST(cleanComputerName)
{
  Settings::setValue(
      Settings::Core::ComputerName, "--!_ _-C@o#mpu$t%e^&*(r)= +Name\n[1]2|3?4--5>6<,7`~/8*90\\.lan--..    .."
  );
  CHECK_EQUAL(Settings::value(Settings::Core::ComputerName).toString(), "Computer_Name_1234--567890.lan");

  Settings::setValue(Settings::Core::ComputerName, "." + std::string(300, 'f'));
  CHECK_EQUAL(Settings::value(Settings::Core::ComputerName).toString(), std::string(255, 'f'));
}

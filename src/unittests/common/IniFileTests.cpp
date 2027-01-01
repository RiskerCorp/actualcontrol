/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2027 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "common/IniFile.h"

// What QSettings wrote: people have files like these
TEST(readsFileOfQSettings)
{
  const auto entries = IniFile::parse(R"([General]
plain=text

[%General]
inSection=1

[computer_Mac%20mini]
aliases="a b, c", d, "quote \"q\"", \x41\xe9\x62
name=@Invalid()
tabs="one\ttwo\nthree\\four"

[internalConfig]
screens\1\name=@@home
screens\size=15
)");

  CHECK_EQUAL(entries.size(), 7u);
  CHECK_EQUAL(entries.at("plain"), "text");
  CHECK_EQUAL(entries.at("General/inSection"), "1");
  const std::vector<std::string> aliases = {"a b, c", "d", "quote \"q\"", "A\u00e9b"};
  CHECK_EQUAL(IniFile::decode(entries.at("computer_Mac mini/aliases")), aliases);
  CHECK(IniFile::decode(entries.at("computer_Mac mini/name")).empty());
  CHECK_EQUAL(IniFile::decode(entries.at("computer_Mac mini/tabs")).front(), "one\ttwo\nthree\\four");
  CHECK_EQUAL(IniFile::decode(entries.at("internalConfig/screens/1/name")).front(), "@home");
  CHECK_EQUAL(entries.at("internalConfig/screens/size"), "15");
}

TEST(everyText_comesBackTheSame)
{
  const std::vector<std::string> texts = {
      "",
      " ",
      "text",
      " spaces ",
      "a,b;c=d",
      "\"quoted\"",
      "\\back\\slash",
      "@at",
      "@Invalid()",
      "\x01"
      "f",
      "line\nline\r\t",
      "Mac mini \u00e9",
      "\U0001F5A5",
      std::string("a\0b", 3),
  };
  IniFile::Entries entries;
  for (const auto &text : texts) {
    CHECK_EQUAL(IniFile::decode(IniFile::encode(text)), std::vector{text});
    entries["computer_" + text + "/name %/" + std::to_string(entries.size())] = IniFile::encode(text);
  }
  CHECK_EQUAL(IniFile::decode(IniFile::encodeList(texts)), texts);
  CHECK_EQUAL(IniFile::parse(IniFile::format(entries)), entries);
}

TEST(read_tellsNoFileFromOneItCantRead)
{
  const test::TempFolder folder;
  CHECK_EQUAL(IniFile::read(folder / "none.conf").value(), IniFile::Entries());
  // opens, and then gives an error, like a file on a broken disk
  CHECK(!IniFile::read(folder.path()));
}

TEST(write_replacesFileBehindLink)
{
  const test::TempFolder folder;
  test::writeFile(folder / "real.conf", "[core]\nport=1\n");
  std::filesystem::create_symlink(folder / "real.conf", folder / "link.conf");
  std::filesystem::permissions(
      folder / "real.conf", std::filesystem::perms::owner_read | std::filesystem::perms::owner_write
  );

  CHECK(IniFile::write(folder / "link.conf", {{"core/port", "2"}}));

  CHECK_EQUAL(test::readFile(folder / "real.conf"), "[core]\nport=2\n");
  CHECK(std::filesystem::is_symlink(folder / "link.conf"));
  CHECK_EQUAL(
      std::filesystem::status(folder / "real.conf").permissions(),
      std::filesystem::perms::owner_read | std::filesystem::perms::owner_write
  );
  // nothing else stays behind
  CHECK_EQUAL(std::distance(std::filesystem::directory_iterator(folder.path()), {}), 2);
}

/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2027 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

//! The format of the settings file
/*!
It is the one of QSettings, which wrote this file until January 2027: older
versions, Orbit and Deskflow read it too. A value stays as it is in the file
until it is changed, also when it is of a kind this app has no use for.
*/
namespace IniFile {

//! The value of an empty list
constexpr std::string_view kNothing = "@Invalid()";

//! By key, such as "core/port", the value as it is written in the file
using Entries = std::map<std::string, std::string>;

//! No entries if there is no file at @p path, nothing if it can't be read
std::optional<Entries> read(const std::string &path);

//! Replaces the file at once, so no one ever reads half of it
bool write(const std::string &path, const Entries &entries);

//! The entries in the text of a file, and the other way around
Entries parse(std::string_view text);
std::string format(const Entries &entries);

//! The texts a value stands for: more than one if it is a list
std::vector<std::string> decode(std::string_view value);
std::string encode(const std::string &text);
std::string encodeList(const std::vector<std::string> &texts);

} // namespace IniFile

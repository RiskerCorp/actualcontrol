/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

#include "deskflow/FileDrag.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace deskflow::filedrag;

inline fs::path writeFile(const fs::path &path, const std::string &content)
{
  fs::create_directories(path.parent_path());
  std::ofstream(path, std::ios::binary) << content;
  return path;
}

inline std::string readFile(const fs::path &path)
{
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

inline Entry file(const std::string &path, uint64_t size)
{
  return {path, size, EntryType::File};
}

inline Entry dir(const std::string &path)
{
  return {path, 0, EntryType::Directory};
}

inline Entry link(const std::string &path, const std::string &target)
{
  return {path, 0, EntryType::Symlink, 0, target};
}

inline fs::perms permsOf(const fs::path &path)
{
  return fs::status(path).permissions() & fs::perms::mask;
}

inline std::vector<std::string> paths(const Manifest &m)
{
  std::vector<std::string> out;
  for (const auto &e : m.entries)
    out.push_back(e.path);
  return out;
}

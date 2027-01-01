/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2021 Barrier Contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "Fingerprint.h"

#include <algorithm>
#include <cctype>

namespace {

constexpr auto kSha1Start = "v2:sha1:";
constexpr auto kSha256Start = "v2:sha256:";

std::string lower(std::string text)
{
  std::ranges::transform(text, text.begin(), [](unsigned char c) { return std::tolower(c); });
  return text;
}

} // namespace

bool Fingerprint::isValid() const
{
  switch (type) {
  case Type::Sha1:
    return data.size() == 20;
  case Type::Sha256:
    return data.size() == 32;
  default:
    return false;
  }
}

std::string Fingerprint::toDbLine() const
{
  return isValid() ? (type == Type::Sha1 ? kSha1Start : kSha256Start) + lower(toHex(data)) : "";
}

Fingerprint Fingerprint::fromDbLine(const std::string &line)
{
  const auto text = lower(line);
  for (const auto &[start, type] : {std::pair(kSha1Start, Type::Sha1), std::pair(kSha256Start, Type::Sha256)}) {
    if (text.starts_with(start))
      return {type, fromHex(text.substr(std::string(start).size()))};
  }
  // the first version had only SHA-1, as "01:23:.."
  if (text.size() == 59 && std::ranges::count(text, ':') == 19)
    return {Type::Sha1, fromHex(text)};
  return {};
}

std::string toHex(const std::string &bytes, bool separated)
{
  constexpr auto digits = "0123456789ABCDEF";
  std::string text;
  for (const unsigned char byte : bytes) {
    if (separated && !text.empty())
      text += ':';
    text += digits[byte >> 4];
    text += digits[byte & 15];
  }
  return text;
}

std::string fromHex(const std::string &text)
{
  std::string digits;
  std::ranges::copy_if(text, std::back_inserter(digits), [](unsigned char c) { return std::isxdigit(c); });
  std::string bytes;
  for (size_t i = 0; i + 1 < digits.size(); i += 2)
    bytes += static_cast<char>(std::stoi(digits.substr(i, 2), nullptr, 16));
  return bytes;
}

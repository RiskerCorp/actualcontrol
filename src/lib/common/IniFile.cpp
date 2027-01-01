/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2027 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "IniFile.h"

#include <array>
#include <cerrno>
#include <cstdio>
#include <filesystem>

#include <strings.h>
#include <unistd.h>

namespace {

constexpr std::string_view kSpaces = " \t\r\n";
constexpr auto kDigits = "0123456789ABCDEF";

bool isHex(char c)
{
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

unsigned hexValue(char c)
{
  return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10;
}

std::string_view trimmed(std::string_view text)
{
  const auto first = text.find_first_not_of(kSpaces);
  if (first == std::string_view::npos)
    return {};
  return text.substr(first, text.find_last_not_of(kSpaces) - first + 1);
}

void appendUtf8(std::string &text, unsigned code)
{
  if (code < 0x80) {
    text += static_cast<char>(code);
  } else if (code < 0x800) {
    text += static_cast<char>(0xc0 | code >> 6);
    text += static_cast<char>(0x80 | (code & 0x3f));
  } else {
    text += static_cast<char>(0xe0 | code >> 12);
    text += static_cast<char>(0x80 | (code >> 6 & 0x3f));
    text += static_cast<char>(0x80 | (code & 0x3f));
  }
}

//! The characters of UTF-8 @p text, as the UTF-16 units that keys are written in
std::vector<unsigned> utf16(std::string_view text)
{
  std::vector<unsigned> units;
  for (size_t i = 0; i < text.size();) {
    const auto byte = static_cast<unsigned char>(text[i++]);
    const int more = byte >= 0xf0 ? 3 : byte >= 0xe0 ? 2 : byte >= 0xc0 ? 1 : 0;
    unsigned code = more == 0 ? byte : byte & (0x3f >> more);
    for (int j = 0; j < more && i < text.size(); ++j)
      code = code << 6 | (static_cast<unsigned char>(text[i++]) & 0x3f);
    if (code >= 0x10000) {
      units.push_back(0xd800 + ((code - 0x10000) >> 10));
      units.push_back(0xdc00 + ((code - 0x10000) & 0x3ff));
    } else {
      units.push_back(code);
    }
  }
  return units;
}

// Keys and sections: a letter that could mean something in the file is %XX or %UXXXX

std::string encodeKey(std::string_view key)
{
  std::string text;
  for (const auto unit : utf16(key)) {
    const bool isPlain = (unit >= 'a' && unit <= 'z') || (unit >= 'A' && unit <= 'Z') || (unit >= '0' && unit <= '9') ||
                         unit == '_' || unit == '-' || unit == '.';
    if (unit == '/') {
      text += '\\';
    } else if (isPlain) {
      text += static_cast<char>(unit);
    } else {
      text += unit > 0xff ? "%U" : "%";
      if (unit > 0xff) {
        text += kDigits[unit >> 12];
        text += kDigits[unit >> 8 & 15];
      }
      text += kDigits[unit >> 4 & 15];
      text += kDigits[unit & 15];
    }
  }
  return text;
}

std::string decodeKey(std::string_view text)
{
  std::string key;
  unsigned high = 0;
  for (size_t i = 0; i < text.size();) {
    if (text[i] == '\\') {
      key += '/';
      ++i;
      continue;
    }
    const bool isLong = text[i] == '%' && i + 1 < text.size() && text[i + 1] == 'U';
    const size_t start = i + (isLong ? 2 : 1);
    const size_t count = isLong ? 4 : 2;
    bool isCode = text[i] == '%' && start + count <= text.size();
    unsigned code = 0;
    for (size_t j = start; isCode && j < start + count; ++j) {
      isCode = isHex(text[j]);
      code = code << 4 | hexValue(text[j]);
    }
    if (!isCode) {
      key += text[i++];
      continue;
    }
    i = start + count;
    if (code >= 0xd800 && code < 0xdc00) {
      high = code;
    } else if (code >= 0xdc00 && code < 0xe000 && high != 0) {
      code = 0x10000 + ((high - 0xd800) << 10) + (code - 0xdc00);
      key += static_cast<char>(0xf0 | code >> 18);
      key += static_cast<char>(0x80 | (code >> 12 & 0x3f));
      key += static_cast<char>(0x80 | (code >> 6 & 0x3f));
      key += static_cast<char>(0x80 | (code & 0x3f));
      high = 0;
    } else {
      appendUtf8(key, code);
    }
  }
  return key;
}

//! The lines of a file. What is between quotes can go on over more lines, and a
//! line can go on after a backslash; what follows a semicolon says nothing.
class Lines
{
public:
  explicit Lines(std::string_view text) : m_text(text)
  {
  }

  std::optional<std::string> next()
  {
    while (m_position < m_text.size()) {
      std::string line;
      bool isQuoted = false;
      bool isComment = false;
      for (; m_position < m_text.size(); ++m_position) {
        const char c = m_text[m_position];
        if (c == '\n' || c == '\r') {
          if (!isQuoted)
            break;
          line += c;
        } else if (isComment) {
          continue;
        } else if (c == '\\' && m_position + 1 < m_text.size()) {
          const char escaped = m_text[++m_position];
          line += c;
          line += escaped;
          if (escaped == '\r' && m_position + 1 < m_text.size() && m_text[m_position + 1] == '\n')
            line += m_text[++m_position];
        } else if (c == ';' && !isQuoted) {
          isComment = true;
        } else {
          isQuoted ^= c == '"';
          line += c;
        }
      }
      ++m_position;
      if (const auto content = trimmed(line); !content.empty())
        return std::string(content);
    }
    return {};
  }

private:
  std::string_view m_text;
  size_t m_position = 0;
};

//! One text of a list ends at a comma, outside of quotes
std::string encodeText(const std::string &text)
{
  // "@" starts the values that are no text
  const std::string content = text.starts_with('@') ? "@" + text : text;
  bool needsQuotes = !content.empty() && (content.front() == ' ' || content.back() == ' ');
  bool isAfterCode = false;
  std::string result;
  for (const char c : content) {
    const auto byte = static_cast<unsigned char>(c);
    // a digit right after \x.. would be part of that
    if (isAfterCode && isHex(c)) {
      result += "\\x";
      if (byte > 15)
        result += static_cast<char>(kDigits[byte >> 4] | 0x20);
      result += static_cast<char>(kDigits[byte & 15] | (byte % 16 > 9 ? 0x20 : 0));
      continue;
    }
    isAfterCode = false;
    switch (c) {
    case '\0':
      result += "\\0";
      isAfterCode = true;
      break;
    case '\a':
      result += "\\a";
      break;
    case '\b':
      result += "\\b";
      break;
    case '\f':
      result += "\\f";
      break;
    case '\n':
      result += "\\n";
      break;
    case '\r':
      result += "\\r";
      break;
    case '\t':
      result += "\\t";
      break;
    case '\v':
      result += "\\v";
      break;
    case '"':
    case '\\':
      result += '\\';
      result += c;
      break;
    default:
      needsQuotes |= c == ';' || c == ',' || c == '=';
      if (byte < ' ') {
        result += "\\x";
        if (byte > 15)
          result += '1';
        result += static_cast<char>(kDigits[byte & 15] | (byte % 16 > 9 ? 0x20 : 0));
        isAfterCode = true;
      } else {
        result += c;
      }
    }
  }
  return needsQuotes ? '"' + result + '"' : result;
}

//! Nothing if @p text is a value that is no text
std::string unmarked(const std::string &text)
{
  if (!text.starts_with('@'))
    return text;
  if (text.starts_with("@@"))
    return text.substr(1);
  for (const std::string_view start : {"@ByteArray(", "@String("}) {
    if (text.starts_with(start) && text.ends_with(')'))
      return text.substr(start.size(), text.size() - start.size() - 1);
  }
  return text.ends_with(')') ? "" : text;
}

} // namespace

namespace IniFile {

Entries parse(std::string_view text)
{
  Entries entries;
  std::string section;
  if (text.starts_with("\xef\xbb\xbf"))
    text.remove_prefix(3);
  Lines lines(text);
  while (const auto line = lines.next()) {
    if (line->starts_with('[')) {
      const auto name = trimmed(std::string_view(*line).substr(1, line->find(']') - 1));
      // "General" holds the keys without a section
      if (strcasecmp(std::string(name).c_str(), "general") == 0)
        section.clear();
      else if (strcasecmp(std::string(name).c_str(), "%general") == 0)
        section = std::string(name.substr(1)) + "/";
      else
        section = decodeKey(name) + "/";
      continue;
    }
    const auto equals = line->find('=');
    if (equals == std::string::npos)
      continue;
    const auto key = decodeKey(trimmed(std::string_view(*line).substr(0, equals)));
    entries[section + key] = trimmed(std::string_view(*line).substr(equals + 1));
  }
  return entries;
}

std::string format(const Entries &entries)
{
  std::map<std::string, std::string> sections;
  for (const auto &[key, value] : entries) {
    const auto slash = key.find('/');
    const auto section = slash == std::string::npos ? "" : key.substr(0, slash);
    sections[section] += encodeKey(slash == std::string::npos ? key : key.substr(slash + 1)) + "=" + value + "\n";
  }
  std::string text;
  for (const auto &[section, lines] : sections) {
    if (!text.empty())
      text += '\n';
    if (section.empty())
      text += "[General]\n";
    else if (strcasecmp(section.c_str(), "general") == 0)
      text += "[%General]\n";
    else
      text += "[" + encodeKey(section) + "]\n";
    text += lines;
  }
  return text;
}

std::optional<Entries> read(const std::string &path)
{
  auto *file = std::fopen(path.c_str(), "r");
  if (file == nullptr)
    return errno == ENOENT ? std::optional(Entries()) : std::nullopt;
  std::string text;
  std::array<char, 4096> part;
  while (const auto size = std::fread(part.data(), 1, part.size(), file))
    text.append(part.data(), size);
  const bool isGood = std::ferror(file) == 0;
  std::fclose(file);
  return isGood ? std::optional(parse(text)) : std::nullopt;
}

bool write(const std::string &path, const Entries &entries)
{
  namespace fs = std::filesystem;
  std::error_code error;
  // the file may be a link to one elsewhere
  const auto target = fs::exists(path, error) ? fs::canonical(path, error) : fs::path(path);
  if (error)
    return false;
  if (target.has_parent_path())
    fs::create_directories(target.parent_path(), error);
  if (fs::exists(target, error) && access(target.c_str(), W_OK) != 0)
    return false;

  auto pattern = target.string() + ".XXXXXX";
  const int handle = mkstemp(pattern.data());
  if (handle < 0)
    return false;
  auto *file = fdopen(handle, "w");
  const auto text = format(entries);
  bool isGood = file != nullptr && std::fwrite(text.data(), 1, text.size(), file) == text.size();
  isGood = (file != nullptr ? std::fclose(file) : close(handle)) == 0 && isGood;
  if (isGood) {
    const auto permissions = fs::exists(target, error) ? fs::status(target, error).permissions()
                                                       : fs::perms::owner_read | fs::perms::owner_write |
                                                             fs::perms::group_read | fs::perms::others_read;
    fs::permissions(pattern, permissions, error);
    fs::rename(pattern, target, error);
    isGood = !error;
  }
  if (!isGood)
    fs::remove(pattern, error);
  return isGood;
}

std::vector<std::string> decode(std::string_view value)
{
  if (value == kNothing)
    return {};
  std::vector<std::string> texts;
  std::string text;
  bool isQuoted = false;
  bool wasQuoted = false;
  size_t escapedSize = 0;
  const auto finish = [&] {
    // spaces around a text only count between quotes, or written as \t
    while (!wasQuoted && text.size() > escapedSize && (text.back() == ' ' || text.back() == '\t'))
      text.pop_back();
    texts.push_back(unmarked(text));
    text.clear();
    wasQuoted = false;
    escapedSize = 0;
  };
  for (size_t i = 0; i < value.size(); ++i) {
    const char c = value[i];
    if (c == '"') {
      isQuoted = !isQuoted;
      wasQuoted = true;
    } else if (c == ',' && !isQuoted) {
      finish();
      while (i + 1 < value.size() && (value[i + 1] == ' ' || value[i + 1] == '\t'))
        ++i;
    } else if (c == '\\' && i + 1 < value.size()) {
      const char escaped = value[++i];
      constexpr std::string_view kNames = "abfnrtv\"?'\\";
      constexpr std::string_view kCharacters = "\a\b\f\n\r\t\v\"?'\\";
      if (const auto known = kNames.find(escaped); known != std::string_view::npos) {
        text += kCharacters[known];
      } else if (escaped == 'x' && i + 1 < value.size() && isHex(value[i + 1])) {
        unsigned code = 0;
        while (i + 1 < value.size() && isHex(value[i + 1]))
          code = code << 4 | hexValue(value[++i]);
        appendUtf8(text, code & 0xffff);
      } else if (escaped >= '0' && escaped <= '7') {
        unsigned code = escaped - '0';
        while (i + 1 < value.size() && value[i + 1] >= '0' && value[i + 1] <= '7')
          code = code << 3 | (value[++i] - '0');
        appendUtf8(text, code & 0xffff);
      } else if (escaped == '\r' && i + 1 < value.size() && value[i + 1] == '\n') {
        ++i;
      }
      escapedSize = text.size();
    } else {
      text += c;
    }
  }
  finish();
  return texts;
}

std::string encode(const std::string &text)
{
  return encodeText(text);
}

std::string encodeList(const std::vector<std::string> &texts)
{
  if (texts.empty())
    return std::string(kNothing);
  std::string value = encodeText(texts.front());
  for (size_t i = 1; i < texts.size(); ++i)
    value += ", " + encodeText(texts[i]);
  return value;
}

} // namespace IniFile

/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2027 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <chrono>
#include <cmath>
#include <concepts>
#include <filesystem>
#include <ranges>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

//! Adds a test to this program; TestMain.cpp runs them in the order of the file
#define TEST(name)                                                                                                     \
  static void test_##name();                                                                                           \
  static const test::Registration s_test_##name(#name, test_##name);                                                   \
  static void test_##name()

//! Runs once, before the tests
#define SETUP()                                                                                                        \
  static void test_setup();                                                                                            \
  static const test::Registration s_test_setup(test_setup);                                                            \
  static void test_setup()

// Each of these ends the test when it is not as expected, so they only go in
// a function that returns nothing.

#define CHECK(condition)                                                                                               \
  do {                                                                                                                 \
    if (!static_cast<bool>(condition))                                                                                 \
      return test::fail(__FILE__, __LINE__, #condition);                                                               \
  } while (false)

#define CHECK_EQUAL(value, expected)                                                                                   \
  do {                                                                                                                 \
    const auto checkedValue = value;                                                                                   \
    const auto checkedExpected = expected;                                                                             \
    if (!test::isEqual(checkedValue, checkedExpected))                                                                 \
      return test::fail(                                                                                               \
          __FILE__, __LINE__,                                                                                          \
          #value " is " + test::describe(checkedValue) + ", not " + test::describe(checkedExpected)                    \
      );                                                                                                               \
  } while (false)

#define CHECK_DIFFERENT(value, other)                                                                                  \
  do {                                                                                                                 \
    const auto checkedValue = value;                                                                                   \
    if (test::isEqual(checkedValue, other))                                                                            \
      return test::fail(__FILE__, __LINE__, #value " is " + test::describe(checkedValue));                             \
  } while (false)

//! For what another thread or program does
#define CHECK_SOON(condition) CHECK(test::waitFor([&] { return static_cast<bool>(condition); }))

#define CHECK_THROWS(exception, expression)                                                                            \
  do {                                                                                                                 \
    bool hasThrown = false;                                                                                            \
    try {                                                                                                              \
      (void)(expression);                                                                                              \
    } catch (const exception &) {                                                                                      \
      hasThrown = true;                                                                                                \
    }                                                                                                                  \
    if (!hasThrown)                                                                                                    \
      return test::fail(__FILE__, __LINE__, #expression " does not throw " #exception);                                \
  } while (false)

namespace test {

void fail(const char *file, int line, const std::string &what);

struct Registration
{
  Registration(const char *name, void (*run)());
  explicit Registration(void (*setup)());
};

//! Names one of the cases a test goes through, for when it fails
struct Case
{
  explicit Case(std::string name);
  ~Case();
  Case(const Case &) = delete;
  Case &operator=(const Case &) = delete;
};

//! Waits, while this thread handles what macOS sends it
void wait(std::chrono::milliseconds time);

template <typename Condition>
bool waitFor(Condition condition, std::chrono::milliseconds time = std::chrono::seconds(5))
{
  const auto end = std::chrono::steady_clock::now() + time;
  while (!condition()) {
    if (std::chrono::steady_clock::now() > end)
      return false;
    wait(std::chrono::milliseconds(5));
  }
  return true;
}

//! A folder that goes with this object
class TempFolder
{
public:
  TempFolder();
  ~TempFolder();
  TempFolder(const TempFolder &) = delete;
  TempFolder &operator=(const TempFolder &) = delete;

  const std::filesystem::path &path() const
  {
    return m_path;
  }
  std::filesystem::path operator/(const std::filesystem::path &name) const
  {
    return m_path / name;
  }

private:
  std::filesystem::path m_path;
};

std::string readFile(const std::filesystem::path &path);
//! Makes the folders to it too
void writeFile(const std::filesystem::path &path, std::string_view content);

//! The bytes written as hexadecimal digits, with spaces where you like
std::string bytes(std::string_view hex);

template <typename T> std::string describe(const T &value)
{
  if constexpr (std::convertible_to<T, std::string_view>) {
    std::string text = "\"";
    for (const unsigned char c : std::string_view(value)) {
      if (c < ' ') {
        constexpr auto digits = "0123456789abcdef";
        text += {'\\', 'x', digits[c >> 4], digits[c & 15]};
      } else {
        text += static_cast<char>(c);
      }
    }
    return text + '"';
  } else if constexpr (std::same_as<T, bool>) {
    return value ? "true" : "false";
  } else if constexpr (std::is_enum_v<T>) {
    return std::to_string(static_cast<long long>(value));
  } else if constexpr (std::integral<T>) {
    return std::to_string(value);
  } else if constexpr (requires(std::ostream &out) { out << value; }) {
    std::ostringstream out;
    out << value;
    return out.str();
  } else if constexpr (std::ranges::range<const T>) {
    std::string text = "{";
    for (const auto &part : value)
      text += (text.size() > 1 ? ", " : "") + describe(part);
    return text + "}";
  } else {
    return "something else";
  }
}

template <typename A, typename B> bool isEqual(const A &a, const B &b)
{
  constexpr bool areNumbers = std::integral<A> && std::integral<B>;
  if constexpr (std::convertible_to<A, std::string_view> && std::convertible_to<B, std::string_view>) {
    return std::string_view(a) == std::string_view(b);
  } else if constexpr (std::floating_point<A> || std::floating_point<B>) {
    // what is calculated is never exact
    const double precision = std::same_as<A, float> || std::same_as<B, float> ? 1e-5 : 1e-12;
    return a == b || std::abs(double(a) - double(b)) <= precision * std::min(std::abs(double(a)), std::abs(double(b)));
  } else if constexpr (areNumbers && !std::same_as<A, B>) {
    return std::common_type_t<A, long long>(a) == std::common_type_t<B, long long>(b);
  } else {
    return a == b;
  }
}

} // namespace test

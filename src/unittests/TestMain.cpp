/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2027 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "Test.h"

#include <CoreFoundation/CoreFoundation.h>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iterator>
#include <thread>
#include <vector>

namespace {

struct Test
{
  const char *name;
  void (*run)();
};

struct Program
{
  void (*setup)() = nullptr;
  std::vector<Test> tests;
  std::string currentCase;
  int failures = 0;
};

// made when the first test adds itself, whatever file that is in
Program &program()
{
  static Program program;
  return program;
}

//! Returns whether it went well
bool run(const char *name, void (*function)())
{
  const int before = program().failures;
  try {
    function();
  } catch (const std::exception &error) {
    test::fail(name, 0, std::string("exception: ") + error.what());
  } catch (...) {
    test::fail(name, 0, "exception");
  }
  const bool isGood = program().failures == before;
  std::printf("%s %s\n", isGood ? "pass" : "FAIL", name);
  std::fflush(stdout);
  return isGood;
}

} // namespace

namespace test {

void fail(const char *file, int line, const std::string &what)
{
  ++program().failures;
  const auto &currentCase = program().currentCase;
  std::printf("  %s:%d: %s%s%s\n", file, line, currentCase.c_str(), currentCase.empty() ? "" : ": ", what.c_str());
  std::fflush(stdout);
}

Registration::Registration(const char *name, void (*run)())
{
  program().tests.push_back({name, run});
}

Registration::Registration(void (*setup)())
{
  program().setup = setup;
}

Case::Case(std::string name)
{
  program().currentCase = std::move(name);
}

Case::~Case()
{
  program().currentCase.clear();
}

void wait(std::chrono::milliseconds time)
{
  const auto end = std::chrono::steady_clock::now() + time;
  const auto seconds = std::chrono::duration<double>(time).count();
  // returns at once when this thread has nothing to wait for
  CFRunLoopRunInMode(kCFRunLoopDefaultMode, seconds, false);
  std::this_thread::sleep_until(end);
}

TempFolder::TempFolder()
{
  auto pattern = (std::filesystem::temp_directory_path() / "actualcontrol-test-XXXXXX").string();
  if (mkdtemp(pattern.data()) == nullptr)
    throw std::runtime_error("no folder for the test");
  m_path = pattern;
}

TempFolder::~TempFolder()
{
  std::error_code ignored;
  std::filesystem::remove_all(m_path, ignored);
}

std::string readFile(const std::filesystem::path &path)
{
  std::ifstream file(path, std::ios::binary);
  return file ? std::string(std::istreambuf_iterator<char>(file), {}) : "(no file)";
}

void writeFile(const std::filesystem::path &path, std::string_view content)
{
  std::filesystem::create_directories(path.parent_path());
  std::ofstream(path, std::ios::binary) << content;
}

std::string bytes(std::string_view hex)
{
  std::string digits;
  for (const char c : hex) {
    if (c != ' ')
      digits += c;
  }
  std::string bytes;
  for (size_t i = 0; i + 1 < digits.size(); i += 2)
    bytes += static_cast<char>(std::stoi(digits.substr(i, 2), nullptr, 16));
  return bytes;
}

} // namespace test

//! Runs all tests, or those named on the command line
int main(int argc, char **argv)
{
  const std::vector<std::string_view> names(argv + 1, argv + argc);
  if (program().setup != nullptr && !run("setup", program().setup))
    return 1;
  for (const auto &test : program().tests) {
    if (names.empty() || std::ranges::find(names, test.name) != names.end())
      run(test.name, test.run);
  }
  return program().failures == 0 ? 0 : 1;
}

/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "CoreArguments.h"

#include "common/Constants.h"
#include "common/ExitCodes.h"
#include "common/VersionInfo.h"
#include "deskflow/ProtocolTypes.h"

#include <cstdio>
#include <cstdlib>

#include <getopt.h>
#include <strings.h>

namespace {

constexpr auto kOptions = R"(
Options:
  -h, --help                   Display Help on the command line
  -v, --version                Display version information
  --new-instance               Skip the check for a running instance, always
                               makes a new instance
  -s, --settings <configFile>  override configuration file to use

Arguments:
  coremode                     The mode to start in either: server or client
)";

[[noreturn]] void showHelp(int exitCode)
{
  std::printf("%s: %s\n", kCoreBinName, kDisplayVersion);
  std::printf("Usage: %s coremode [options]\n%s\n%s", kCoreBinName, kAppDescription, kOptions);
  std::exit(exitCode);
}

[[noreturn]] void showVersion()
{
  std::printf(
      "%s v%s, protocol v%d.%d\n%s\n", kCoreBinName, kDisplayVersion, kProtocolMajorVersion, kProtocolMinorVersion,
      kCopyright
  );
  std::exit(s_exitSuccess);
}

} // namespace

CoreArguments CoreArguments::parse(int argc, char **argv)
{
  constexpr int kNewInstance = 1;
  const option options[] = {
      {"help", no_argument, nullptr, 'h'},
      {"version", no_argument, nullptr, 'v'},
      {"new-instance", no_argument, nullptr, kNewInstance},
      {"settings", required_argument, nullptr, 's'},
      {}
  };
  CoreArguments arguments;
  for (int option = 0; (option = getopt_long(argc, argv, "hvs:", options, nullptr)) != -1;) {
    switch (option) {
    case 'h':
      showHelp(s_exitSuccess);
    case 'v':
      showVersion();
    case 's':
      arguments.settingsFile = optarg;
      break;
    case kNewInstance:
      arguments.newInstance = true;
      break;
    default: // it said what is wrong
      showHelp(s_exitArgs);
    }
  }
  const auto *mode = optind < argc ? argv[optind] : "";
  if (strcasecmp(mode, "server") == 0)
    arguments.mode = Mode::Server;
  else if (strcasecmp(mode, "client") == 0)
    arguments.mode = Mode::Client;
  else
    showHelp(s_exitSuccess);
  return arguments;
}

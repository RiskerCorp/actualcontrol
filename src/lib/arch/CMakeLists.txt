# SPDX-FileCopyrightText: (C) 2024 - 2025 Chris Rizzitello <sithlord48@gmail.com>
# SPDX-FileCopyrightText: (C) 2012 - 2024 Symless Ltd
# SPDX-FileCopyrightText: (C) 2009 - 2012 Nick Bolton
# SPDX-License-Identifier: MIT
# Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

# Platform Specific Code
set(PLATFORM_CODE
  unix/ArchMultithreadPosix.cpp
  unix/ArchMultithreadPosix.h
  unix/ArchMultithreadPosixSync.cpp
  unix/ArchNetworkBSD.cpp
  unix/ArchNetworkBSD.h
  unix/ArchNetworkBSDAddress.cpp
  unix/XArchUnix.cpp
  unix/XArchUnix.h
)

add_library(arch STATIC ${PLATFORM_CODE}
  Arch.cpp
  Arch.h
  ArchException.h
  IArchMultithread.h
  IArchNetwork.h
)

target_include_directories(arch
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/src/lib>
    $<BUILD_INTERFACE:${CMAKE_BINARY_DIR}/src/lib>
)

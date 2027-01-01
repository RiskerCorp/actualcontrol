# SPDX-FileCopyrightText: (C) 2024 - 2025 Chris Rizzitello <sithlord48@gmail.com>
# SPDX-License-Identifier: MIT
# Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

set(CORE_BINARY "${CMAKE_PROJECT_NAME}-core")

configure_file(Constants.h.in Constants.h @ONLY)
configure_file(VersionInfo.h.in VersionInfo.h @ONLY)

add_library(common STATIC
  Coordinate.h
  Enums.h
  ExitCodes.h
  HomePath.h
  IniFile.cpp
  IniFile.h
  KeyModifierID.h
  KeyboardModifier.h
  NetworkProtocol.h
  OrbitSettings.cpp
  OrbitSettings.h
  Settings.h
  Settings.cpp
  UrlConstants.h
  ${CMAKE_CURRENT_BINARY_DIR}/Constants.h
  ${CMAKE_CURRENT_BINARY_DIR}/VersionInfo.h
)

target_link_libraries(common PUBLIC base)

target_include_directories(common
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/src/lib>
    $<BUILD_INTERFACE:${CMAKE_BINARY_DIR}/src/lib>
)

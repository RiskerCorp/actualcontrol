# SPDX-FileCopyrightText: (C) 2024 - 2026 Deskflow Developers
# SPDX-FileCopyrightText: (C) 2012 - 2024 Symless Ltd
# SPDX-FileCopyrightText: (C) 2009 - 2012 Nick Bolton
# SPDX-License-Identifier: MIT
# Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
# Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.

cmake_minimum_required(VERSION 3.24)

# Link items by fill path
cmake_policy(SET CMP0003 NEW)

# Fix define escaping
cmake_policy(SET CMP0005 NEW)

# De-duplicate libraries on linker calls
if(POLICY CMP0156)
  cmake_policy(SET CMP0156 NEW)
endif()

#Project level options
option(ENABLE_COVERAGE "Enable test coverage" OFF)
option(BUILD_OSX_BUNDLE "Build mac os bundle" ON)

# Set CXX Requirements
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Actual Control's version when building without git metadata.
set(DESKFLOW_VERSION_MAJOR 1)
set(DESKFLOW_VERSION_MINOR 3)
set(DESKFLOW_VERSION_PATCH 2)
set(DESKFLOW_VERSION_TWEAK 0)

# Get the version from git if it's a git repository
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.git)
  find_package(Git)
  if(GIT_FOUND)
    execute_process(
      COMMAND ${GIT_EXECUTABLE} rev-parse --short=8 HEAD
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
      OUTPUT_VARIABLE GIT_SHA_SHORT
      ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    execute_process(
      COMMAND ${GIT_EXECUTABLE} describe --long --tags --match v* --always
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
      OUTPUT_VARIABLE GITREV
      ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    string(FIND "${GITREV}" "v" isRev)
    if(NOT ${isRev} EQUAL -1)
      string(REGEX MATCH [0-9]+ MAJOR ${GITREV})
      string(REGEX MATCH \\.[0-9]+ MINOR ${GITREV})
      string(REPLACE "." "" MINOR "${MINOR}")
      string(REGEX MATCH [0-9]+\- PATCH ${GITREV})
      string(REPLACE "-" "" PATCH "${PATCH}")
      string(REGEX MATCH \-[0-9]+\- TWEAK ${GITREV})
      string(REPLACE "-" "" TWEAK "${TWEAK}")
      set(DESKFLOW_VERSION_MAJOR ${MAJOR})
      set(DESKFLOW_VERSION_MINOR ${MINOR})
      set(DESKFLOW_VERSION_PATCH ${PATCH})
      set(DESKFLOW_VERSION_TWEAK ${TWEAK})
    else()
      set(DESKFLOW_VERSION_TWEAK "9999")
    endif()
    unset(GITREV)
  endif()
endif()

#Define our project
project(
  actualcontrol
  VERSION "${DESKFLOW_VERSION_MAJOR}.${DESKFLOW_VERSION_MINOR}.${DESKFLOW_VERSION_PATCH}.${DESKFLOW_VERSION_TWEAK}"
  DESCRIPTION "Keyboard, mouse, trackpad and file sharing between Macs"
  HOMEPAGE_URL "https://github.com/RiskerCorp/actualcontrol"
  LANGUAGES C CXX
)

# Define Additional "PROJECT" vars for packaging and metadata
set(CMAKE_PROJECT_PROPER_NAME "Actual Control")
set(CMAKE_PROJECT_VENDOR "A. Ichou")
set(CMAKE_PROJECT_COPYRIGHT "(C) 2026 ${CMAKE_PROJECT_VENDOR}")
set(CMAKE_PROJECT_CONTACT "${CMAKE_PROJECT_HOMEPAGE_URL}/issues")
set(CMAKE_PROJECT_REV_FQDN "io.github.riskercorp.actualcontrol")

#Unset the vars used in the project call
unset(DESKFLOW_VERSION_MAJOR)
unset(DESKFLOW_VERSION_MINOR)
unset(DESKFLOW_VERSION_PATCH)
unset(DESKFLOW_VERSION_TWEAK)

message(STATUS "Building ${CMAKE_PROJECT_NAME}-${CMAKE_PROJECT_VERSION}")

# Actual Control is macOS only. The Windows and Linux code inherited from
# Deskflow has been removed.
if(NOT APPLE)
  message(FATAL_ERROR "${CMAKE_PROJECT_PROPER_NAME} only builds on macOS. For other platforms, use Deskflow: https://github.com/deskflow/deskflow")
endif()

# the menu bar panel is SwiftUI
enable_language(Swift)
# link with the C++ linker even where Swift code is linked in: the Swift
# libraries come from macOS (see gui/panel)
set(CMAKE_Swift_LINKER_PREFERENCE_PROPAGATES FALSE)

# Set lib versions
set(REQUIRED_OPENSSL_VERSION 3.0)
set(REQUIRED_QT_VERSION 6.7.0)

# Control debug item visibility
# When not set logging is forced to DEBUG and show code locations
# Also exposes a test menu
if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
  message(STATUS "Disabling debug build")
  add_definitions(-DNDEBUG)
endif()

# Set Output Folders
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib")

# disables the use of signals,slots and emit
# Instead use Q_SIGNAL, Q_SLOT and Q_EMIT
add_definitions(-DQT_NO_KEYWORDS)

#Find and setup Qt
find_package(Qt6 ${REQUIRED_QT_VERSION} REQUIRED COMPONENTS Core Widgets Network)

# Define the location of Qt deployment tool
find_program(DEPLOYQT macdeployqt)
if(DEPLOYQT STREQUAL "DEPLOYQT-NOTFOUND")
  message(FATAL_ERROR "Unable to locate the Qt Deploy Tool: \"macdeployqt\"")
endif()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

message(STATUS "Qt version: ${Qt6_VERSION}")

include(cmake/Libraries.cmake)
configure_libs()

if(ENABLE_COVERAGE)
  message(STATUS "Enabling code coverage")
  include(cmake/CodeCoverage.cmake)
  append_coverage_compiler_flags()
  # Apparently solves the bug in gcov where it returns negative counts and confuses gcovr.
  # > Got negative hit value in gcov line 'branch  2 taken -1' caused by a bug in gcov tool
  # Bug report: https://gcc.gnu.org/bugzilla/show_bug.cgi?id=68080
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fprofile-update=atomic")
endif()

# Keep the builder's absolute paths (home directory, user name) out of binaries:
# __FILE__ in log/assert macros and debug info would otherwise embed them.
add_compile_options(
  "$<$<COMPILE_LANGUAGE:C,CXX,OBJC,OBJCXX>:-ffile-prefix-map=${CMAKE_SOURCE_DIR}=.>"
  "$<$<COMPILE_LANGUAGE:C,CXX,OBJC,OBJCXX>:-ffile-prefix-map=${CMAKE_BINARY_DIR}=build>"
  "$<$<COMPILE_LANGUAGE:Swift>:SHELL:-file-prefix-map ${CMAKE_SOURCE_DIR}=.>"
  "$<$<COMPILE_LANGUAGE:Swift>:SHELL:-file-prefix-map ${CMAKE_BINARY_DIR}=build>"
)

if(BUILD_OSX_BUNDLE AND APPLE_CODESIGN_DEV)
  include(cmake/MacCodesign.cmake)
endif()

# setup install paths
include(GNUInstallDirs)
if(BUILD_OSX_BUNDLE)
  set(CMAKE_INSTALL_BINDIR ${CMAKE_PROJECT_PROPER_NAME}.app/Contents/MacOS)
  set(CMAKE_INSTALL_LICENSE_DIR ${CMAKE_PROJECT_PROPER_NAME}.app/Contents/Resources)
  set(CMAKE_INSTALL_DOCDIR ${CMAKE_INSTALL_LICENSE_DIR}/docs)
else()
  set(CMAKE_INSTALL_LICENSE_DIR ${CMAKE_INSTALL_DATADIR}/licenses/${CMAKE_PROJECT_NAME})
  set(CMAKE_INSTALL_I18N_DIR ${CMAKE_INSTALL_DATADIR}/${CMAKE_PROJECT_NAME}/translations)
endif()

add_subdirectory(docs)

# build translations before source, I18N unit tests fail if they are missing
add_subdirectory(translations)

add_subdirectory(src)

install(
  FILES ${PROJECT_SOURCE_DIR}/LICENSE
  DESTINATION ${CMAKE_INSTALL_LICENSE_DIR}
)

install(
  FILES ${PROJECT_SOURCE_DIR}/LICENSES/LicenseRef-OpenSSL-Exception.txt
  DESTINATION ${CMAKE_INSTALL_LICENSE_DIR}
  RENAME LICENSE_EXCEPTION
)

# Include legal material in source-built installs as well as release packages.
install(
  FILES ${PROJECT_SOURCE_DIR}/NOTICE.md
        ${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md
        ${PROJECT_SOURCE_DIR}/docs/source-distribution.md
  DESTINATION ${CMAKE_INSTALL_LICENSE_DIR}/Legal
)
install(
  DIRECTORY ${PROJECT_SOURCE_DIR}/LICENSES
  DESTINATION ${CMAKE_INSTALL_LICENSE_DIR}/Legal
)
install(
  DIRECTORY ${PROJECT_SOURCE_DIR}/third-party/macos-arm64/
  DESTINATION ${CMAKE_INSTALL_LICENSE_DIR}/Legal/third-party
)

# Put the Qt libraries in the installed app and sign it
if(BUILD_OSX_BUNDLE)
  set(_codesign_identity "-")
  if(APPLE_CODESIGN_DEV)
    set(_codesign_identity "${APPLE_CODESIGN_DEV}")
  endif()
  install(CODE "execute_process(COMMAND
    ${DEPLOYQT}
    \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_PROJECT_PROPER_NAME}.app\"
    -hardened-runtime -timestamp \"-codesign=${_codesign_identity}\"
  )")
endif()

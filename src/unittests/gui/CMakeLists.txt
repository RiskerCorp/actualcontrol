# SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
# SPDX-License-Identifier: MIT
# Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
# Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

# TestSettings.cpp keeps the test away from the settings of an installed Actual Control
add_executable(AppTests
  main.swift
  ArrangementTests.swift
  CoreTests.swift
  RemoteControlTests.swift
  SettingsTests.swift
  Test.swift
  UpdateTests.swift
  WallpaperTests.swift
  ${CMAKE_SOURCE_DIR}/src/unittests/TestSettings.cpp
)
set_target_properties(AppTests PROPERTIES LINKER_LANGUAGE CXX)
target_compile_options(AppTests PRIVATE "$<$<COMPILE_LANGUAGE:Swift>:SHELL:-swift-version 6>")
target_link_libraries(AppTests PRIVATE gui)
add_test(NAME AppTests COMMAND AppTests)
set_property(GLOBAL APPEND PROPERTY ${CMAKE_PROJECT_NAME}_tests AppTests)

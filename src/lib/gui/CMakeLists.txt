# SPDX-FileCopyrightText: (C) 2024 - 2026 Deskflow Developers
# SPDX-FileCopyrightText: (C) 2024 Symless Ltd
# SPDX-License-Identifier: MIT
# Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
# Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

# What the app shares with the core, for Swift (module ActualControlBridge)
add_library(actualcontrol_bridge STATIC
  bridge/ActualControlBridge.h
  bridge/ActualControlBridge.mm
)
target_include_directories(actualcontrol_bridge PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/bridge")
target_link_libraries(actualcontrol_bridge PRIVATE base common net "-framework Foundation")

# The app itself, in Swift
file(GLOB_RECURSE app_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.swift")
add_library(gui STATIC ${app_sources})
set_target_properties(gui PROPERTIES
  Swift_MODULE_NAME ActualControlApp
  Swift_MODULE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/modules"
)
target_compile_options(gui PRIVATE "$<$<COMPILE_LANGUAGE:Swift>:SHELL:-swift-version 6>")
if(BUILD_TESTS)
  # the tests see everything in the module
  target_compile_options(gui PRIVATE "$<$<COMPILE_LANGUAGE:Swift>:-enable-testing>")
endif()
target_include_directories(gui INTERFACE "${CMAKE_CURRENT_BINARY_DIR}/modules")
target_link_libraries(gui PUBLIC actualcontrol_bridge Sparkle)

# Programs with it are linked with clang, as they hold C++ too: tell the linker
# where the Swift runtime is (it ships with macOS; the objects ask for it)
execute_process(COMMAND xcrun --show-sdk-path OUTPUT_VARIABLE sdk_path OUTPUT_STRIP_TRAILING_WHITESPACE)
execute_process(COMMAND xcrun --find swiftc OUTPUT_VARIABLE swiftc_path OUTPUT_STRIP_TRAILING_WHITESPACE)
get_filename_component(swift_toolchain "${swiftc_path}" DIRECTORY)
target_link_directories(gui INTERFACE
  "${sdk_path}/usr/lib/swift"
  "${swift_toolchain}/../lib/swift/macosx"
)

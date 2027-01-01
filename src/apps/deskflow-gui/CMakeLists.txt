# SPDX-FileCopyrightText: (C) 2024 - 2025 Chris Rizzitello <sithlord48@gmail.com>
# SPDX-FileCopyrightText: (C) 2024 Symless Ltd
# SPDX-License-Identifier: MIT
# Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
# Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

# a target cannot have a space in its name; the app gets its real name below
set(target ${CMAKE_PROJECT_NAME})

set(CMAKE_INCLUDE_CURRENT_DIR ON)

if(BUILD_OSX_BUNDLE)
  #setup our bundle plist file
  set(BUNDLE_EXECUTABLE_NAME "${CMAKE_PROJECT_PROPER_NAME}")
  set(BUNDLE_BUNDLE_NAME "${CMAKE_PROJECT_PROPER_NAME}")
  set(BUNDLE_DISPLAY_NAME "${CMAKE_PROJECT_PROPER_NAME}")
  set(BUNDLE_GUI_IDENTIFIER "${CMAKE_PROJECT_REV_FQDN}")
  set(BUNDLE_ICON_NAME ActualControl)
  set(BUNDLE_INFO_STRING "${CMAKE_PROJECT_DESCRIPTION}")
  set(BUNDLE_COPYRIGHT "${CMAKE_PROJECT_COPYRIGHT}. Based on Orbit, (C) 2026 Lucas Magotteaux, and Deskflow.")

  configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/../res/deskflow.plist.in
    ${CMAKE_CURRENT_BINARY_DIR}/deskflow.plist
    @ONLY
  )

  # ActualControl.icns: the app icon before macOS 26, a picture of
  # ActualControl.icon; Deskflow*: its logo, in the panel's About
  set(platform_extra ../res/ActualControl.icns ../res/DeskflowMark@2x.png ../res/DeskflowWordmark@2x.png
    ../res/BuyMeACoffee.png)

  # ActualControl.icon: the app icon, made with Icon Composer. actool compiles
  # it; it comes with Xcode, not with the command line tools alone.
  execute_process(COMMAND xcrun --find actool OUTPUT_QUIET ERROR_QUIET RESULT_VARIABLE actool_missing)
  if(actool_missing)
    message(WARNING "actool not found: the app only gets the icon for older macOS versions. Install Xcode.")
  else()
    set(icon_source "${CMAKE_CURRENT_SOURCE_DIR}/../res/ActualControl.icon")
    set(icon_dir "${CMAKE_CURRENT_BINARY_DIR}/icon")
    file(GLOB_RECURSE icon_files CONFIGURE_DEPENDS "${icon_source}/*")
    add_custom_command(
      OUTPUT "${icon_dir}/Assets.car"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${icon_dir}"
      COMMAND xcrun actool "${icon_source}" --compile "${icon_dir}" --app-icon ${BUNDLE_ICON_NAME}
        --platform macosx --minimum-deployment-target 14.0 --output-format human-readable-text
        --errors --warnings --output-partial-info-plist "${icon_dir}/icon.plist"
      DEPENDS ${icon_files}
      COMMENT "Compiling the app icon"
      VERBATIM
    )
    list(APPEND platform_extra "${icon_dir}/Assets.car")
  endif()
  set_source_files_properties(${platform_extra} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
endif()

add_executable(${target} MACOSX_BUNDLE
  ${platform_extra}
  main.swift
)

set_target_properties(${target} PROPERTIES
  OUTPUT_NAME "${CMAKE_PROJECT_PROPER_NAME}"
  Swift_MODULE_NAME ActualControlMain
  LINKER_LANGUAGE CXX
)
target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:Swift>:SHELL:-swift-version 6>")

target_link_libraries(${target} PRIVATE gui)

install(
  TARGETS ${target}
  RUNTIME_DEPENDENCY_SET guiDeps
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  BUNDLE DESTINATION .
)

if (BUILD_OSX_BUNDLE)
  # Without what only programmers and sandboxed apps need
  install(
    DIRECTORY "${SPARKLE_FRAMEWORK}"
    DESTINATION "${CMAKE_PROJECT_PROPER_NAME}.app/Contents/Frameworks"
    USE_SOURCE_PERMISSIONS
    PATTERN Headers EXCLUDE
    PATTERN PrivateHeaders EXCLUDE
    PATTERN Modules EXCLUDE
    PATTERN XPCServices EXCLUDE
  )

  set_target_properties(${target} PROPERTIES
    INSTALL_RPATH "@loader_path/../Libraries;@loader_path/../Frameworks"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/deskflow.plist"
    XCODE_ATTRIBUTE_ENABLE_HARDENED_RUNTIME YES
  )
  if (APPLE_CODESIGN_DEV)
    configure_mac_codesign(${target})
  endif()
else()
  set_target_properties(${target} PROPERTIES MACOSX_BUNDLE FALSE)
endif()

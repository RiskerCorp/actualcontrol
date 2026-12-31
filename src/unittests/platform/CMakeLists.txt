# SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
# SPDX-License-Identifier: MIT
# Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
# Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.

if(APPLE)
  create_test(
    NAME OSXMouseButtonCaptureTests
    DEPENDS platform
    LIBS base arch
    SOURCE OSXMouseButtonCaptureTests.cpp
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/platform"
  )
  create_test(
    NAME OSXCursorHoldTests
    DEPENDS platform
    LIBS base arch
    SOURCE OSXCursorHoldTests.cpp
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/platform"
  )
  create_test(
    NAME OSXClipboardMonitorTests
    DEPENDS platform
    LIBS base arch
    SOURCE OSXClipboardMonitorTests.cpp
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/platform"
  )
  create_test(
    NAME OSXClipboardTests
    DEPENDS platform
    LIBS base arch Qt6::Gui
    SOURCE OSXClipboardTests.cpp
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/platform"
  )
  create_test(
    NAME OSXTrackpadGestureTests
    DEPENDS platform
    LIBS base arch
    SOURCE OSXTrackpadGestureTests.cpp
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/platform"
  )
  create_test(
    NAME OSXTrackpadZoomTests
    DEPENDS platform
    LIBS base arch
    SOURCE OSXTrackpadZoomTests.cpp
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/platform"
  )
  create_test(
    NAME OSXKeyStateTests
    DEPENDS platform
    LIBS base arch
    SOURCE OSXKeyStateTests.cpp
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/platform"
  )
  create_test(
    NAME OSXThreadHelpersTests
    DEPENDS platform
    LIBS base arch
    SOURCE OSXThreadHelpersTests.cpp
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/platform"
  )
endif()

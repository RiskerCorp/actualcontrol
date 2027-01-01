# SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
# SPDX-License-Identifier: MIT
# Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
# Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

create_test(
  NAME ClipboardTests
  DEPENDS app
  LIBS arch base io
  SOURCE ClipboardTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

create_test(
  NAME ClipboardChunksTests
  DEPENDS app
  LIBS arch base io
  SOURCE ClipboardChunksTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

create_test(
  NAME ProtocolUtilTests
  DEPENDS app
  LIBS arch base io
  SOURCE ProtocolUtilTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

create_test(
  NAME PacketStreamFilterTests
  DEPENDS app
  LIBS arch base io mt
  SOURCE PacketStreamFilterTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

create_test(
  NAME IKeyStateTests
  DEPENDS app
  LIBS arch base
  SOURCE IKeyStateTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

create_test(
  NAME KeyMapTests
  DEPENDS app
  LIBS arch base
  SOURCE KeyMapTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

create_test(
  NAME KeyStateTests
  DEPENDS app
  LIBS arch base mt
  SOURCE KeyStateTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

create_test(
  NAME KeyboardLayoutManagerTests
  DEPENDS app
  LIBS arch base
  SOURCE KeyboardLayoutManagerTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

create_test(
  NAME FileDragManifestTests
  DEPENDS app
  LIBS server client arch base io mt net platform
  SOURCE FileDragManifestTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

create_test(
  NAME FileDragTransferTests
  DEPENDS app
  LIBS server client arch base io mt net platform
  SOURCE FileDragTransferTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

create_test(
  NAME FileDragPreviewTests
  DEPENDS app
  LIBS server client arch base io mt net platform
  SOURCE FileDragPreviewTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

create_test(
  NAME WheelLinesTests
  DEPENDS app
  LIBS arch base io
  SOURCE WheelLinesTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

create_test(
  NAME ServerAppTests
  DEPENDS app
  LIBS server client arch base io mt net platform
  SOURCE ServerAppTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

create_test(
  NAME CoreIpcServerTests
  DEPENDS app
  LIBS server client arch base io mt net platform
  SOURCE CoreIpcServerTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/deskflow"
)

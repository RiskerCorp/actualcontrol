# SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
# SPDX-License-Identifier: MIT
# Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.

create_test(
  NAME ClientTests
  DEPENDS client
  LIBS arch base io mt net platform server app
  SOURCE ClientTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/client"
)

create_test(
  NAME ClientConnectionTests
  DEPENDS client
  LIBS arch base io mt net platform server app
  SOURCE ClientConnectionTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/client"
)

create_test(
  NAME ClientScreenUnlockTests
  DEPENDS client
  LIBS arch base io mt net platform server app
  SOURCE ClientScreenUnlockTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/client"
)

create_test(
  NAME ServerProxyTests
  DEPENDS client
  LIBS arch base io mt net platform server app
  SOURCE ServerProxyTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/client"
)

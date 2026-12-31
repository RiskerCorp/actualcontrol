# SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
# SPDX-License-Identifier: MIT
# Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.

create_test(
  NAME ArchTests
  DEPENDS arch
  LIBS base
  SOURCE ArchTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/arch"
)

create_test(
  NAME ArchMultithreadTests
  DEPENDS arch
  LIBS base
  SOURCE ArchMultithreadTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/arch"
)

create_test(
  NAME ArchNetworkTests
  DEPENDS arch
  LIBS base Qt::Network
  SOURCE ArchNetworkTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/arch"
)

# A broken socket wakeup must fail the suite instead of hanging CI.
set_tests_properties(ArchNetworkTests PROPERTIES TIMEOUT 60)

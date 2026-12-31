# SPDX-FileCopyrightText: (C) 2019 - 2026 Chris Rizzitello <sithlord48@gmail.com>
# SPDX-License-Identifier: MIT
# Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.

# Show our documents in the IDE
add_custom_target(docs ALL
  SOURCES
    Configuration.md
)

install(
  FILES
    Configuration.md
  DESTINATION ${CMAKE_INSTALL_DOCDIR}
)

# Make sure that help docs are moved.
add_custom_command(
    TARGET docs PRE_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      ${CMAKE_CURRENT_SOURCE_DIR}/Configuration.md
      ${CMAKE_CURRENT_BINARY_DIR}/Configuration.md
)

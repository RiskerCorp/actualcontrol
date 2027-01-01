# SPDX-FileCopyrightText: (C) 2027 A. Ichou
# SPDX-License-Identifier: MIT
# Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

# Sparkle, which updates the app: downloaded as its makers built it
include(FetchContent)
FetchContent_Declare(sparkle
  URL https://github.com/sparkle-project/Sparkle/releases/download/2.11.2/Sparkle-2.11.2.tar.xz
  URL_HASH SHA256=5bf1bedbee125ed4de7fa2499969976ba5bd8e2a5bd0c2e3a6ad8757178ac528
)
FetchContent_MakeAvailable(sparkle)
set(SPARKLE_FRAMEWORK "${sparkle_SOURCE_DIR}/Sparkle.framework")

add_library(Sparkle SHARED IMPORTED GLOBAL)
set_target_properties(Sparkle PROPERTIES
  FRAMEWORK TRUE
  IMPORTED_LOCATION "${SPARKLE_FRAMEWORK}/Versions/B/Sparkle"
)

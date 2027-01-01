# SPDX-FileCopyrightText: (C) 2024, 2026 Chris Rizzitello <sithlord48@gmail.com>
# SPDX-FileCopyrightText: (C) 2012 - 2024 Symless Ltd
# SPDX-FileCopyrightText: (C) 2009 - 2012 Nick Bolton
# SPDX-License-Identifier: MIT
# Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
# Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

add_library(client STATIC
  core/Client.cpp
  core/Client.h
  core/ClientClipboard.cpp
  core/ClientConnection.cpp
  core/ClientFileDrag.cpp
  proxy/ServerProxy.cpp
  proxy/ServerProxy.h
  proxy/ServerProxy1_10.cpp
  proxy/ServerProxy1_10.h
  proxy/ServerProxy1_7.cpp
  proxy/ServerProxy1_7.h
  proxy/ServerProxy1_8.cpp
  proxy/ServerProxy1_8.h
  proxy/ServerProxy1_9.cpp
  proxy/ServerProxy1_9.h
  proxy/ServerProxyInput.cpp
)

target_link_libraries(client PUBLIC common)

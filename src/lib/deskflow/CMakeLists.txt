# SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
# SPDX-FileCopyrightText: (C) 2024 - 2026 Chris Rizzitello <sithlord48@gmail.com>
# SPDX-FileCopyrightText: (C) 2012 - 2025 Symless Ltd
# SPDX-FileCopyrightText: (C) 2009 - 2012 Nick Bolton
# SPDX-License-Identifier: MIT
# Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.

set(lib_name app)

# arch
if(UNIX)
  set(PLATFORM_CODE
    unix/AppUtilUnix.cpp
    unix/AppUtilUnix.h
  )
endif()

add_library(${lib_name} STATIC ${PLATFORM_CODE}
  App.cpp
  App.h
  AppUtil.cpp
  AppUtil.h
  Chunk.cpp
  Chunk.h
  ClientApp.cpp
  ClientApp.h
  ClipboardTypes.h
  Clipboard.cpp
  Clipboard.h
  ClipboardChunk.cpp
  FileDrag.cpp
  ScreenUnlock.cpp
  ScreenUnlock.h
  FileDrag.h
  FileDragReceiver.cpp
  FileDragReceiver.h
  FileDragSender.cpp
  FileDragSender.h
  ClipboardChunk.h
  Computer.cpp
  Computer.h
  DeskflowException.cpp
  DeskflowException.h
  DisplayException.cpp
  DisplayException.h
  DisplayInvalidException.h
  IApp.h
  IClient.h
  IClipboard.cpp
  IClipboard.h
  IComputer.h
  IKeyState.cpp
  IKeyState.h
  IPlatformComputer.h
  IPrimaryComputer.cpp
  IPrimaryComputer.h
  IScreenSaver.h
  ISecondaryComputer.h
  KeyTypes.cpp
  KeyTypes.h
  keyboard/KeyMap.cpp
  keyboard/KeyMap.h
  keyboard/KeyMapKeystrokes.cpp
  keyboard/KeyMapLookup.cpp
  keyboard/KeyMapNames.cpp
  keyboard/KeyState.cpp
  keyboard/KeyState.h
  keyboard/KeyStateTables.cpp
  keyboard/KeyStateTables.h
  protocol/ClientInfo.h
  protocol/ClipboardMessages.h
  protocol/CommandMessages.h
  protocol/ErrorMessages.h
  protocol/FileMessages.h
  protocol/HandshakeMessages.h
  protocol/InfoMessages.h
  protocol/KeyboardMessages.h
  protocol/MouseMessages.h
  protocol/ProtocolConstants.h
  protocol/QueryMessages.h
  protocol/SystemMessages.h
  protocol/UnlockMessages.h
  MouseTypes.h
  OptionTypes.h
  PacketStreamFilter.cpp
  PacketStreamFilter.h
  PlatformComputer.cpp
  PlatformComputer.h
  ProtocolTypes.cpp
  ProtocolTypes.h
  ProtocolUtil.cpp
  ProtocolUtil.h
  ServerApp.cpp
  ServerApp.h
  StreamChunker.cpp
  StreamChunker.h
  KeyboardLayoutManager.cpp
  KeyboardLayoutManager.h
  ipc/IpcServer.cpp
  ipc/IpcServer.h
  ipc/DaemonIpcServer.cpp
  ipc/DaemonIpcServer.h
  ipc/CoreIpc.cpp
  ipc/CoreIpc.h
  ipc/CoreIpcServer.cpp
  ipc/CoreIpcServer.h
)

target_link_libraries(${lib_name}
  PUBLIC
    common
    Qt6::Network
  PRIVATE
    platform
)

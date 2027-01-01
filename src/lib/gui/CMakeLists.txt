# SPDX-FileCopyrightText: (C) 2024 - 2026 Deskflow Developers
# SPDX-FileCopyrightText: (C) 2024 Symless Ltd
# SPDX-License-Identifier: MIT
# Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
# Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.

set(target gui)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

set (platform_sources
  Alert.h
  Alert.mm
  OSXHelpers.h
  OSXHelpers.mm
  ActualControlPanel.h
  ActualControlPanel.mm
  OSXScreenUnlockPassword.h
  OSXScreenUnlockPassword.mm
)
add_subdirectory(panel)

add_library(${target} STATIC
  ${platform_sources}
  controller/AppController.cpp
  controller/AppController.h
  controller/AppControllerCore.cpp
  controller/AppControllerModes.cpp
  controller/AppControllerPanel.cpp
  controller/AppControllerSecurity.cpp
  Diagnostic.cpp
  Diagnostic.h
  ActualControlDiscovery.cpp
  ActualControlDiscovery.h
  ActualControlRemoteControl.cpp
  ActualControlRemoteControl.h
  Messages.cpp
  Messages.h
  TlsUtility.cpp
  TlsUtility.h
  config/ComputerConfig.h
  config/Computer.cpp
  config/Computer.h
  config/ComputerList.cpp
  config/ComputerList.h
  config/ServerConfig.cpp
  config/ServerConfig.h
  core/ConnectionStatus.cpp
  core/ConnectionStatus.h
  core/CoreProcess.cpp
  core/CoreProcess.h
  core/CoreProcessControl.cpp
  ipc/IpcClient.cpp
  ipc/IpcClient.h
  ipc/CoreIpcClient.cpp
  ipc/CoreIpcClient.h
)

target_link_libraries(${target}
  PUBLIC
    common
    platform
    net
    Qt6::Gui
    Qt6::Network
)

target_link_libraries(${target} PRIVATE actualcontrol_panel)
add_dependencies(${target} actualcontrol_panel_header)
set_source_files_properties(ActualControlPanel.mm Alert.mm OSXScreenUnlockPassword.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
find_library(OPEN_DIRECTORY_LIBRARY OpenDirectory)
find_library(SECURITY_LIBRARY Security)
find_library(SYSTEM_CONFIGURATION_LIBRARY SystemConfiguration)
target_link_libraries(${target} PRIVATE ${OPEN_DIRECTORY_LIBRARY} ${SECURITY_LIBRARY} ${SYSTEM_CONFIGURATION_LIBRARY})

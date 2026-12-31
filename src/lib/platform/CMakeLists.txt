# SPDX-FileCopyrightText: (C) 2024 - 2026 Chris Rizzitello <sithlord48@gmail.com>
# SPDX-FileCopyrightText: (C) 2012 - 2024 Symless Ltd
# SPDX-FileCopyrightText: (C) 2009 - 2012 Nick Bolton
# SPDX-License-Identifier: MIT
# Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.

if(APPLE)
  set(PLATFORM_SOURCES
    OSXCursorHold.h
    OSXMouseButtonCapture.h
    IOSXKeyResource.cpp
    IOSXKeyResource.h
    OSXAutoTypes.h
    OSXClipboard.cpp
    OSXClipboard.h
    OSXClipboardMonitor.cpp
    OSXClipboardMonitor.h
    OSXClipboardAnyBitmapConverter.cpp
    OSXClipboardAnyBitmapConverter.h
    OSXClipboardAnyTextConverter.cpp
    OSXClipboardAnyTextConverter.h
    OSXClipboardBMPConverter.cpp
    OSXClipboardBMPConverter.h
    OSXClipboardHTMLConverter.cpp
    OSXClipboardHTMLConverter.h
    OSXClipboardTextConverter.cpp
    OSXClipboardTextConverter.h
    OSXClipboardUTF8Converter.cpp
    OSXClipboardUTF8Converter.h
    OSXClipboardUTF16Converter.cpp
    OSXClipboardUTF16Converter.h
    OSXCallbackTargets.h
    OSXCocoaApp.h
    OSXCocoaApp.m
    OSXQuitHandler.h
    OSXQuitHandler.m
    computer/OSXComputer.h
    computer/OSXComputer.mm
    computer/OSXComputerCursor.mm
    computer/OSXComputerFileDrag.mm
    computer/OSXComputerHelpers.h
    computer/OSXComputerInput.mm
    computer/OSXComputerKeys.mm
    computer/OSXComputerOutput.mm
    computer/OSXComputerPower.mm
    computer/OSXComputerUnlock.mm
    keyboard/OSXKeyState.cpp
    keyboard/OSXKeyState.h
    keyboard/OSXKeyStateMap.cpp
    keyboard/OSXKeyStateOutput.cpp
    keyboard/OSXVirtualKeys.h
    OSXEventQueueBuffer.cpp
    OSXEventQueueBuffer.h
    OSXKeyLayoutResource.cpp
    OSXKeyLayoutResource.h
    OSXMediaKeySupport.h
    OSXMediaKeySupport.m
    OSXFileDrag.h
    OSXFileDrag.mm
    OSXScreenUnlock.h
    OSXScreenUnlock.mm
    OSXTrackpadGesture.h
    OSXTrackpadGesture.mm
    OSXTrackpadZoom.h
    OSXTrackpadZoom.mm
    OSXPasteboardPeeker.h
    OSXPasteboardPeeker.m
    OSXPowerManager.cpp
    OSXPowerManager.h
    OSXRunLoop.cpp
    OSXRunLoop.h
    OSXScreenSaver.cpp
    OSXScreenSaver.h
    OSXScreenSaverControl.h
    OSXScreenSaverUtil.h
    OSXScreenSaverUtil.m
  )
endif()

add_library(platform STATIC ${PLATFORM_SOURCES})

target_link_libraries(platform PUBLIC client ${libs})

if(UNIX)
  target_link_libraries(platform PRIVATE net app)

  if(APPLE)
    find_library(COCOA_LIBRARY Cocoa)
    find_library(UTI_LIBRARY UniformTypeIdentifiers)
    find_library(LOCAL_AUTHENTICATION_LIBRARY LocalAuthentication)
    find_library(LOCAL_AUTHENTICATION_UI_LIBRARY LocalAuthenticationEmbeddedUI)
    find_library(SECURITY_LIBRARY Security)
    target_link_libraries(
      platform PUBLIC ${COCOA_LIBRARY} ${UTI_LIBRARY} ${LOCAL_AUTHENTICATION_LIBRARY}
      ${LOCAL_AUTHENTICATION_UI_LIBRARY} ${SECURITY_LIBRARY}
    )
    set_source_files_properties(OSXFileDrag.mm OSXScreenUnlock.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  endif()
endif()

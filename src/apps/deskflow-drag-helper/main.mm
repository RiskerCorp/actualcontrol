/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

// deskflow-drag-helper: receiving half of a cross-computer file drag (macOS).
//
// deskflow-core starts this process and talks to it with one JSON object per
// line on stdin/stdout:
//
//   core -> helper
//     {"cmd":"begin","id":1,"x":10,"y":20,"items":[{"name":"a.txt","size":3,"path":"/staging/a.txt","isDir":false}]}
//     {"cmd":"begin","id":1,"x":10,"y":20,"local":true,"items":[...]}  drag local files as they are
//     {"cmd":"pressAt","id":1,"x":10,"y":20}  park the panel there, then report "placed"
//     {"cmd":"progress","id":1,"index":0,"bytes":1024}
//     {"cmd":"itemReady","id":1,"index":0}
//     {"cmd":"abort","id":1}
//
//   helper -> core
//     {"evt":"hello"}
//     {"evt":"ready","id":1}                 panel is on screen, following the cursor
//     {"evt":"placed","id":1}                panel is parked at the pressAt point: press now
//     {"evt":"ended","id":1,"accepted":true} drag session ended
//     {"evt":"delivered","id":1,"index":0,"ok":true}
//     {"evt":"cancel","id":1}                user pressed Finder's cancel button
//     {"evt":"log","level":"info","msg":"..."}
//
// On "begin" it shows a tiny invisible, non-activating panel at (x, y). The
// core then injects a left mouse-down there, which starts a native drag with
// one file promise per item (file or folder). A promise is fulfilled (the
// staged item moved to where the user dropped) once "itemReady" arrived for
// it. Until then a placeholder sits at the destination with published file
// progress, which Finder shows as a dimmed icon with a progress bar and a
// cancel button. The helper exits when stdin closes.
//
// A "local" drag carries the items' own file URLs instead of promises, like a
// drag started in Finder: the drop target copies or moves them itself. The
// server uses it to give a drag back when the cursor returns before the drop.

#import "Commands.h"
#import "Messages.h"

#import <Cocoa/Cocoa.h>

#include "platform/OSXQuitHandler.h"

using namespace draghelper;

int main(int, char **)
{
  @autoreleasepool {
    [NSApplication sharedApplication];
    // no Dock icon, never activated by our own panel
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    installCocoaQuitHandler([](void *) { [NSApp terminate:nil]; }, nullptr);

    [NSThread detachNewThreadWithBlock:^{
      readCommands();
    }];
    emit(@{@"evt" : @"hello"});
    [NSApp run];
  }
  return 0;
}

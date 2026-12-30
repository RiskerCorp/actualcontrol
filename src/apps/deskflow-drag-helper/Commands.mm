/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#import "Commands.h"

#import "CopyWindow.h"
#import "DragView.h"
#import "Messages.h"
#import "Session.h"

#include <algorithm>
#include <memory>

#include <unistd.h>

namespace draghelper {

namespace {

// After "placed", the core's press must reach the panel within this long.
constexpr int64_t kPressTimeout = 2 * NSEC_PER_SEC;

// main thread only
NSPanel *s_panel = nil;
DFDragView *s_view = nil;
NSTimer *s_followTimer = nil;

// Keep the panel centred under the cursor until the press reaches it: on a
// server the user moves the real cursor while the drag is being set up.
void startFollowingCursor()
{
  [s_followTimer invalidate];
  const CFAbsoluteTime until = CFAbsoluteTimeGetCurrent() + 3.0;
  s_followTimer = [NSTimer
      scheduledTimerWithTimeInterval:1.0 / 120.0
                             repeats:YES
                               block:^(NSTimer *timer) {
                                 if (!s_panel.visible || CFAbsoluteTimeGetCurrent() > until) {
                                   [timer invalidate];
                                   return;
                                 }
                                 const NSPoint p = NSEvent.mouseLocation;
                                 const NSSize size = s_panel.frame.size;
                                 [s_panel setFrameOrigin:NSMakePoint(p.x - size.width / 2, p.y - size.height / 2)];
                               }];
}

void ensurePanel()
{
  if (s_panel != nil) {
    return;
  }
  // big enough to stay under a moving cursor between two follow updates
  const CGFloat size = 96;
  s_panel = [[NSPanel alloc] initWithContentRect:NSMakeRect(0, 0, size, size)
                                       styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                                         backing:NSBackingStoreBuffered
                                           defer:NO];
  s_panel.becomesKeyOnlyIfNeeded = YES;
  s_panel.floatingPanel = YES;
  s_panel.hidesOnDeactivate = NO;
  s_panel.level = NSPopUpMenuWindowLevel;
  s_panel.opaque = NO;
  s_panel.backgroundColor = [NSColor clearColor];
  s_panel.hasShadow = NO;
  s_panel.ignoresMouseEvents = NO;
  s_panel.releasedWhenClosed = NO;
  s_panel.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorTransient;

  s_view = [[DFDragView alloc] initWithFrame:NSMakeRect(0, 0, size, size)];
  s_view.writeQueue = [[NSOperationQueue alloc] init];
  s_view.writeQueue.qualityOfService = NSQualityOfServiceUserInitiated;
  s_panel.contentView = s_view;
}

void begin(NSDictionary *msg)
{
  auto session = std::make_shared<Session>();
  session->transferId = [msg[@"id"] unsignedIntValue];
  session->local = [msg[@"local"] boolValue];
  for (NSDictionary *item in msg[@"items"]) {
    session->items.push_back(
        {item[@"name"], item[@"path"], [item[@"isDir"] boolValue], [item[@"size"] unsignedLongLongValue],
         std::max(1u, [item[@"count"] unsignedIntValue])}
    );
  }
  session->ready.assign(session->items.size(), false);
  session->bytes.assign(session->items.size(), 0);
  session->progress.assign(session->items.size(), nil);
  session->placeholder.assign(session->items.size(), false);
  session->settled.assign(session->items.size(), false);
  session->delivered.assign(session->items.size(), false);
  const double x = [msg[@"x"] doubleValue];
  const double y = [msg[@"y"] doubleValue];

  // earlier drops keep receiving; the core aborts a drag it replaces
  addSession(session);

  dispatch_async(dispatch_get_main_queue(), ^{
    ensurePanel();
    s_view.session = session;

    // global (top-left origin) -> Cocoa (bottom-left origin of the main screen)
    const CGFloat mainHeight = NSScreen.screens.firstObject.frame.size.height;
    const NSSize size = s_panel.frame.size;
    [s_panel setFrameOrigin:NSMakePoint(x - size.width / 2, mainHeight - y - size.height / 2)];
    [s_panel orderFrontRegardless];
    startFollowingCursor();

    // give the window server a moment to put the panel on screen
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 80 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      emit(@{@"evt" : @"ready", @"id" : @(session->transferId)});
    });
  });
}

void pressAt(NSDictionary *msg)
{
  auto session = findSession([msg[@"id"] unsignedIntValue]);
  if (!session) {
    return;
  }
  const double x = [msg[@"x"] doubleValue];
  const double y = [msg[@"y"] doubleValue];
  dispatch_async(dispatch_get_main_queue(), ^{
    // stop following: the press must find the panel exactly where it is aimed
    [s_followTimer invalidate];
    s_followTimer = nil;
    const CGFloat mainHeight = NSScreen.screens.firstObject.frame.size.height;
    const NSSize size = s_panel.frame.size;
    [s_panel setFrameOrigin:NSMakePoint(x - size.width / 2, mainHeight - y - size.height / 2)];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      emit(@{@"evt" : @"placed", @"id" : @(session->transferId)});
    });
    // The core presses right after "placed". If that press never reaches the
    // panel (it landed elsewhere, or was swallowed), nothing else would take
    // the panel down: it would stay on screen as a faint floating square.
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, kPressTimeout), dispatch_get_main_queue(), ^{
      if (s_view.session != session || session->dragStarted) {
        return;
      }
      [s_panel orderOut:nil];
      s_view.session = nullptr;
      emitLog(@"warn", @"file drag: the press never reached the drag window, giving up");
      emit(@{@"evt" : @"ended", @"id" : @(session->transferId), @"accepted" : @NO});
      removeSession(session->transferId);
    });
  });
}

void itemInfo(NSDictionary *msg)
{
  if (auto session = findSession([msg[@"id"] unsignedIntValue])) {
    const size_t index = [msg[@"index"] unsignedLongValue];
    std::scoped_lock lock(session->mutex);
    if (index < session->items.size()) {
      session->items[index].size = [msg[@"size"] unsignedLongLongValue];
      session->items[index].count = [msg[@"count"] unsignedIntValue];
      if (session->progress[index] != nil)
        session->progress[index].totalUnitCount =
            static_cast<int64_t>(std::max<uint64_t>(session->items[index].size, 1));
    }
  }
  refreshCopyWindowSoon();
}

void itemProgress(NSDictionary *msg)
{
  if (auto session = findSession([msg[@"id"] unsignedIntValue])) {
    const size_t index = [msg[@"index"] unsignedLongValue];
    std::scoped_lock lock(session->mutex);
    if (index < session->bytes.size()) {
      session->bytes[index] = [msg[@"bytes"] unsignedLongLongValue];
      if (session->progress[index] != nil) {
        session->progress[index].completedUnitCount = static_cast<int64_t>(session->bytes[index]);
      }
    }
  }
  refreshCopyWindowSoon();
}

void itemReady(NSDictionary *msg)
{
  if (auto session = findSession([msg[@"id"] unsignedIntValue])) {
    const size_t index = [msg[@"index"] unsignedLongValue];
    std::scoped_lock lock(session->mutex);
    if (index < session->ready.size()) {
      session->ready[index] = true;
    }
    session->changed.notify_all();
  }
}

void abortSession(NSDictionary *msg)
{
  auto session = findSession([msg[@"id"] unsignedIntValue]);
  if (!session) {
    return;
  }
  {
    std::scoped_lock lock(session->mutex);
    session->failed = true;
    session->changed.notify_all();
  }
  removeSession(session->transferId);
  dispatch_async(dispatch_get_main_queue(), ^{
    if (s_view.session == session && !session->dragStarted) {
      [s_panel orderOut:nil];
      s_view.session = nullptr;
    }
  });
}

} // namespace

void readCommands()
{
  char *line = nullptr;
  size_t capacity = 0;
  while (getline(&line, &capacity, stdin) > 0) {
    @autoreleasepool {
      NSData *data = [NSData dataWithBytes:line length:strlen(line)];
      NSDictionary *msg = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
      if (![msg isKindOfClass:[NSDictionary class]]) {
        continue;
      }
      NSString *cmd = msg[@"cmd"];
      if ([cmd isEqualToString:@"begin"]) {
        begin(msg);
      } else if ([cmd isEqualToString:@"pressAt"]) {
        pressAt(msg);
      } else if ([cmd isEqualToString:@"itemInfo"]) {
        itemInfo(msg);
      } else if ([cmd isEqualToString:@"progress"]) {
        itemProgress(msg);
      } else if ([cmd isEqualToString:@"itemReady"]) {
        itemReady(msg);
      } else if ([cmd isEqualToString:@"abort"]) {
        abortSession(msg);
      }
    }
  }
  free(line);
  // stdin closed: deskflow-core went away.  not exit(): that would destroy what
  // the other threads are still using.
  _exit(0);
}

} // namespace draghelper

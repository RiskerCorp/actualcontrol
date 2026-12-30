/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#import "DragView.h"

#import "CopyWindow.h"
#import "FileItems.h"
#import "Messages.h"

#include <algorithm>

using namespace draghelper;

namespace {

// Promise writes wait at most this long for data still in transit.
constexpr auto kPromiseTimeout = std::chrono::minutes(30);

} // namespace

//! Identifies a promised item: its session (there can be several, the
//! files of earlier drops may still be arriving) and its index.
@interface DFItemRef : NSObject
@property(nonatomic) std::shared_ptr<Session> session;
@property(nonatomic) size_t index;
@end

@implementation DFItemRef
@end

@implementation DFDragView

- (BOOL)acceptsFirstMouse:(NSEvent *)event
{
  return YES;
}

- (void)drawRect:(NSRect)dirtyRect
{
  // Fully transparent pixels would let the click fall through to the app below.
  [[NSColor colorWithWhite:0.5 alpha:0.02] setFill];
  NSRectFill(dirtyRect);
}

- (void)mouseDown:(NSEvent *)event
{
  auto session = self.session;
  if (!session || session->dragStarted) {
    [self.window orderOut:nil];
    return;
  }

  NSPoint loc = [self convertPoint:event.locationInWindow fromView:nil];
  NSMutableArray<NSDraggingItem *> *dragItems = [NSMutableArray array];
  for (size_t i = 0; i < session->items.size(); ++i) {
    NSString *name = session->items[i].name;
    id<NSPasteboardWriting> writer = nil;
    NSImage *icon = nil;
    if (session->local) {
      writer = [NSURL fileURLWithPath:session->items[i].path isDirectory:session->items[i].isDirectory];
      icon = [[NSWorkspace sharedWorkspace] iconForFile:session->items[i].path];
    } else {
      UTType *type = typeOfItem(name, session->items[i].isDirectory);
      NSFilePromiseProvider *provider = [[NSFilePromiseProvider alloc] initWithFileType:type.identifier delegate:self];
      DFItemRef *ref = [[DFItemRef alloc] init];
      ref.session = session;
      ref.index = i;
      provider.userInfo = ref;
      writer = provider;
      icon = [[NSWorkspace sharedWorkspace] iconForContentType:type];
    }
    icon.size = NSMakeSize(64, 64);
    NSDraggingItem *dragItem = [[NSDraggingItem alloc] initWithPasteboardWriter:writer];
    CGFloat offset = static_cast<CGFloat>(i) * 6;
    [dragItem setDraggingFrame:NSMakeRect(loc.x - 32 + offset, loc.y - 32 - offset, 64, 64) contents:icon];
    [dragItems addObject:dragItem];
  }

  NSDraggingSession *dragSession = [self beginDraggingSessionWithItems:dragItems event:event source:self];
  dragSession.animatesToStartingPositionsOnCancelOrFail = NO;
  dragSession.draggingFormation = NSDraggingFormationPile;
  session->dragStarted = true;
  [self.window orderOut:nil];
  emitLog(
      @"debug", [NSString stringWithFormat:@"file drag: drag session started with %zu item(s)", session->items.size()]
  );
}

- (NSDragOperation)draggingSession:(NSDraggingSession *)s sourceOperationMaskForDraggingContext:(NSDraggingContext)c
{
  if (c != NSDraggingContextOutsideApplication) {
    return NSDragOperationNone;
  }
  // local files: let the drop target pick, as for a drag started in Finder
  auto session = self.session;
  return (session && session->local)
             ? (NSDragOperationCopy | NSDragOperationLink | NSDragOperationGeneric | NSDragOperationMove)
             : NSDragOperationCopy;
}

- (void)draggingSession:(NSDraggingSession *)s endedAtPoint:(NSPoint)p operation:(NSDragOperation)operation
{
  auto session = self.session;
  if (!session) {
    return;
  }
  emit(@{@"evt" : @"ended", @"id" : @(session->transferId), @"accepted" : @(operation != NSDragOperationNone)});
  if (operation == NSDragOperationNone || session->local) {
    removeSession(session->transferId);
  }
}

- (NSString *)filePromiseProvider:(NSFilePromiseProvider *)provider fileNameForType:(NSString *)fileType
{
  DFItemRef *ref = provider.userInfo;
  auto session = ref.session;
  const size_t i = ref.index;
  return (session && i < session->items.size()) ? session->items[i].name : @"file";
}

- (NSOperationQueue *)operationQueueForFilePromiseProvider:(NSFilePromiseProvider *)provider
{
  return self.writeQueue;
}

- (void)filePromiseProvider:(NSFilePromiseProvider *)provider
          writePromiseToURL:(NSURL *)url
          completionHandler:(void (^)(NSError *))completionHandler
{
  DFItemRef *ref = provider.userInfo;
  auto session = ref.session;
  const size_t i = ref.index;
  if (!session || i >= session->items.size()) {
    completionHandler([NSError errorWithDomain:NSCocoaErrorDomain code:NSFileWriteUnknownError userInfo:nil]);
    return;
  }

  Item item;
  {
    std::scoped_lock lock(session->mutex);
    item = session->items[i];
  }
  NSFileManager *fm = [NSFileManager defaultManager];

  // Not there yet: put a greyed-out placeholder at the destination, publish
  // its progress (bar and cancel button in Finder's icon views) and track it
  // in the copy window.
  NSProgress *progress = nil;
  bool needPlaceholder = false;
  {
    std::scoped_lock lock(session->mutex);
    needPlaceholder = !session->ready[i] && !session->failed;
  }
  if (needPlaceholder && createPlaceholder(url, item.isDirectory)) {
    std::unique_lock lock(session->mutex);
    session->placeholder[i] = true;
    if (session->destination == nil) {
      session->destination = [fm displayNameAtPath:url.URLByDeletingLastPathComponent.path];
    }
    {
      progress = [NSProgress progressWithTotalUnitCount:static_cast<int64_t>(std::max<uint64_t>(session->items[i].size, 1))];
      progress.kind = NSProgressKindFile;
      progress.fileOperationKind = NSProgressFileOperationKindReceiving;
      [progress setUserInfoObject:url forKey:NSProgressFileURLKey];
      progress.completedUnitCount = static_cast<int64_t>(session->bytes[i]);
      progress.cancellable = YES;
      const uint32_t transferId = session->transferId;
      progress.cancellationHandler = ^{
        emit(@{@"evt" : @"cancel", @"id" : @(transferId)});
      };
      session->progress[i] = progress;
    }
  }
  if (progress != nil) {
    [progress publish];
    dispatch_async(dispatch_get_main_queue(), ^{
      trackCopy(session);
    });
  }

  bool ok = false;
  {
    std::unique_lock lock(session->mutex);
    session->changed.wait_for(lock, kPromiseTimeout, [&] { return session->ready[i] || session->failed; });
    ok = session->ready[i] && !session->failed;
    session->progress[i] = nil;
  }
  if (progress != nil) {
    [progress unpublish];
  }

  NSError *error = nil;
  NSURL *src = [NSURL fileURLWithPath:item.path];
  if (ok && progress != nil) {
    // swap the placeholder (always a file) for the real item; across volumes, copy
    [fm removeItemAtURL:url error:nil];
    if (![fm moveItemAtURL:src toURL:url error:&error]) {
      error = nil;
      if (![fm copyItemAtURL:src toURL:url error:&error]) {
        ok = false;
      }
    }
  } else if (ok) {
    if (![fm moveItemAtURL:src toURL:url error:&error]) {
      error = nil;
      if (![fm copyItemAtURL:src toURL:url error:&error]) {
        ok = false;
      }
    }
  } else {
    if (progress != nil) {
      [fm removeItemAtURL:url error:nil];
    }
    error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSUserCancelledError userInfo:nil];
  }

  if (progress != nil) {
    {
      std::scoped_lock lock(session->mutex);
      session->settled[i] = true;
    }
    refreshCopyWindowSoon();
  }

  completionHandler(ok ? nil : error);
  emitLog(
      ok ? @"info" : @"warn",
      [NSString stringWithFormat:@"file drag: %@ \"%@\"", ok ? @"delivered" : @"failed to deliver", url.path]
  );
  emit(@{@"evt" : @"delivered", @"id" : @(session->transferId), @"index" : @(i), @"ok" : @(ok)});

  bool allDone = false;
  {
    std::scoped_lock lock(session->mutex);
    session->delivered.at(i) = true;
    allDone = std::all_of(session->delivered.begin(), session->delivered.end(), [](bool d) { return d; });
  }
  if (allDone) {
    removeSession(session->transferId);
  }
}

@end

/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#import "CopyWindow.h"

#import "FileItems.h"
#import "Messages.h"
#import "Texts.h"

#import <Cocoa/Cocoa.h>

#include <algorithm>
#include <cmath>

using namespace draghelper;

//! Finder-style progress bar. NSProgressIndicator draws grey in a window that is
//! not active, and this panel never activates, so the bar is drawn here.
@interface DFProgressBar : NSView
@property(nonatomic) double doubleValue; // 0...1
@end

@implementation DFProgressBar
- (void)setDoubleValue:(double)value
{
  _doubleValue = std::clamp(value, 0.0, 1.0);
  self.needsDisplay = YES;
}

- (void)drawRect:(NSRect)dirty
{
  constexpr CGFloat kThickness = 8;
  const NSRect track =
      NSMakeRect(0, std::round((NSHeight(self.bounds) - kThickness) / 2), NSWidth(self.bounds), kThickness);
  const CGFloat radius = kThickness / 2;
  [[NSColor.labelColor colorWithAlphaComponent:0.12] setFill];
  [[NSBezierPath bezierPathWithRoundedRect:track xRadius:radius yRadius:radius] fill];
  if (_doubleValue > 0) {
    NSRect fill = track;
    fill.size.width = std::max(NSWidth(track) * _doubleValue, kThickness);
    [NSColor.controlAccentColor setFill];
    [[NSBezierPath bezierPathWithRoundedRect:fill xRadius:radius yRadius:radius] fill];
  }
}
@end

@interface DFCopyActions : NSObject
- (void)cancel:(NSButton *)sender;
@end

@implementation DFCopyActions
- (void)cancel:(NSButton *)sender
{
  emit(@{@"evt" : @"cancel", @"id" : @(static_cast<uint32_t>(sender.tag))});
}
@end

namespace draghelper {

namespace {

// One row per transfer still arriving after its drop, stacked like Finder's
// copy window.
// Metrics measured from Finder's own copy window (points): 404 x 88 for one
// row, 32 pt icon, 11 pt text, 8 pt bar.
constexpr CGFloat kCopyWidth = 404;
constexpr CGFloat kCopyRowHeight = 60;
constexpr CGFloat kCopyTitlebar = 28;
constexpr double kCopyShowDelay = 0.5; // like Finder: no window for quick copies

struct CopyRow
{
  uint32_t transferId = 0;
  NSView *view = nil;
  NSImageView *icon = nil;
  NSTextField *title = nil;
  NSTextField *detail = nil;
  DFProgressBar *bar = nil;
  double rateBytes = 0;
  double rateTime = 0;
  double rate = 0; // bytes per second, smoothed
};

struct Tracked
{
  std::weak_ptr<Session> session;
  CFAbsoluteTime since = 0;
};

NSPanel *s_copyPanel = nil;
DFCopyActions *s_copyActions = nil;
std::vector<CopyRow> s_copyRows;
std::vector<Tracked> s_copyTracked;

NSTextField *makeLabel(NSRect frame, NSFont *font, NSColor *color)
{
  NSTextField *label = [NSTextField labelWithString:@""];
  label.frame = frame;
  label.font = font;
  label.textColor = color;
  label.lineBreakMode = NSLineBreakByTruncatingMiddle;
  return label;
}

void ensureCopyWindow()
{
  if (s_copyPanel != nil) {
    return;
  }
  s_copyPanel = [[NSPanel alloc]
      initWithContentRect:NSMakeRect(0, 0, kCopyWidth, kCopyTitlebar + kCopyRowHeight)
                styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable |
                          NSWindowStyleMaskNonactivatingPanel | NSWindowStyleMaskFullSizeContentView
                  backing:NSBackingStoreBuffered
                    defer:NO];
  s_copyPanel.titlebarAppearsTransparent = YES;
  s_copyPanel.titleVisibility = NSWindowTitleHidden;
  s_copyPanel.movableByWindowBackground = YES;
  s_copyPanel.hidesOnDeactivate = NO;
  s_copyPanel.releasedWhenClosed = NO;
  s_copyPanel.becomesKeyOnlyIfNeeded = YES;
  [s_copyPanel standardWindowButton:NSWindowZoomButton].enabled = NO;
  s_copyActions = [[DFCopyActions alloc] init];
}

CopyRow makeRow(uint32_t transferId)
{
  CopyRow row;
  row.transferId = transferId;
  row.view = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, kCopyWidth, kCopyRowHeight)];

  row.icon = [NSImageView imageViewWithImage:[[NSWorkspace sharedWorkspace] iconForContentType:UTTypeFolder]];
  row.icon.frame = NSMakeRect(18, 16, 32, 32);
  row.icon.imageScaling = NSImageScaleProportionallyUpOrDown;
  [row.view addSubview:row.icon];

  row.title = makeLabel(
      NSMakeRect(62, 40, 330, 14), [NSFont systemFontOfSize:11], NSColor.labelColor
  );
  [row.view addSubview:row.title];

  row.bar = [[DFProgressBar alloc] initWithFrame:NSMakeRect(62, 27, 309, 10)];
  [row.view addSubview:row.bar];

  NSButton *cancel = [NSButton buttonWithImage:[NSImage imageNamed:NSImageNameStopProgressFreestandingTemplate]
                                        target:s_copyActions
                                        action:@selector(cancel:)];
  cancel.bordered = NO;
  cancel.imageScaling = NSImageScaleProportionallyUpOrDown;
  cancel.frame = NSMakeRect(379, 25, 14, 14);
  cancel.tag = transferId;
  cancel.toolTip = localized(@"stop");
  [row.view addSubview:cancel];

  row.detail = makeLabel(NSMakeRect(62, 9, 330, 14), [NSFont systemFontOfSize:11], NSColor.secondaryLabelColor);
  [row.view addSubview:row.detail];
  return row;
}

struct CopyTotals
{
  uint64_t total = 0;
  uint64_t done = 0;
  uint32_t count = 0;
  size_t items = 0;
  bool pending = false;
  NSString *singleName = nil;
  bool singleIsDirectory = false;
  NSString *destination = @"";
};

CopyTotals totalsOf(Session &session)
{
  CopyTotals t;
  std::scoped_lock lock(session.mutex);
  for (size_t i = 0; i < session.items.size(); ++i) {
    if (!session.placeholder[i]) {
      continue;
    }
    ++t.items;
    t.total += session.items[i].size;
    t.done += session.settled[i] ? session.items[i].size : std::min(session.bytes[i], session.items[i].size);
    t.count += session.items[i].count;
    t.pending = t.pending || !session.settled[i];
    t.singleName = session.items[i].name;
    t.singleIsDirectory = session.items[i].isDirectory;
  }
  t.destination = session.destination ?: @"";
  return t;
}

void updateRow(CopyRow &row, const CopyTotals &t)
{
  if (t.count == 1 && t.items == 1) {
    row.title.stringValue = [NSString stringWithFormat:localized(@"copyOne"), t.singleName, t.destination];
  } else {
    row.title.stringValue = [NSString stringWithFormat:localized(@"copyMany"), formatCount(t.count), t.destination];
  }
  row.icon.image = [[NSWorkspace sharedWorkspace]
      iconForContentType:t.items == 1 ? typeOfItem(t.singleName, t.singleIsDirectory) : UTTypeFolder];
  row.bar.doubleValue = t.total > 0 ? static_cast<double>(t.done) / static_cast<double>(t.total) : 0;

  const double now = CFAbsoluteTimeGetCurrent();
  if (row.rateTime == 0) {
    row.rateTime = now;
    row.rateBytes = static_cast<double>(t.done);
  } else if (now - row.rateTime >= 0.25) {
    const double instant = (static_cast<double>(t.done) - row.rateBytes) / (now - row.rateTime);
    row.rate = row.rate == 0 ? instant : 0.7 * row.rate + 0.3 * instant;
    row.rateTime = now;
    row.rateBytes = static_cast<double>(t.done);
  }

  NSString *sizes = [NSString stringWithFormat:localized(@"progress"), formatBytes(t.done), formatBytes(t.total)];
  NSString *remaining = localized(@"estimating");
  if (row.rate > 0) {
    remaining = formatRemaining(static_cast<double>(t.total - t.done) / row.rate);
  }
  row.detail.stringValue = [NSString stringWithFormat:@"%@ – %@", sizes, remaining];
}

void refreshCopyWindow()
{
  // transfers still arriving after their drop, oldest first
  const CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
  std::vector<std::pair<uint32_t, CopyTotals>> active;
  std::erase_if(s_copyTracked, [](const Tracked &t) { return t.session.expired(); });
  for (auto &tracked : s_copyTracked) {
    auto session = tracked.session.lock();
    const CopyTotals totals = totalsOf(*session);
    if (totals.pending && now - tracked.since >= kCopyShowDelay) {
      active.emplace_back(session->transferId, totals);
    }
  }
  std::erase_if(s_copyTracked, [](const Tracked &t) {
    auto session = t.session.lock();
    return !session || !totalsOf(*session).pending;
  });

  if (active.empty()) {
    for (auto &row : s_copyRows) {
      [row.view removeFromSuperview];
    }
    s_copyRows.clear();
    [s_copyPanel orderOut:nil];
    return;
  }

  ensureCopyWindow();
  std::vector<CopyRow> rows;
  for (const auto &[id, totals] : active) {
    auto it =
        std::find_if(s_copyRows.begin(), s_copyRows.end(), [id = id](const CopyRow &r) { return r.transferId == id; });
    rows.push_back(it != s_copyRows.end() ? *it : makeRow(id));
  }
  for (auto &old : s_copyRows) {
    if (std::none_of(rows.begin(), rows.end(), [&](const CopyRow &r) { return r.transferId == old.transferId; })) {
      [old.view removeFromSuperview];
    }
  }
  s_copyRows = std::move(rows);

  // resize keeping the top edge, rows stacked from the top
  const CGFloat height = kCopyTitlebar + kCopyRowHeight * static_cast<CGFloat>(s_copyRows.size());
  const bool wasVisible = s_copyPanel.visible;
  NSRect frame = [s_copyPanel frameRectForContentRect:NSMakeRect(0, 0, kCopyWidth, height)];
  if (wasVisible) {
    frame.origin = NSMakePoint(s_copyPanel.frame.origin.x, NSMaxY(s_copyPanel.frame) - frame.size.height);
  } else {
    const NSRect screen = NSScreen.mainScreen.visibleFrame;
    frame.origin = NSMakePoint(NSMidX(screen) - frame.size.width / 2, NSMaxY(screen) - frame.size.height - 120);
  }
  [s_copyPanel setFrame:frame display:YES];
  NSView *content = s_copyPanel.contentView;
  for (size_t i = 0; i < s_copyRows.size(); ++i) {
    auto &row = s_copyRows[i];
    const CGFloat y = height - kCopyTitlebar - kCopyRowHeight * static_cast<CGFloat>(i + 1);
    row.view.frame = NSMakeRect(0, y, kCopyWidth, kCopyRowHeight);
    if (row.view.superview != content) {
      [content addSubview:row.view];
    }
    updateRow(row, active[i].second);
  }
  if (!wasVisible) {
    [s_copyPanel orderFrontRegardless];
  }
}

} // namespace

void trackCopy(const std::shared_ptr<Session> &session)
{
  const bool known = std::any_of(s_copyTracked.begin(), s_copyTracked.end(), [&](const Tracked &t) {
    return t.session.lock() == session;
  });
  if (!known) {
    s_copyTracked.push_back({session, CFAbsoluteTimeGetCurrent()});
  }
  dispatch_after(
      dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(kCopyShowDelay * NSEC_PER_SEC) + 20 * NSEC_PER_MSEC),
      dispatch_get_main_queue(),
      ^{
        refreshCopyWindow();
      }
  );
}

void refreshCopyWindowSoon()
{
  dispatch_async(dispatch_get_main_queue(), ^{
    refreshCopyWindow();
  });
}

} // namespace draghelper

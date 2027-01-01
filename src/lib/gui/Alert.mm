/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "Alert.h"

#import <AppKit/AppKit.h>

namespace actualcontrol {

AlertAnswer showAlert(const Alert &alert)
{
  @autoreleasepool {
    NSAlert *box = [[NSAlert alloc] init];
    box.messageText = @(alert.title.c_str());
    box.informativeText = @(alert.text.c_str());
    for (const auto &button : alert.buttons)
      [box addButtonWithTitle:@(button.c_str())];
    if (alert.buttons.size() > 1)
      box.buttons.lastObject.keyEquivalent = @"\e";
    if (!alert.checkbox.empty()) {
      box.showsSuppressionButton = YES;
      box.suppressionButton.title = @(alert.checkbox.c_str());
    }

    // a menu bar app is not in front by itself. it stays a menu bar app: a
    // regular one would get an icon in the Dock
    [NSApplication.sharedApplication activateIgnoringOtherApps:YES];
    const auto response = [box runModal];
    AlertAnswer answer;
    // stopped from outside, as when the app quits: as if refused
    answer.button = alert.buttons.empty() ? 0 : alert.buttons.size() - 1;
    if (response >= NSAlertFirstButtonReturn)
      answer.button = static_cast<std::size_t>(response - NSAlertFirstButtonReturn);
    answer.isChecked = !alert.checkbox.empty() && box.suppressionButton.state == NSControlStateValueOn;
    return answer;
  }
}

void showAlertLater(Alert alert, std::function<void(const AlertAnswer &)> answered)
{
  // by value: a block keeps a reference as it is, to what is gone by then
  dispatch_async(dispatch_get_main_queue(), ^{
    answered(showAlert(alert));
  });
}

} // namespace actualcontrol

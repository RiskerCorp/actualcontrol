/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#import "FileItems.h"

#import <Cocoa/Cocoa.h>

#include <sys/xattr.h>

namespace draghelper {

namespace {

// Finder greys out files whose type/creator is 'brok'/'MACS' (its own marker
// for copies in progress). Folders ignore it, so a pending folder is shown as
// a marked empty file with the folder icon until the real folder replaces it.
void markBusy(NSURL *url)
{
  uint8_t info[32] = {'b', 'r', 'o', 'k', 'M', 'A', 'C', 'S'};
  setxattr(url.fileSystemRepresentation, "com.apple.FinderInfo", info, sizeof(info), 0, 0);
}

} // namespace

UTType *typeOfItem(NSString *name, bool isDirectory)
{
  UTType *type = [UTType typeWithFilenameExtension:name.pathExtension];
  if (isDirectory) {
    return (type != nil && [type conformsToType:UTTypePackage]) ? type : UTTypeFolder;
  }
  return type ?: UTTypeData;
}

bool createPlaceholder(NSURL *url, bool isDirectory)
{
  if (![[NSFileManager defaultManager] createFileAtPath:url.path contents:nil attributes:nil]) {
    return false;
  }
  markBusy(url);
  if (isDirectory) {
    dispatch_sync(dispatch_get_main_queue(), ^{
      [[NSWorkspace sharedWorkspace]
          setIcon:[[NSWorkspace sharedWorkspace] iconForContentType:typeOfItem(url.lastPathComponent, true)]
          forFile:url.path
          options:0];
    });
  }
  return true;
}

} // namespace draghelper

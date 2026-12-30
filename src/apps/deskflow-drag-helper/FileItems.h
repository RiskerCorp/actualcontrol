/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

namespace draghelper {

// The type a dragged item is announced and shown as. Folders whose extension
// names a package type (.app, .bundle, .pkg, ...) keep that type, so they
// drag and land as the package, not as a plain folder.
UTType *typeOfItem(NSString *name, bool isDirectory);

//! Put a greyed-out file at the destination until the real item arrives.
bool createPlaceholder(NSURL *url, bool isDirectory);

} // namespace draghelper

// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import AppKit
import ImageIO
import UniformTypeIdentifiers

/// The wallpaper of a Mac, as small as the panel shows it
struct Wallpaper: Equatable, Sendable {
    /// JPEG, to send to another Mac
    let data: Data
    let image: CGImage

    /// In pixels
    private static let longestSide = 480

    /// Nil if `data` is no picture
    init?(data: Data) {
        guard let source = CGImageSourceCreateWithData(data as CFData, nil),
              let image = Self.smallImage(of: source, at: 0) else { return nil }
        self.data = data
        self.image = image
    }

    /// Nil if there is no picture in the file at `url`
    init?(url: URL, isDark: Bool) {
        guard let source = CGImageSourceCreateWithURL(url as CFURL, nil),
              let image = Self.smallImage(of: source, at: Self.version(in: source, isDark: isDark)) else { return nil }
        let data = NSMutableData(), type = UTType.jpeg.identifier as CFString
        guard let jpeg = CGImageDestinationCreateWithData(data, type, 1, nil) else { return nil }
        CGImageDestinationAddImage(jpeg, image, [kCGImageDestinationLossyCompressionQuality: 0.7] as CFDictionary)
        guard CGImageDestinationFinalize(jpeg) else { return nil }
        self.data = data as Data
        self.image = image
    }

    /// The one behind the windows of this Mac now, on the display with the menu
    /// bar. Nil if macOS doesn't tell, or would ask the user first.
    @MainActor
    static func ofThisMac() async -> Wallpaper? {
        guard let screen = NSScreen.screens.first, let url = NSWorkspace.shared.desktopImageURL(for: screen),
              !needsPermission(url) else { return nil }
        let isDark = NSApplication.shared.effectiveAppearance.bestMatch(from: [.aqua, .darkAqua]) == .darkAqua
        // the file may be large
        return await Task.detached { Wallpaper(url: url, isDark: isDark) }.value
    }

    /// macOS asks the user before an app reads in these places. A wallpaper is not
    /// worth a question, least of all on a Mac without a mouse.
    static func needsPermission(_ url: URL) -> Bool {
        let path = url.resolvingSymlinksInPath().path
        let home = FileManager.default.homeDirectoryForCurrentUser.resolvingSymlinksInPath().path
        let places = ["/Volumes"] + [
            "Desktop", "Documents", "Downloads", "Library/CloudStorage", "Library/Containers",
            "Library/Group Containers", "Library/Mobile Documents",
        ].map { "\(home)/\($0)" }
        return path.contains(".photoslibrary/") || places.contains { path.hasPrefix($0 + "/") }
    }

    static func == (one: Wallpaper, other: Wallpaper) -> Bool {
        one.data == other.data
    }

    private static func smallImage(of source: CGImageSource, at index: Int) -> CGImage? {
        CGImageSourceCreateThumbnailAtIndex(source, index, [
            kCGImageSourceCreateThumbnailFromImageAlways: true,
            kCGImageSourceCreateThumbnailWithTransform: true,
            kCGImageSourceThumbnailMaxPixelSize: longestSide,
        ] as CFDictionary)
    }

    /// Many wallpapers of macOS have a light and a dark version in one file, with
    /// a property list that tells which image is which
    private static func version(in source: CGImageSource, isDark: Bool) -> Int {
        guard let metadata = CGImageSourceCopyMetadataAtIndex(source, 0, nil) else { return 0 }
        // by appearance, by the height of the sun, by the time
        for name in ["apr", "solar", "h24"] {
            guard let text = CGImageMetadataCopyStringValueWithPath(metadata, nil, "apple_desktop:\(name)" as CFString),
                  let data = Data(base64Encoded: text as String),
                  let list = try? PropertyListSerialization.propertyList(from: data, format: nil) as? [String: Any],
                  let versions = (name == "apr" ? list : list["ap"]) as? [String: Any],
                  let index = versions[isDark ? "d" : "l"] as? Int,
                  (0..<CGImageSourceGetCount(source)).contains(index) else { continue }
            return index
        }
        return 0
    }
}

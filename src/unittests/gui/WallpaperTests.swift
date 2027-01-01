// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

@testable import ActualControlApp
import CoreGraphics
import Foundation
import ImageIO
import UniformTypeIdentifiers

/// Large, and noisy enough to stay longer than any other message as JPEG
private func picture(gray: UInt8) -> CGImage {
    let side = 1000
    let pixels = (0..<side * side * 4).map { _ in gray + UInt8.random(in: 0..<50) }
    return CGImage(
        width: side, height: side, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: side * 4,
        space: CGColorSpaceCreateDeviceRGB(),
        bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipLast.rawValue),
        provider: CGDataProvider(data: Data(pixels) as CFData)!,
        decode: nil, shouldInterpolate: false, intent: .defaultIntent
    )!
}

/// As macOS has them: a light version, a dark one, and which is which. Not HEIC,
/// which a virtual machine may not be able to write.
private func wallpaperFile(_ name: String, _ tag: String, _ versions: [String: Any]) throws -> URL {
    let url = testFolder.appendingPathComponent(name + ".tiff")
    let file = CGImageDestinationCreateWithURL(url as CFURL, UTType.tiff.identifier as CFString, 2, nil)!
    let list = try PropertyListSerialization.data(fromPropertyList: versions, format: .binary, options: 0)
    let metadata = CGImageMetadataCreateMutable()
    let space = "http://ns.apple.com/namespace/1.0/" as CFString
    CGImageMetadataRegisterNamespaceForPrefix(metadata, space, "apple_desktop" as CFString, nil)
    let text = list.base64EncodedString() as CFString
    CGImageMetadataSetValueWithPath(metadata, nil, "apple_desktop:\(tag)" as CFString, text)
    CGImageDestinationAddImageAndMetadata(file, picture(gray: 200), metadata, nil)
    CGImageDestinationAddImage(file, picture(gray: 0), nil)
    guard CGImageDestinationFinalize(file) else { throw CocoaError(.fileWriteUnknown) }
    return url
}

/// Mean brightness, 0 to 255
private func brightness(_ wallpaper: Wallpaper?) -> Int? {
    guard let wallpaper else { return nil }
    var pixel: [UInt8] = [0]
    let context = CGContext(
        data: &pixel, width: 1, height: 1, bitsPerComponent: 8, bytesPerRow: 1,
        space: CGColorSpaceCreateDeviceGray(), bitmapInfo: 0
    )
    context?.interpolationQuality = .high
    context?.draw(wallpaper.image, in: CGRect(x: 0, y: 0, width: 1, height: 1))
    return Int(pixel[0])
}

@MainActor
func wallpaperTests() async {
    guard let here = try? identity("server"), let there = try? identity("client") else {
        return Test.fail("no certificates")
    }

    await Test("the light and the dark version") {
        let lists: [String: [String: Any]] = ["apr": ["l": 0, "d": 1], "solar": ["ap": ["l": 0, "d": 1]]]
        for (tag, versions) in lists {
            let url = try wallpaperFile(tag, tag, versions)
            let light = Wallpaper(url: url, isDark: false), dark = Wallpaper(url: url, isDark: true)
            expect((brightness(light) ?? 0) > 180, true)
            expect((brightness(dark) ?? 255) < 80, true)
            // small enough to send
            expect(light.map { max($0.image.width, $0.image.height) }, 480)
        }
        // a list that is wrong
        let wrong = try wallpaperFile("wrong", "apr", ["l": 7, "d": 7])
        expect((brightness(Wallpaper(url: wrong, isDark: true)) ?? 0) > 180, true)
    }

    await Test("folders macOS asks about") {
        let home = FileManager.default.homeDirectoryForCurrentUser
        for path in ["Downloads/a.jpg", "Desktop/a.jpg", "Pictures/Photos Library.photoslibrary/originals/a.heic"] {
            expect(Wallpaper.needsPermission(home.appendingPathComponent(path)), true)
        }
        expect(Wallpaper.needsPermission(URL(fileURLWithPath: "/Volumes/Disk/a.jpg")), true)
        expect(Wallpaper.needsPermission(home.appendingPathComponent("Pictures/a.jpg")), false)
        expect(Wallpaper.needsPermission(URL(fileURLWithPath: "/System/Library/Desktop Pictures/a.heic")), false)
    }

    await Test("the wallpaper of another Mac") {
        let sent = Wallpaper(url: try wallpaperFile("sent", "apr", ["l": 0, "d": 1]), isDark: false)!
        expect(sent.data.count > 4096, true) // longer than the other messages may be
        let listener = RemoteListener()
        listener.wallpaper = { $0 == here.digest ? sent.data : nil }
        listener.start(port: 0, identity: there)
        try await until("it listens") { listener.port != nil }

        /// What `asking` gets from a computer it trusts, or not
        @MainActor
        func get(as asking: TlsIdentity, trusts: Data) async throws -> Wallpaper? {
            var answers: [Wallpaper?] = []
            let request = WallpaperRequest(
                "127.0.0.1", port: listener.port!, identity: asking,
                isTrusted: { $0 == trusts }, onEnd: { answers.append($0) }
            )
            try await until("it ends") { !answers.isEmpty }
            withExtendedLifetime(request) {}
            return answers[0]
        }
        expect(try await get(as: here, trusts: there.digest) == sent, true)
        // a server the client doesn't know
        expect(try await get(as: there, trusts: there.digest) == nil, true)
        // a client the server doesn't know
        expect(try await get(as: here, trusts: here.digest) == nil, true)
    }

    await Test("a computer that is not trusted sees no wallpaper") {
        expect(await AppController().wallpaper(for: here.digest), nil)
    }
}

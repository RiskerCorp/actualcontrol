// SPDX-FileCopyrightText: (C) 2026 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.

import SwiftUI

/// Types the code another Mac shows on its screen; sent with its last digit
struct CodeEntry: View {
    /// The Mac that shows the code
    let name: String
    let wrongCodes: Int
    let onEnter: (String) -> Void
    let onCancel: () -> Void

    static let length = 4

    @State private var code = ""
    @FocusState private var isFocused: Bool

    var body: some View {
        HStack(spacing: 8) {
            VStack(alignment: .leading, spacing: 2) {
                Text("Type the code shown on \(name)")
                    .fixedSize(horizontal: false, vertical: true)
                if wrongCodes > 0 {
                    Text("That code is wrong. Try again.")
                        .font(.caption)
                        .foregroundStyle(.red)
                }
            }
            Spacer(minLength: 8)
            TextField("Code", text: $code)
                .textFieldStyle(.roundedBorder)
                .font(.title3.monospacedDigit())
                .multilineTextAlignment(.center)
                .frame(width: 76)
                .focused($isFocused)
                .onChange(of: code) { _, typed in
                    enter(typed)
                }
            Button("Cancel", action: onCancel)
        }
        .font(.callout)
        .padding(.bottom, 10)
        .onAppear {
            isFocused = true
        }
    }

    private func enter(_ typed: String) {
        let digits = String(typed.filter { $0.isASCII && $0.isNumber }.prefix(Self.length))
        if digits != typed {
            code = digits // comes back here with only the digits
        } else if digits.count == Self.length {
            onEnter(digits)
        }
    }
}

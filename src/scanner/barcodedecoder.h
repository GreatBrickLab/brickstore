// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QImage>
#include <QString>

namespace Scanner {

// Zero-dependency 1D barcode decoder for drawer labels: Code 128 (subsets A/B/C, mod-103
// checksum enforced) and Code 39 (optional mod-43 checksum verified when present).
// Scans many horizontal lines, and falls back to vertical lines for labels rotated ~90/270
// degrees, then takes a majority vote across all checksum-valid reads.
class BarcodeDecoder
{
public:
    struct Result {
        QString text;
        QString format; // "Code 128" or "Code 39"
        int votes = 0;
        bool isValid() const { return !text.isEmpty(); }
    };

    static Result decode(const QImage &image);

    // Test/helper: renders a Code 128 (subset B, or C for all-digit input) barcode.
    static QImage renderCode128(const QString &text, int moduleWidth = 3, int height = 90, int quietModules = 12);
};

} // namespace Scanner

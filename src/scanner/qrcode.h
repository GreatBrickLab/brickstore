// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QImage>
#include <QString>


namespace Scanner {

// Minimal QR Code encoder (byte mode, error correction level M, versions 1-10), used to show the
// phone camera session URL as a QR code. Returns a null QImage if the text does not fit.
// The image is square, 'size' pixels wide, scaled with nearest-neighbor from whole modules and
// surrounded by the standard 4 module quiet zone.
QImage qrCodeImage(const QString &text, int size);

} // namespace Scanner

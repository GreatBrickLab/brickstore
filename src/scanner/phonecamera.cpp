// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QBuffer>
#include <QHostAddress>
#include <QHttpServer>
#include <QHttpServerRequest>
#include <QHttpServerResponse>
#include <QImageReader>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslServer>
#include <QSslSocket>
#include <QTcpServer>
#include <QtEndian>

#include <array>
#include <memory>

#if defined(Q_OS_WIN)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#  include <wincrypt.h>
#elif defined(BS_PHONE_CAMERA_OPENSSL)
#  include <openssl/asn1.h>
#  include <openssl/bio.h>
#  include <openssl/evp.h>
#  include <openssl/pem.h>
#  include <openssl/rsa.h>
#  include <openssl/x509.h>
#  include <openssl/x509v3.h>
#endif

#include "phonecamera.h"
#include <QJsonDocument>
#include <QJsonObject>

#include "barcodedecoder.h"
#include "qrcode.h"

using namespace Qt::StringLiterals;


namespace Scanner {

namespace {

constexpr qsizetype MaxUploadBytes = 15 * 1024 * 1024;
constexpr int MaxImagePixels = 80 * 1000 * 1000; // reject decompression bombs

QString makeToken()
{
    std::array<quint32, 4> words { };
    QRandomGenerator::system()->fillRange(words.data(), words.size());
    return QString::fromLatin1(QByteArray(reinterpret_cast<const char *>(words.data()),
                                          qsizetype(words.size() * sizeof(quint32))).toHex());
}

// Picks the IPv4 address a phone on the same network is most likely able to reach.
QHostAddress lanAddress()
{
    QHostAddress best;
    int bestScore = -1;

    const auto interfaces = QNetworkInterface::allInterfaces();
    for (const auto &iface : interfaces) {
        const auto flags = iface.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning)
            || flags.testFlag(QNetworkInterface::IsLoopBack)) {
            continue;
        }
        const auto entries = iface.addressEntries();
        for (const auto &entry : entries) {
            const QHostAddress addr = entry.ip();
            if ((addr.protocol() != QAbstractSocket::IPv4Protocol) || addr.isLoopback()
                || addr.isLinkLocal()) {
                continue;
            }
            int score = addr.isPrivateUse() ? 2 : 1;
            if (flags.testFlag(QNetworkInterface::IsPointToPoint))
                score -= 1; // VPN tunnels etc.
            if (score > bestScore) {
                bestScore = score;
                best = addr;
            }
        }
    }
    return best.isNull() ? QHostAddress(QHostAddress::LocalHost) : best;
}

struct SelfSignedCert {
    QSslCertificate cert;
    QSslKey key;
    QHostAddress address;

    bool isValid() const { return !cert.isNull() && !key.isNull(); }
};

#if defined(Q_OS_WIN)

SelfSignedCert generateSelfSignedCert(const QHostAddress &addr)
{
    SelfSignedCert result;
    result.address = addr;

    const QString containerQStr = u"BrickStorePhoneCam_"_s + makeToken();
    const std::wstring containerName = containerQStr.toStdWString();

    HCRYPTPROV hProv = 0;
    if (!CryptAcquireContextW(&hProv, containerName.c_str(), MS_ENH_RSA_AES_PROV_W,
                              PROV_RSA_AES, CRYPT_NEWKEYSET)) {
        return result;
    }

    auto cleanupContainer = [&]() {
        if (hProv) {
            CryptReleaseContext(hProv, 0);
            hProv = 0;
        }
        HCRYPTPROV hDel = 0;
        CryptAcquireContextW(&hDel, containerName.c_str(), MS_ENH_RSA_AES_PROV_W,
                             PROV_RSA_AES, CRYPT_DELETEKEYSET);
    };

    HCRYPTKEY hKey = 0;
    if (!CryptGenKey(hProv, AT_KEYEXCHANGE, (2048U << 16) | CRYPT_EXPORTABLE, &hKey)) {
        cleanupContainer();
        return result;
    }

    CERT_NAME_BLOB subject { };
    const wchar_t *subjectStr = L"CN=BrickStore Phone Camera";
    if (!CertStrToNameW(X509_ASN_ENCODING, subjectStr, CERT_X500_NAME_STR,
                        nullptr, nullptr, &subject.cbData, nullptr)) {
        CryptDestroyKey(hKey);
        cleanupContainer();
        return result;
    }
    QByteArray subjectBuf(qsizetype(subject.cbData), Qt::Uninitialized);
    subject.pbData = reinterpret_cast<BYTE *>(subjectBuf.data());
    if (!CertStrToNameW(X509_ASN_ENCODING, subjectStr, CERT_X500_NAME_STR,
                        nullptr, subject.pbData, &subject.cbData, nullptr)) {
        CryptDestroyKey(hKey);
        cleanupContainer();
        return result;
    }

    // Build Subject Alternative Name (IPv4 LAN IP + 127.0.0.1)
    std::array<quint32, 2> ipBytes { };
    std::array<CERT_ALT_NAME_ENTRY, 2> sanEntries { };
    DWORD sanCount = 0;
    bool okIpv4 = false;
    const quint32 lanIpv4 = addr.toIPv4Address(&okIpv4);
    if (okIpv4) {
        ipBytes[sanCount] = qToBigEndian(lanIpv4);
        sanEntries[sanCount].dwAltNameChoice = CERT_ALT_NAME_IP_ADDRESS;
        sanEntries[sanCount].IPAddress.cbData = 4;
        sanEntries[sanCount].IPAddress.pbData = reinterpret_cast<BYTE *>(&ipBytes[sanCount]);
        ++sanCount;
    }
    const quint32 loopbackIpv4 = QHostAddress(QHostAddress::LocalHost).toIPv4Address();
    if (!okIpv4 || (lanIpv4 != loopbackIpv4)) {
        ipBytes[sanCount] = qToBigEndian(loopbackIpv4);
        sanEntries[sanCount].dwAltNameChoice = CERT_ALT_NAME_IP_ADDRESS;
        sanEntries[sanCount].IPAddress.cbData = 4;
        sanEntries[sanCount].IPAddress.pbData = reinterpret_cast<BYTE *>(&ipBytes[sanCount]);
        ++sanCount;
    }

    CERT_ALT_NAME_INFO sanInfo { };
    sanInfo.cAltEntry = sanCount;
    sanInfo.rgAltEntry = sanEntries.data();

    BYTE *sanEncoded = nullptr;
    DWORD sanEncodedSize = 0;
    CryptEncodeObjectEx(X509_ASN_ENCODING, X509_ALTERNATE_NAME, &sanInfo,
                        CRYPT_ENCODE_ALLOC_FLAG, nullptr, &sanEncoded, &sanEncodedSize);

    // Extended Key Usage: serverAuth
    LPSTR serverAuthOid = const_cast<LPSTR>(szOID_PKIX_KP_SERVER_AUTH);
    CERT_ENHKEY_USAGE eku { };
    eku.cUsageIdentifier = 1;
    eku.rgpszUsageIdentifier = &serverAuthOid;

    BYTE *ekuEncoded = nullptr;
    DWORD ekuEncodedSize = 0;
    CryptEncodeObjectEx(X509_ASN_ENCODING, X509_ENHANCED_KEY_USAGE, &eku,
                        CRYPT_ENCODE_ALLOC_FLAG, nullptr, &ekuEncoded, &ekuEncodedSize);

    // Basic Constraints: CA=FALSE
    CERT_BASIC_CONSTRAINTS2_INFO bcInfo { };
    bcInfo.fCA = FALSE;

    BYTE *bcEncoded = nullptr;
    DWORD bcEncodedSize = 0;
    CryptEncodeObjectEx(X509_ASN_ENCODING, X509_BASIC_CONSTRAINTS2, &bcInfo,
                        CRYPT_ENCODE_ALLOC_FLAG, nullptr, &bcEncoded, &bcEncodedSize);

    std::array<CERT_EXTENSION, 3> extList { };
    DWORD extCount = 0;
    if (sanEncoded) {
        extList[extCount].pszObjId = const_cast<LPSTR>(szOID_SUBJECT_ALT_NAME2);
        extList[extCount].fCritical = FALSE;
        extList[extCount].Value.cbData = sanEncodedSize;
        extList[extCount].Value.pbData = sanEncoded;
        ++extCount;
    }
    if (ekuEncoded) {
        extList[extCount].pszObjId = const_cast<LPSTR>(szOID_ENHANCED_KEY_USAGE);
        extList[extCount].fCritical = FALSE;
        extList[extCount].Value.cbData = ekuEncodedSize;
        extList[extCount].Value.pbData = ekuEncoded;
        ++extCount;
    }
    if (bcEncoded) {
        extList[extCount].pszObjId = const_cast<LPSTR>(szOID_BASIC_CONSTRAINTS2);
        extList[extCount].fCritical = TRUE;
        extList[extCount].Value.cbData = bcEncodedSize;
        extList[extCount].Value.pbData = bcEncoded;
        ++extCount;
    }

    CERT_EXTENSIONS extensions { };
    extensions.cExtension = extCount;
    extensions.rgExtension = extList.data();

    // Validity: now - 1 day to now + 30 days
    SYSTEMTIME nowSys { };
    GetSystemTime(&nowSys);
    FILETIME nowFt { };
    SystemTimeToFileTime(&nowSys, &nowFt);
    ULARGE_INTEGER nowUli { };
    nowUli.LowPart = nowFt.dwLowDateTime;
    nowUli.HighPart = nowFt.dwHighDateTime;

    constexpr ULONGLONG ticksPerDay = 86400ULL * 10000000ULL;
    ULARGE_INTEGER startUli { };
    startUli.QuadPart = (nowUli.QuadPart > ticksPerDay) ? (nowUli.QuadPart - ticksPerDay) : nowUli.QuadPart;
    ULARGE_INTEGER endUli { };
    endUli.QuadPart = nowUli.QuadPart + (30ULL * ticksPerDay);

    FILETIME startFt { startUli.LowPart, startUli.HighPart };
    FILETIME endFt { endUli.LowPart, endUli.HighPart };
    SYSTEMTIME startTime { };
    SYSTEMTIME endTime { };
    FileTimeToSystemTime(&startFt, &startTime);
    FileTimeToSystemTime(&endFt, &endTime);

    CRYPT_KEY_PROV_INFO kpi { };
    kpi.pwszContainerName = const_cast<LPWSTR>(containerName.c_str());
    kpi.pwszProvName = const_cast<LPWSTR>(MS_ENH_RSA_AES_PROV_W);
    kpi.dwProvType = PROV_RSA_AES;
    kpi.dwKeySpec = AT_KEYEXCHANGE;

    CRYPT_ALGORITHM_IDENTIFIER sigAlg { };
    sigAlg.pszObjId = const_cast<LPSTR>(szOID_RSA_SHA256RSA);

    PCCERT_CONTEXT pCert = CertCreateSelfSignCertificate(
        hProv, &subject, 0, &kpi, &sigAlg, &startTime, &endTime,
        extCount > 0 ? &extensions : nullptr);

    if (sanEncoded)
        LocalFree(sanEncoded);
    if (ekuEncoded)
        LocalFree(ekuEncoded);
    if (bcEncoded)
        LocalFree(bcEncoded);

    if (pCert) {
        HCERTSTORE hStore = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, nullptr);
        if (hStore) {
            if (CertAddCertificateContextToStore(hStore, pCert, CERT_STORE_ADD_ALWAYS, nullptr)) {
                CRYPT_DATA_BLOB pfx { };
                if (PFXExportCertStoreEx(hStore, &pfx, L"", nullptr, EXPORT_PRIVATE_KEYS)
                    && pfx.cbData > 0) {
                    QByteArray pfxBuf(qsizetype(pfx.cbData), Qt::Uninitialized);
                    pfx.pbData = reinterpret_cast<BYTE *>(pfxBuf.data());
                    if (PFXExportCertStoreEx(hStore, &pfx, L"", nullptr, EXPORT_PRIVATE_KEYS)) {
                        QBuffer buf(&pfxBuf);
                        buf.open(QIODevice::ReadOnly);
                        QSslKey importedKey;
                        QSslCertificate importedCert;
                        if (QSslCertificate::importPkcs12(&buf, &importedKey, &importedCert,
                                                          nullptr, QByteArray())) {
                            result.key = importedKey;
                            result.cert = importedCert;
                        }
                    }
                }
            }
            CertCloseStore(hStore, 0);
        }
        CertFreeCertificateContext(pCert);
    }

    CryptDestroyKey(hKey);
    cleanupContainer();
    return result;
}

#elif defined(BS_PHONE_CAMERA_OPENSSL)

SelfSignedCert generateSelfSignedCert(const QHostAddress &addr)
{
    SelfSignedCert result;
    result.address = addr;

    using PkeyCtxPtr = std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)>;
    using PkeyPtr = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
    using X509Ptr = std::unique_ptr<X509, decltype(&X509_free)>;
    using BioPtr = std::unique_ptr<BIO, decltype(&BIO_free)>;

    PkeyCtxPtr kctx(EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr), &EVP_PKEY_CTX_free);
    if (!kctx || EVP_PKEY_keygen_init(kctx.get()) <= 0
        || EVP_PKEY_CTX_set_rsa_keygen_bits(kctx.get(), 2048) <= 0) {
        return result;
    }

    EVP_PKEY *rawPkey = nullptr;
    if (EVP_PKEY_keygen(kctx.get(), &rawPkey) <= 0 || !rawPkey)
        return result;
    PkeyPtr pkey(rawPkey, &EVP_PKEY_free);

    X509Ptr x509(X509_new(), &X509_free);
    if (!x509)
        return result;

    X509_set_version(x509.get(), 2); // X.509 v3
    const quint64 serial = QRandomGenerator::system()->generate64() & 0x7fffffffffffffffULL;
    ASN1_INTEGER_set_uint64(X509_get_serialNumber(x509.get()), serial ? serial : 1ULL);

    X509_gmtime_adj(X509_getm_notBefore(x509.get()), -86400L);
    X509_gmtime_adj(X509_getm_notAfter(x509.get()), 30L * 86400L);
    X509_set_pubkey(x509.get(), pkey.get());

    X509_NAME *name = X509_get_subject_name(x509.get());
    X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC,
                               reinterpret_cast<const unsigned char *>("BrickStore Phone Camera"),
                               -1, -1, 0);
    X509_set_issuer_name(x509.get(), name);

    auto addExt = [&](int nid, const char *value) -> bool {
        X509V3_CTX v3ctx;
        X509V3_set_ctx_nodb(&v3ctx);
        X509V3_set_ctx(&v3ctx, x509.get(), x509.get(), nullptr, nullptr, 0);
        X509_EXTENSION *ext = X509V3_EXT_conf_nid(nullptr, &v3ctx, nid, value);
        if (!ext)
            return false;
        const bool ok = (X509_add_ext(x509.get(), ext, -1) == 1);
        X509_EXTENSION_free(ext);
        return ok;
    };

    QByteArray san = "IP:" + addr.toString().toLatin1();
    if (addr != QHostAddress::LocalHost)
        san += ",IP:127.0.0.1";

    if (!addExt(NID_basic_constraints, "critical,CA:FALSE")
        || !addExt(NID_key_usage, "critical,digitalSignature,keyEncipherment")
        || !addExt(NID_ext_key_usage, "serverAuth")
        || !addExt(NID_subject_alt_name, san.constData())) {
        return result;
    }

    if (X509_sign(x509.get(), pkey.get(), EVP_sha256()) <= 0)
        return result;

    const int derLen = i2d_X509(x509.get(), nullptr);
    if (derLen <= 0)
        return result;
    QByteArray certDer(derLen, Qt::Uninitialized);
    auto *derPtr = reinterpret_cast<unsigned char *>(certDer.data());
    if (i2d_X509(x509.get(), &derPtr) != derLen)
        return result;

    BioPtr keyBio(BIO_new(BIO_s_mem()), &BIO_free);
    if (!keyBio || PEM_write_bio_PrivateKey(keyBio.get(), pkey.get(), nullptr, nullptr, 0,
                                            nullptr, nullptr) != 1) {
        return result;
    }
    char *pemData = nullptr;
    const long pemLen = BIO_get_mem_data(keyBio.get(), &pemData);
    if (pemLen <= 0 || !pemData)
        return result;

    result.cert = QSslCertificate(certDer, QSsl::Der);
    result.key = QSslKey(QByteArray(pemData, qsizetype(pemLen)), QSsl::Rsa, QSsl::Pem);
    return result;
}

#else

SelfSignedCert generateSelfSignedCert(const QHostAddress &addr)
{
    SelfSignedCert result;
    result.address = addr;
    return result;
}

#endif

QByteArray pageHtml(const QString &token)
{
    QByteArray html = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>BrickStore Phone Camera</title>
<style>
* { box-sizing: border-box; -webkit-tap-highlight-color: transparent; }
html, body { margin: 0; padding: 0; width: 100%; height: 100dvh; overflow: hidden;
             background: #000; color: #fff; font-family: -apple-system, system-ui, sans-serif;
             -webkit-user-select: none; user-select: none; touch-action: manipulation; }

#live { position: fixed; inset: 0; display: flex; flex-direction: column;
        justify-content: space-between; align-items: center; }
#live[hidden] { display: none; }

#viewfinder { position: absolute; inset: 0; width: 100%; height: 100%;
              object-fit: cover; background: #000; }

#guide { position: absolute; top: 50%; left: 50%; transform: translate(-50%, -54%);
         width: min(68vw, 300px); height: min(68vw, 300px); pointer-events: none;
         border-radius: 18px; box-shadow: 0 0 0 1.5px rgba(255,255,255,0.35); }

#flash { position: absolute; inset: 0; background: #fff; opacity: 0;
         pointer-events: none; transition: opacity 160ms ease-out; }
#flash.on { opacity: 0.7; transition: none; }

.topbar { position: relative; z-index: 2; width: 100%;
          padding: calc(env(safe-area-inset-top, 12px) + 12px) 16px 0;
          display: flex; justify-content: center; pointer-events: none; }

#pill { display: inline-flex; align-items: center; gap: 8px;
        max-width: 92vw; padding: 9px 16px; border-radius: 999px;
        background: rgba(18, 18, 20, 0.72);
        -webkit-backdrop-filter: blur(10px); backdrop-filter: blur(10px);
        border: 1px solid rgba(255,255,255,0.16);
        font-size: 0.95rem; font-weight: 500; text-align: center; }
#pill .dot { width: 9px; height: 9px; border-radius: 50%; background: #4ade80; flex: 0 0 auto; }
#pill.sending .dot { background: #facc15; }
#pill.ok { border-color: rgba(74, 222, 128, 0.55); }
#pill.error { border-color: rgba(248, 113, 113, 0.7); background: rgba(65, 14, 18, 0.85); }
#pill.error .dot { background: #f87171; }

.controls { position: relative; z-index: 2; width: 100%;
            padding: 18px 24px calc(env(safe-area-inset-bottom, 16px) + 20px);
            background: linear-gradient(to top, rgba(0,0,0,0.72), rgba(0,0,0,0));
            display: grid; grid-template-columns: 1fr auto 1fr; align-items: center; }

.slot-left { display: flex; justify-content: flex-start; align-items: center; gap: 8px; }
.slot-right { display: flex; justify-content: flex-end; align-items: center; }

#thumb { width: 52px; height: 52px; border-radius: 10px; object-fit: cover;
         border: 2px solid rgba(255,255,255,0.75); background: #222; }
#thumb[hidden] { display: none; }

#shutter { width: 78px; height: 78px; border-radius: 50%; padding: 5px;
           border: 4px solid #fff; background: transparent; cursor: pointer;
           display: flex; align-items: center; justify-content: center;
           transition: transform 90ms ease; }
#shutter::after { content: ""; width: 100%; height: 100%; border-radius: 50%;
                  background: #fff; transition: transform 90ms ease, background 120ms ease; }
#shutter:active { transform: scale(0.93); }
#shutter:active::after { transform: scale(0.9); background: #e5e7eb; }
#shutter:disabled { opacity: 0.45; }

.alt-btn { display: inline-flex; align-items: center; justify-content: center;
           padding: 10px 14px; border-radius: 999px; font-size: 0.85rem; font-weight: 500;
           color: #fff; background: rgba(255,255,255,0.16);
           border: 1px solid rgba(255,255,255,0.22); cursor: pointer; }

#fallback { position: fixed; inset: 0; overflow-y: auto;
            padding: calc(env(safe-area-inset-top, 16px) + 28px) 24px 32px;
            text-align: center; background: #141416; color: #f4f4f5; }
#fallback[hidden] { display: none; }
#fallback h1 { font-size: 1.4em; margin: 0 0 10px; }
#fallback p.hint { color: #a1a1aa; font-size: 0.95em; max-width: 420px; margin: 0 auto 20px; }
label.pick { display: block; margin: 20px auto; padding: 26px 16px; max-width: 420px;
             font-size: 1.35em; font-weight: 600; color: #fff; background: #2d6cdf;
             border-radius: 14px; cursor: pointer; }
label.pick.busy { background: #666; }
#fb-status { font-size: 1.05em; margin-top: 14px; min-height: 1.5em; }
#fb-status.error { color: #f87171; }
#fb-preview { max-width: 88vw; max-height: 36vh; margin-top: 16px; border-radius: 10px; }

#drawer-pill { pointer-events: auto; margin-top: 8px; display: inline-flex; align-items: center; gap: 6px;
               padding: 6px 14px; border-radius: 999px; font-size: 0.9rem; font-weight: 600;
               color: #ffe2a3; background: rgba(3,61,79,0.82); border: 1px solid rgba(238,172,40,0.55);
               cursor: pointer; }
#drawer-pill.unset { color: #d4d4d8; border-color: rgba(255,255,255,0.22); }
.topbar { flex-direction: column; align-items: center; }
.drawer-btn { display: inline-flex; flex-direction: column; align-items: center; justify-content: center;
              min-width: 74px; padding: 9px 10px; border-radius: 14px; font-size: 0.8rem; font-weight: 600;
              color: #1b1f24; background: #eeac28; border: 1px solid rgba(255,255,255,0.25); cursor: pointer; }
.drawer-btn:disabled { opacity: 0.5; }
#drawer-sheet { position: fixed; left: 0; right: 0; bottom: 0; z-index: 9; padding: 16px 16px calc(env(safe-area-inset-bottom, 12px) + 16px);
                background: rgba(20,20,22,0.96); border-top: 1px solid rgba(255,255,255,0.18); border-radius: 16px 16px 0 0; }
#drawer-sheet[hidden] { display: none; }
#drawer-sheet label { display: block; font-size: 0.9rem; color: #d4d4d8; margin-bottom: 8px; }
#drawer-sheet .row { display: flex; gap: 8px; }
#drawer-input { flex: 1; min-width: 0; font-size: 1.1rem; padding: 10px 12px; border-radius: 10px; border: 1px solid #555; background: #0f0f11; color: #fff; }
#drawer-set { padding: 10px 16px; border-radius: 10px; border: 0; background: #eeac28; color: #1b1f24; font-weight: 700; }
#drawer-cancel { padding: 10px 12px; border-radius: 10px; border: 1px solid #555; background: transparent; color: #fff; }
#fb-drawer { margin-top: 18px; color: #ffe2a3; font-weight: 600; }
input[type=file] { position: absolute; width: 1px; height: 1px; opacity: 0; pointer-events: none; }
</style>
</head>
<body>
<div id="live">
  <video id="viewfinder" autoplay playsinline muted></video>
  <div id="guide" aria-hidden="true"></div>
  <div id="flash" aria-hidden="true"></div>
  <div class="topbar">
    <div id="pill"><span class="dot"></span><span id="pill-text">Starting camera…</span></div>
    <button type="button" id="drawer-pill" class="unset" aria-label="Active drawer, tap to edit">Drawer: Not set</button>
  </div>
  <div class="controls">
    <div class="slot-left">
      <img id="thumb" alt="Last capture" hidden>
      <button id="scan-drawer" class="drawer-btn" type="button" aria-label="Scan drawer label barcode">Scan<br>Drawer</button>
    </div>
    <button id="shutter" type="button" aria-label="Capture part photo" disabled></button>
    <div class="slot-right">
      <label class="alt-btn" for="photo">Photo</label>
    </div>
  </div>
</div>

<div id="fallback" hidden>
  <h1>BrickStore Phone Camera</h1>
  <p class="hint" id="fb-hint">Take a photo of the part. It is sent to BrickStore on your computer.</p>
  <label class="pick" id="pick" for="photo">Take photo</label>
  <div id="fb-status">Ready</div>
  <div id="fb-drawer">Drawer: Not set</div>
  <button type="button" class="alt-btn" id="fb-edit-drawer">Set drawer code</button>
  <img id="fb-preview" alt="" hidden>
</div>

<input type="file" id="photo" accept="image/*" capture="environment">

<div id="drawer-sheet" hidden role="dialog" aria-label="Set drawer code">
  <label for="drawer-input">Drawer code (check it, then tap Set)</label>
  <div class="row">
    <input id="drawer-input" type="text" autocapitalize="off" autocorrect="off" spellcheck="false" enterkeyhint="done">
    <button type="button" id="drawer-set">Set</button>
    <button type="button" id="drawer-cancel">Cancel</button>
  </div>
</div>

<script>
(function () {
  var token = "__TOKEN__";
  var maxSide = 2000;

  var liveEl = document.getElementById("live");
  var video = document.getElementById("viewfinder");
  var flashEl = document.getElementById("flash");
  var pill = document.getElementById("pill");
  var pillText = document.getElementById("pill-text");
  var shutter = document.getElementById("shutter");
  var thumb = document.getElementById("thumb");

  var fallbackEl = document.getElementById("fallback");
  var fbHint = document.getElementById("fb-hint");
  var fbStatus = document.getElementById("fb-status");
  var fbPreview = document.getElementById("fb-preview");
  var pick = document.getElementById("pick");
  var input = document.getElementById("photo");

  var stream = null;
  var inFlight = 0;
  var thumbUrl = null;
  var fbPreviewUrl = null;
  var liveActive = false;

  var drawerPill = document.getElementById("drawer-pill");
  var fbDrawer = document.getElementById("fb-drawer");
  var scanDrawerBtn = document.getElementById("scan-drawer");
  var sheet = document.getElementById("drawer-sheet");
  var drawerInput = document.getElementById("drawer-input");
  var activeDrawer = "";
  var drawerScanning = false;

  function showDrawer(code) {
    activeDrawer = code || "";
    var text = activeDrawer ? ("Drawer: " + activeDrawer) : "Drawer: Not set";
    drawerPill.textContent = text;
    drawerPill.className = activeDrawer ? "" : "unset";
    fbDrawer.textContent = text;
  }

  function pollStatus() {
    fetch("/s/" + token + "/status", { cache: "no-store" })
      .then(function (r) { return r.ok ? r.json() : null; })
      .then(function (j) { if (j && typeof j.drawer === "string" && !drawerScanning) showDrawer(j.drawer); })
      .catch(function () {});
  }

  function openDrawerSheet(prefill) {
    drawerInput.value = prefill || activeDrawer || "";
    sheet.hidden = false;
    setTimeout(function () { drawerInput.focus(); drawerInput.select(); }, 50);
  }

  function submitDrawer(code) {
    code = (code || "").trim();
    if (!code) return;
    fetch("/s/" + token + "/set-drawer", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ drawer: code })
    }).then(function (r) { return r.json(); })
      .then(function (j) {
        if (j && j.ok) setStatus("Drawer " + code + " sent — confirm on BrickStore", "ok");
        else setStatus("Could not set drawer.", "error");
      })
      .catch(function () { setStatus("Could not reach BrickStore.", "error"); });
  }
)HTML";
    html += R"HTML(
  function postDrawerImage(blob) {
    setStatus("Reading drawer barcode…", "sending");
    fetch("/s/" + token + "/drawer-scan", {
      method: "POST",
      headers: { "Content-Type": "application/octet-stream" },
      body: blob
    }).then(function (r) { return r.json(); })
      .then(function (j) {
        drawerScanning = false;
        if (j && j.ok && j.drawer) {
          setStatus("Drawer barcode: " + j.drawer, "ok");
          openDrawerSheet(j.drawer);
        } else {
          setStatus((j && j.error) ? j.error : "No barcode detected — hold label steady and closer", "error");
        }
      })
      .catch(function () {
        drawerScanning = false;
        setStatus("Could not reach BrickStore.", "error");
      });
  }

  function scanDrawer() {
    if (!video.videoWidth || !video.videoHeight) return;
    drawerScanning = true;
    triggerFlash();
    // Keep full resolution for crisp bars (no downscale).
    var canvas = document.createElement("canvas");
    canvas.width = video.videoWidth;
    canvas.height = video.videoHeight;
    canvas.getContext("2d").drawImage(video, 0, 0);
    var fallback = function () {
      canvas.toBlob(function (blob) {
        if (!blob) { drawerScanning = false; setStatus("Could not capture frame.", "error"); return; }
        postDrawerImage(blob);
      }, "image/png");
    };
    if (typeof window.BarcodeDetector === "function") {
      try {
        var det = new window.BarcodeDetector({ formats: ["code_128", "code_39"] });
        det.detect(canvas).then(function (codes) {
          if (codes && codes.length && codes[0].rawValue) {
            drawerScanning = false;
            setStatus("Drawer barcode: " + codes[0].rawValue, "ok");
            openDrawerSheet(codes[0].rawValue);
          } else {
            fallback();
          }
        }).catch(fallback);
        return;
      } catch (e) { /* fall through */ }
    }
    fallback();
  }

  scanDrawerBtn.addEventListener("click", scanDrawer);
  drawerPill.addEventListener("click", function () { openDrawerSheet(""); });
  var fbEdit = document.getElementById("fb-edit-drawer");
  if (fbEdit) fbEdit.addEventListener("click", function () { openDrawerSheet(""); });
  document.getElementById("drawer-set").addEventListener("click", function () {
    sheet.hidden = true;
    submitDrawer(drawerInput.value);
  });
  document.getElementById("drawer-cancel").addEventListener("click", function () { sheet.hidden = true; });
  drawerInput.addEventListener("keydown", function (e) {
    if (e.key === "Enter") { sheet.hidden = true; submitDrawer(drawerInput.value); }
  });
  pollStatus();
  setInterval(pollStatus, 2000);

  function setStatus(text, state) {
    pillText.textContent = text;
    pill.className = state || "";
    fbStatus.textContent = text;
    fbStatus.className = (state === "error") ? "error" : "";
  }

  function showFallback(reason) {
    liveActive = false;
    liveEl.hidden = true;
    fallbackEl.hidden = false;
    if (reason) fbHint.textContent = reason;
    setStatus("Ready", "");
  }

  function setThumb(blob) {
    if (thumbUrl) URL.revokeObjectURL(thumbUrl);
    thumbUrl = URL.createObjectURL(blob);
    thumb.src = thumbUrl;
    thumb.hidden = false;

    if (fbPreviewUrl) URL.revokeObjectURL(fbPreviewUrl);
    fbPreviewUrl = URL.createObjectURL(blob);
    fbPreview.src = fbPreviewUrl;
    fbPreview.hidden = false;
  }

  function triggerFlash() {
    flashEl.classList.add("on");
    requestAnimationFrame(function () {
      requestAnimationFrame(function () {
        flashEl.classList.remove("on");
      });
    });
  }

  function sendBlob(blob) {
    inFlight += 1;
    setStatus("Sending…", "sending");
    pick.classList.add("busy");

    var controller = (typeof AbortController !== "undefined") ? new AbortController() : null;
    var timer = controller ? setTimeout(function () { controller.abort(); }, 12000) : null;
    var opts = {
      method: "POST",
      body: blob,
      headers: { "Content-Type": "application/octet-stream" }
    };
    if (controller)
      opts.signal = controller.signal;

    fetch("/s/" + token + "/upload", opts)
      .then(function (r) {
        if (r.ok) {
          setStatus(liveActive ? "Sent to BrickStore! Tap for next part" : "Sent to BrickStore! Take another.", "ok");
        } else if (r.status === 403) {
          setStatus("Session expired. Scan the QR code in BrickStore again.", "error");
        } else {
          setStatus("BrickStore could not read this photo (" + r.status + "). Try again.", "error");
        }
      })
      .catch(function (err) {
        if (err && err.name === "AbortError") {
          setStatus("Upload timed out. Re-scan the QR code in BrickStore.", "error");
        } else {
          setStatus("Could not reach BrickStore. Re-scan the QR code or check Wi-Fi.", "error");
        }
      })
      .then(function () {
        if (timer)
          clearTimeout(timer);
        inFlight = Math.max(0, inFlight - 1);
        if (inFlight === 0)
          pick.classList.remove("busy");
        input.value = "";
      });
  }

  function captureFrame() {
    if (!video.videoWidth || !video.videoHeight)
      return;
    triggerFlash();
    var w = video.videoWidth;
    var h = video.videoHeight;
    var scale = Math.min(1, maxSide / Math.max(w, h));
    var canvas = document.createElement("canvas");
    canvas.width = Math.round(w * scale);
    canvas.height = Math.round(h * scale);
    canvas.getContext("2d").drawImage(video, 0, 0, canvas.width, canvas.height);
    canvas.toBlob(function (blob) {
      if (!blob) {
        setStatus("Could not capture photo. Try again.", "error");
        return;
      }
      setThumb(blob);
      sendBlob(blob);
    }, "image/jpeg", 0.9);
  }

  function shrinkFile(file, done) {
    var url = URL.createObjectURL(file);
    var img = new Image();
    img.onload = function () {
      var w = img.naturalWidth, h = img.naturalHeight;
      var scale = Math.min(1, maxSide / Math.max(w, h));
      if (scale === 1 && file.type === "image/jpeg" && file.size < 4 * 1024 * 1024) {
        URL.revokeObjectURL(url);
        done(file);
        return;
      }
      var canvas = document.createElement("canvas");
      canvas.width = Math.round(w * scale);
      canvas.height = Math.round(h * scale);
      canvas.getContext("2d").drawImage(img, 0, 0, canvas.width, canvas.height);
      URL.revokeObjectURL(url);
      canvas.toBlob(function (b) { done(b || file); }, "image/jpeg", 0.9);
    };
    img.onerror = function () { URL.revokeObjectURL(url); done(file); };
    img.src = url;
  }

  function startCamera() {
    if (!navigator.mediaDevices || !navigator.mediaDevices.getUserMedia) {
      showFallback("Live camera requires HTTPS. Tap Take photo below to scan.");
      return;
    }
    setStatus("Starting camera…", "sending");
    navigator.mediaDevices.getUserMedia({
      video: {
        facingMode: { ideal: "environment" },
        width: { ideal: 1920 },
        height: { ideal: 1080 }
      },
      audio: false
    }).then(function (s) {
      stream = s;
      video.srcObject = s;
      return video.play();
    }).then(function () {
      liveActive = true;
      liveEl.hidden = false;
      fallbackEl.hidden = true;
      shutter.disabled = false;
      setStatus("Ready — tap to scan", "");
    }).catch(function (err) {
      var msg = (err && err.name === "NotAllowedError")
        ? "Camera permission was denied. Allow camera access or tap Take photo below."
        : "Live camera unavailable. Tap Take photo below to scan.";
      showFallback(msg);
    });
  }

  shutter.addEventListener("click", captureFrame);

  input.addEventListener("change", function () {
    var file = input.files && input.files[0];
    if (!file) return;
    setThumb(file);
    shrinkFile(file, sendBlob);
  });

  document.addEventListener("visibilitychange", function () {
    if (document.visibilityState !== "visible" || !liveActive)
      return;
    var tracks = stream ? stream.getVideoTracks() : [];
    if (!tracks.length || tracks[0].readyState !== "live")
      startCamera();
  });

  startCamera();
})();
</script>
</body>
</html>
)HTML";
    html.replace("__TOKEN__", token.toLatin1());
    return html;
}

QHttpServerResponse jsonError(QHttpServerResponder::StatusCode code, const char *message)
{
    return QHttpServerResponse("application/json",
                               QByteArray("{\"ok\": false, \"error\": \"") + message + "\"}",
                               code);
}

} // namespace


class PhoneCameraServerPrivate
{
public:
    explicit PhoneCameraServerPrivate(PhoneCameraServer *q)
        : q(q)
    { }

    QHttpServerResponse handlePage(const QString &requestToken, const QHttpServerRequest &);
    QHttpServerResponse handleUpload(const QString &requestToken, const QHttpServerRequest &request);
    QHttpServerResponse handleStatus(const QString &requestToken);
    QHttpServerResponse handleSetDrawer(const QString &requestToken, const QHttpServerRequest &request);
    QHttpServerResponse handleDrawerScan(const QString &requestToken, const QHttpServerRequest &request);
    bool tokenOk(const QString &requestToken) const { return !token.isEmpty() && (requestToken == token); }

    QString activeDrawer;

    PhoneCameraServer *q;
    QHttpServer *http = nullptr;
    QTcpServer *tcp = nullptr;
    QString token;
    QHostAddress address;
    QString lastError;
    bool https = false;
    SelfSignedCert cachedCert;
};

QHttpServerResponse PhoneCameraServerPrivate::handlePage(const QString &requestToken,
                                                         const QHttpServerRequest &)
{
    if (this->token.isEmpty() || (requestToken != this->token))
        return QHttpServerResponse("text/plain; charset=utf-8",
                                   QByteArray("This session code is not valid. Scan the QR code in BrickStore again."),
                                   QHttpServerResponder::StatusCode::Forbidden);

    emit q->clientConnected();
    return QHttpServerResponse("text/html; charset=utf-8", pageHtml(this->token));
}

QHttpServerResponse PhoneCameraServerPrivate::handleUpload(const QString &requestToken,
                                                           const QHttpServerRequest &request)
{
    if (this->token.isEmpty() || (requestToken != this->token))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");

    const QByteArray body = request.body();
    if (body.size() > MaxUploadBytes)
        return jsonError(QHttpServerResponder::StatusCode::PayloadTooLarge, "image too large");
    if (body.isEmpty())
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "empty body");

    QBuffer buffer;
    buffer.setData(body);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true); // apply EXIF orientation from phone cameras
    const QSize sz = reader.size();
    if (sz.isValid() && (qsizetype(sz.width()) * sz.height() > MaxImagePixels))
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "image too large");

    QImage image = reader.read();
    if (image.isNull())
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "not an image");

    QMetaObject::invokeMethod(q, [server = q, img = image]() {
        emit server->imageReceived(img);
    }, Qt::QueuedConnection);
    return QHttpServerResponse("application/json", QByteArray("{\"ok\": true}"));
}

static QString cleanDrawerCode(QString code)
{
    code = code.trimmed();
    QString out;
    for (QChar ch : std::as_const(code)) {
        if (ch.isPrint() && !ch.isSpace())
            out += ch;
        if (out.size() >= 40)
            break;
    }
    return out;
}

static QHttpServerResponse jsonObject(const QJsonObject &obj)
{
    return QHttpServerResponse("application/json", QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

QHttpServerResponse PhoneCameraServerPrivate::handleStatus(const QString &requestToken)
{
    if (!tokenOk(requestToken))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
    return jsonObject({ { u"ok"_qs, true }, { u"drawer"_qs, activeDrawer } });
}

QHttpServerResponse PhoneCameraServerPrivate::handleSetDrawer(const QString &requestToken,
                                                              const QHttpServerRequest &request)
{
    if (!tokenOk(requestToken))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
    if (request.body().size() > 4096)
        return jsonError(QHttpServerResponder::StatusCode::PayloadTooLarge, "too large");
    const QJsonDocument doc = QJsonDocument::fromJson(request.body());
    const QString code = cleanDrawerCode(doc.object().value(u"drawer"_qs).toString());
    if (code.isEmpty())
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "missing drawer");
    QMetaObject::invokeMethod(q, [server = q, code]() {
        emit server->drawerCodeReceived(code);
    }, Qt::QueuedConnection);
    return jsonObject({ { u"ok"_qs, true }, { u"drawer"_qs, code } });
}

QHttpServerResponse PhoneCameraServerPrivate::handleDrawerScan(const QString &requestToken,
                                                               const QHttpServerRequest &request)
{
    if (!tokenOk(requestToken))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
    const QByteArray body = request.body();
    if (body.size() > MaxUploadBytes)
        return jsonError(QHttpServerResponder::StatusCode::PayloadTooLarge, "image too large");
    if (body.isEmpty())
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "empty body");

    QBuffer buffer;
    buffer.setData(body);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    const QSize sz = reader.size();
    if (sz.isValid() && (qsizetype(sz.width()) * sz.height() > MaxImagePixels))
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "image too large");
    const QImage image = reader.read();
    if (image.isNull())
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "not an image");

    const auto result = BarcodeDecoder::decode(image);
    const QString code = cleanDrawerCode(result.text);
    if (code.isEmpty()) {
        return QHttpServerResponse("application/json",
            QJsonDocument(QJsonObject { { u"ok"_qs, false },
                                        { u"error"_qs, u"No barcode detected — hold label steady and closer"_qs } })
                .toJson(QJsonDocument::Compact));
    }
    QMetaObject::invokeMethod(q, [server = q, code]() {
        emit server->drawerCodeReceived(code);
    }, Qt::QueuedConnection);
    return jsonObject({ { u"ok"_qs, true }, { u"drawer"_qs, code }, { u"format"_qs, result.format } });
}

PhoneCameraServer::PhoneCameraServer(QObject *parent)
    : QObject(parent)
    , d(new PhoneCameraServerPrivate(this))
{ }

PhoneCameraServer::~PhoneCameraServer()
{
    stop();
}

bool PhoneCameraServer::start()
{
    if (isListening())
        return true;

    d->lastError.clear();
    d->https = false;
    d->address = lanAddress();
    d->http = new QHttpServer();

    bool bound = false;
    if (QSslSocket::supportsSsl()) {
        if (!d->cachedCert.isValid() || (d->cachedCert.address != d->address))
            d->cachedCert = generateSelfSignedCert(d->address);

        if (d->cachedCert.isValid()) {
            auto *sslServer = new QSslServer();
            QSslConfiguration sslConfig = QSslConfiguration::defaultConfiguration();
            sslConfig.setLocalCertificate(d->cachedCert.cert);
            sslConfig.setPrivateKey(d->cachedCert.key);
            sslConfig.setPeerVerifyMode(QSslSocket::VerifyNone);
            sslServer->setSslConfiguration(sslConfig);

            if (sslServer->listen(QHostAddress::AnyIPv4, 0) && d->http->bind(sslServer)) {
                d->tcp = sslServer;
                d->https = true;
                bound = true;
            } else {
                sslServer->close();
                delete sslServer;
            }
        }
    }

    if (!bound) {
        auto *plainServer = new QTcpServer();
        if (!plainServer->listen(QHostAddress::AnyIPv4, 0)) {
            d->lastError = plainServer->errorString();
            delete plainServer;
            stop();
            return false;
        }
        if (!d->http->bind(plainServer)) {
            d->lastError = tr("Could not start the phone camera server.");
            plainServer->close();
            delete plainServer;
            stop();
            return false;
        }
        d->tcp = plainServer;
    }

    d->http->route(u"/s/<arg>"_s, QHttpServerRequest::Method::Get,
                   [this](const QString &token, const QHttpServerRequest &request) {
        return d->handlePage(token, request);
    });
    d->http->route(u"/s/<arg>/upload"_s, QHttpServerRequest::Method::Post,
                   [this](const QString &token, const QHttpServerRequest &request) {
        return d->handleUpload(token, request);
    });
    d->http->route(u"/s/<arg>/status"_s, QHttpServerRequest::Method::Get,
                   [this](const QString &token, const QHttpServerRequest &) {
        return d->handleStatus(token);
    });
    d->http->route(u"/s/<arg>/set-drawer"_s, QHttpServerRequest::Method::Post,
                   [this](const QString &token, const QHttpServerRequest &request) {
        return d->handleSetDrawer(token, request);
    });
    d->http->route(u"/s/<arg>/drawer-scan"_s, QHttpServerRequest::Method::Post,
                   [this](const QString &token, const QHttpServerRequest &request) {
        return d->handleDrawerScan(token, request);
    });

    newSessionToken();
    return true;
}

void PhoneCameraServer::stop()
{
    // QHttpServer::bind() reparents the TCP/SSL server to the HTTP server, so deleting the HTTP
    // server also deletes the underlying server. Only delete it ourselves if it is not owned by
    // the HTTP server, otherwise this would be a double free (crash).
    QTcpServer *tcpServer = d->tcp;
    d->tcp = nullptr;
    if (d->http) {
        const bool ownedByHttp = tcpServer && (tcpServer->parent() == d->http);
        delete d->http;
        d->http = nullptr;
        if (ownedByHttp)
            tcpServer = nullptr;
    }
    if (tcpServer) {
        tcpServer->close();
        delete tcpServer;
    }
    d->https = false;
    d->token.clear();
}

bool PhoneCameraServer::isListening() const
{
    return d->tcp && d->tcp->isListening();
}

bool PhoneCameraServer::isHttps() const
{
    return isListening() && d->https;
}

void PhoneCameraServer::newSessionToken()
{
    d->token = makeToken();
}

QUrl PhoneCameraServer::url() const
{
    if (!isListening())
        return { };
    QUrl url;
    url.setScheme(d->https ? u"https"_s : u"http"_s);
    url.setHost(d->address.toString());
    url.setPort(d->tcp->serverPort());
    url.setPath(u"/s/"_s + d->token);
    return url;
}

QImage PhoneCameraServer::qrImage(int size) const
{
    const QUrl u = url();
    return u.isEmpty() ? QImage() : qrCodeImage(u.toString(), size);
}

QString PhoneCameraServer::activeDrawer() const
{
    return d->activeDrawer;
}

void PhoneCameraServer::setActiveDrawer(const QString &drawer)
{
    const QString trimmed = drawer.trimmed();
    if (d->activeDrawer == trimmed)
        return;
    d->activeDrawer = trimmed;
    emit activeDrawerChanged(d->activeDrawer);
}

QString PhoneCameraServer::lastError() const
{
    return d->lastError;
}

} // namespace Scanner

#include "moc_phonecamera.cpp"

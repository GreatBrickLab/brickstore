// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QBuffer>
#include <QUdpSocket>
#include <QUrlQuery>
#include <QSysInfo>
#include <QHostInfo>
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
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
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
#include <QJsonArray>
#include <QJsonObject>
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

#elif defined(Q_OS_MACOS)

// macOS ships the openssl command, but not the OpenSSL development headers.
// Generate the same kind of short-lived self-signed certificate with that tool.
SelfSignedCert generateSelfSignedCert(const QHostAddress &addr)
{
    SelfSignedCert result;
    result.address = addr;

    QTemporaryDir dir;
    if (!dir.isValid())
        return result;

    const QString keyPath = dir.filePath(u"key.pem"_s);
    const QString certPath = dir.filePath(u"cert.pem"_s);
    QString san = u"subjectAltName=IP:"_s + addr.toString();
    if (addr != QHostAddress::LocalHost)
        san += u",IP:127.0.0.1"_s;

    QProcess openssl;
    openssl.start(u"/usr/bin/openssl"_s, {
        u"req"_s, u"-x509"_s, u"-newkey"_s, u"rsa:2048"_s, u"-sha256"_s,
        u"-days"_s, u"30"_s, u"-nodes"_s,
        u"-keyout"_s, keyPath, u"-out"_s, certPath,
        u"-subj"_s, u"/CN=BrickStore Phone Camera"_s,
        u"-addext"_s, san,
        u"-addext"_s, u"basicConstraints=critical,CA:FALSE"_s,
        u"-addext"_s, u"keyUsage=critical,digitalSignature,keyEncipherment"_s,
        u"-addext"_s, u"extendedKeyUsage=serverAuth"_s,
    });
    if (!openssl.waitForFinished(15000) || openssl.exitStatus() != QProcess::NormalExit
        || openssl.exitCode() != 0) {
        return result;
    }

    QFile certFile(certPath);
    QFile keyFile(keyPath);
    if (!certFile.open(QIODevice::ReadOnly) || !keyFile.open(QIODevice::ReadOnly))
        return result;

    result.cert = QSslCertificate(certFile.readAll(), QSsl::Pem);
    result.key = QSslKey(keyFile.readAll(), QSsl::Rsa, QSsl::Pem);
    if (!result.isValid()) {
        result.cert = QSslCertificate();
        result.key = QSslKey();
    }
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
    // Split into small chunks (< 6 KB each) for MSVC ARM64 C2026 string literal safety.
    static const char kPart1[] = R"HTML(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no,viewport-fit=cover">
<title>BrickStore Phone Camera</title>
<style>
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;padding:0;height:100%;background:#0d1117;color:#e6edf3;font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;overflow:hidden}
#app{display:flex;flex-direction:column;height:100dvh;position:relative;border:4px solid transparent;transition:border-color .15s}
#app.flash-matched{border-color:#22c55e}
#app.flash-variant{border-color:#EEAC28}
#app.flash-nomatch{border-color:#ef4444}
#app.flash-drawer{border-color:#38bdf8}
.top{display:flex;align-items:center;gap:6px;padding:8px 10px;background:#161b22;border-bottom:1px solid #30363d;z-index:5}
.pill{background:#21262d;border:1px solid #373e47;border-radius:999px;padding:4px 10px;font-size:12px;font-weight:700;color:#e6edf3;white-space:nowrap}
.pill.drawer{background:#2b2416;border-color:#EEAC28;color:#EEAC28}
.pill.pending{background:#0b5b75;border-color:#38bdf8;color:#fff;display:none}
.pill.pending.show{display:inline-block}
.spacer{flex:1}
.pill.lock{display:none;background:#143627;border-color:#22c55e;color:#4ade80}
.pill.lock.on{display:inline-block}
#colorBar{display:none;align-items:center;gap:6px;margin:6px 10px 0;min-width:0}
#colorBar.on{display:flex}
#colorBar .clbl{flex:0 0 auto;font-size:10px;font-weight:800;color:#8b949e;letter-spacing:.04em}
#colorPills{display:flex;gap:6px;flex:1;min-width:0}
.cpill{flex:1 1 0;min-width:0;min-height:42px;border-radius:10px;border:1px solid #373e47;background:#161b22;color:#e6edf3;font-size:11px;font-weight:700;display:flex;align-items:center;justify-content:center;gap:5px;padding:4px 4px;overflow:hidden}
.cpill .cdot{width:16px;height:16px;border-radius:50%;border:1px solid rgba(255,255,255,.4);flex:0 0 auto}
.cpill .cn{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.cpill.active{border-color:#22c55e;box-shadow:0 0 0 1px #22c55e inset;background:#11261b}
#banner{margin:6px 10px 0;padding:8px 10px;border-radius:10px;background:#161b22;border:1px solid #30363d;font-size:13px;display:flex;align-items:center;gap:8px;min-height:38px}
#banner .dot{width:14px;height:14px;border-radius:4px;border:1px solid rgba(255,255,255,.35);flex:0 0 auto;background:#475569}
#banner .txt{flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;font-weight:600}
#banner.matched{border-color:#22c55e;background:#11261b}
#banner.variant{border-color:#EEAC28;background:#2b2416;color:#fde68a}
#banner.nomatch{border-color:#ef4444;background:#2a1416;color:#fca5a5}
#banner.drawer{border-color:#38bdf8;background:#0e2533;color:#bae6fd}
#cueToast{position:fixed;left:50%;top:18%;transform:translateX(-50%);z-index:30;pointer-events:none;background:#0d1117;color:#f8fafc;border:2px solid #EEAC28;border-radius:12px;padding:10px 16px;font-size:20px;font-weight:800;max-width:90%;text-align:center;box-shadow:0 8px 24px rgba(0,0,0,.45)}
#cueToast[hidden]{display:none}
.stage{flex:1;min-height:0;position:relative;overflow:hidden;background:#000;margin:6px 10px;border-radius:12px;touch-action:none}
#video{width:100%;height:100%;object-fit:cover;transform-origin:center center;transition:transform .08s ease-out}
#flash{position:absolute;inset:0;background:#fff;opacity:0;pointer-events:none;transition:opacity .12s}
#photoBlink{position:absolute;inset:10px;border:5px solid transparent;border-radius:14px;pointer-events:none;z-index:4;opacity:0}
#photoBlink.on{animation:photoBlinkPulse .7s ease-in-out 2}
#photoBlink.matched{border-color:#22c55e}
#photoBlink.variant{border-color:#EEAC28}
#photoBlink.nomatch{border-color:#ef4444}
#photoBlink.drawer{border-color:#38bdf8}
@keyframes photoBlinkPulse{0%,100%{opacity:0}35%,65%{opacity:1}}
#flash.on{opacity:.55}
.zoombar{display:flex;align-items:center;gap:6px;padding:6px 10px;background:#161b22}
.zbtn{background:#21262d;color:#c9d1d9;border:1px solid #373e47;border-radius:8px;min-height:40px;padding:6px 11px;font-size:13px;font-weight:700}
.zbtn.active{background:#0b5b75;color:#fff;border-color:#38bdf8}
#zslider{flex:1;min-height:40px;accent-color:#EEAC28}
.actions{display:flex;gap:8px;padding:6px 10px;background:#161b22;border-top:1px solid #30363d}
.abtn{flex:1;min-height:44px;background:#21262d;color:#e6edf3;border:1px solid #373e47;border-radius:10px;padding:10px 6px;font-size:13px;font-weight:700}
.abtn.on{background:#0b5b75;border-color:#38bdf8;color:#fff}
.controls{display:flex;align-items:center;justify-content:space-between;gap:12px;padding:8px 16px calc(10px + env(safe-area-inset-bottom));background:#161b22}
#shutter{width:68px;height:68px;border-radius:50%;border:4px solid #fff;background:#EEAC28;box-shadow:0 0 0 3px #161b22,0 4px 16px rgba(0,0,0,.5)}
#shutter:active{transform:scale(.93)}
.sidebtn{min-height:44px;background:#21262d;color:#e6edf3;border:1px solid #373e47;border-radius:10px;padding:10px 14px;font-size:13px;font-weight:700;min-width:94px;text-align:center}
#fallback{position:absolute;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:12px;padding:20px;text-align:center;background:#0d1117}
#fallback[hidden]{display:none}
#drawerModal{position:fixed;inset:0;background:rgba(0,0,0,.68);display:flex;align-items:center;justify-content:center;padding:18px;z-index:20}
#drawerModal[hidden]{display:none}
.dm-card{width:100%;max-width:320px;background:#161b22;border:1px solid #373e47;border-radius:14px;padding:16px;display:flex;flex-direction:column;gap:10px}
.dm-title{font-size:15px;font-weight:700;color:#f8fafc}
#drawerInput{width:100%;padding:10px 12px;border-radius:8px;border:1px solid #373e47;background:#0d1117;color:#f8fafc;font-size:16px;outline:none}
#drawerInput:focus{border-color:#EEAC28}
.dm-row{display:flex;gap:8px;justify-content:flex-end}
.dm-ok{background:#EEAC28;color:#0d1117;border:1px solid #EEAC28;border-radius:8px;padding:8px 16px;font-size:13px;font-weight:800}
</style></head><body>
<div id="app">
  <div class="top">
    <span class="pill drawer" id="drawerPill">Drawer: —</span>
    <span class="pill pending" id="pendingPill">0 queued</span>
    <span class="pill lock" id="lockBadge"></span>
    <span class="spacer"></span>
    <button class="zbtn" id="torchBtn" style="display:none">Torch</button>
    <button class="zbtn" id="bcBtn">Barcode: OFF</button>
  </div>
  <div id="banner"><span class="dot" id="bDot"></span><span class="txt" id="bTxt">Ready — tap shutter to scan</span></div>
  <div id="cueToast" hidden role="status" aria-live="polite"></div>
  <div id="colorBar"><span class="clbl">COLOR</span><div id="colorPills"></div></div>
  <div class="stage" id="stage">
    <video id="video" playsinline autoplay muted></video>
    <div id="flash"></div>
    <div id="photoBlink" aria-hidden="true"></div>
    <div id="fallback" hidden>
      <div id="fbMsg">Tap Take Photo to scan a part.</div>
      <label class="sidebtn" for="fileInput">Take Photo</label>
      <button class="zbtn" id="retryCamBtn" type="button" style="display:none">Retry Live Camera</button>
      <input id="fileInput" type="file" accept="image/*" capture="environment" style="display:none">
    </div>
  </div>
  <div class="zoombar" id="zoomBar">
    <button class="zbtn active" data-z="1">1&times;</button>
    <button class="zbtn" data-z="2">2&times;</button>
    <button class="zbtn" data-z="3">3&times;</button>
    <input id="zslider" type="range" min="1" max="4" step="0.1" value="1">
  </div>
  <div class="actions">
    <button class="abtn" id="actPlus">+1 Qty</button>
    <button class="abtn" id="actUndo">Undo</button>
    <button class="abtn" id="actNext">Next Drawer</button>
  </div>
  <div class="controls">
    <button class="sidebtn" id="drawerScanBtn">Scan Drawer</button>
    <button id="shutter" aria-label="Capture part"></button>
    <button class="sidebtn" id="manualDrawerBtn">Set Drawer</button>
  </div>
  <div id="drawerModal" hidden>
    <div class="dm-card">
      <div class="dm-title">Set Active Drawer</div>
      <input id="drawerInput" type="text" placeholder="e.g. a0001-1a" autocomplete="off" autocorrect="off" autocapitalize="off" spellcheck="false">
      <div class="dm-row">
        <button class="sidebtn" id="dmCancel" type="button">Cancel</button>
        <button class="dm-ok" id="dmSave" type="button">Set</button>
      </div>
    </div>
  </div>
</div>
)HTML";

    static const char kPart2[] = R"HTML(<script>
(function(){
  var T = "__TOKEN__";
  var app = document.getElementById("app"), video = document.getElementById("video"),
      stage = document.getElementById("stage"), flash = document.getElementById("flash"),
      shutter = document.getElementById("shutter"), fileInput = document.getElementById("fileInput"),
      fallback = document.getElementById("fallback"), fbMsg = document.getElementById("fbMsg"),
      drawerPill = document.getElementById("drawerPill"), pendingPill = document.getElementById("pendingPill"),
      banner = document.getElementById("banner"), bDot = document.getElementById("bDot"), bTxt = document.getElementById("bTxt"),
      zslider = document.getElementById("zslider"), torchBtn = document.getElementById("torchBtn"), bcBtn = document.getElementById("bcBtn");
  var stream = null, track = null, inFlight = 0, lastSeq = 0, zoomMin = 1, zoomMax = 4, curZoom = 1, hasHwZoom = false, torchOn = false, autoBc = false, bcBusy = false, lastBc = "", lastBcAt = 0;
  var audioCtx = null;
  var cueToast = document.getElementById("cueToast"), cueTimer = 0;
  function showCue(text) {
    if (!cueToast || !text) return;
    cueToast.textContent = text;
    cueToast.hidden = false;
    if (cueTimer) clearTimeout(cueTimer);
    cueTimer = setTimeout(function(){ cueToast.hidden = true; }, 2500);
  }
  function cueFor(d, st) {
    if (d && d.cue) return d.cue;
    if (st === "nomatch") return "Not recognized";
    if (st === "variant") return "Needs double check";
    if (st === "drawer") return "Drawer switched";
    return "New part added";
  }

  function beep(freqs, dur, type) {
    try {
      audioCtx = audioCtx || new (window.AudioContext || window.webkitAudioContext)();
      var now = audioCtx.currentTime;
      freqs.forEach(function(f, idx) {
        var o = audioCtx.createOscillator(), g = audioCtx.createGain();
        o.type = type || "sine"; o.frequency.value = f;
        g.gain.setValueAtTime(0.001, now + idx * (dur + 0.03));
        g.gain.linearRampToValueAtTime(0.18, now + idx * (dur + 0.03) + 0.01);
        g.gain.exponentialRampToValueAtTime(0.001, now + idx * (dur + 0.03) + dur);
        o.connect(g); g.connect(audioCtx.destination);
        o.start(now + idx * (dur + 0.03)); o.stop(now + idx * (dur + 0.03) + dur + 0.01);
      });
    } catch (e) {}
  }

  function photoBlink(cls) {
    var el = document.getElementById("photoBlink");
    if (!el) return;
    el.className = "";
    void el.offsetWidth;
    el.className = "on " + cls;
  }
  function edgeFlash(cls, dbl) {
    photoBlink(cls);
    app.className = "flash-" + cls;
    setTimeout(function() {
      app.className = "";
      if (dbl) { setTimeout(function() { app.className = "flash-" + cls; setTimeout(function(){ app.className = ""; }, 180); }, 90); }
    }, 180);
  }

  function setPending(n) {
    inFlight = Math.max(0, n);
    pendingPill.textContent = inFlight + " queued";
    pendingPill.className = inFlight > 0 ? "pill pending show" : "pill pending";
  }

  function applyDigitalZoom() {
    video.style.transform = (curZoom > 1.01) ? ("scale(" + curZoom.toFixed(2) + ")") : "";
  }

  function applyZoom(z) {
    curZoom = Math.max(zoomMin, Math.min(zoomMax, z));
    zslider.value = curZoom.toFixed(1);
    document.querySelectorAll(".zoombar .zbtn").forEach(function(b) {
      b.classList.toggle("active", Math.abs(parseFloat(b.dataset.z) - curZoom) < 0.25);
    });
    if (hasHwZoom && track && track.applyConstraints) {
      video.style.transform = "";
      try {
        var p = track.applyConstraints({ advanced: [{ zoom: curZoom }] });
        if (p && p.catch) p.catch(function(){ hasHwZoom = false; applyDigitalZoom(); });
      } catch (e) { hasHwZoom = false; applyDigitalZoom(); }
    } else {
      applyDigitalZoom();
    }
  }

  function sendUpload(blob, endpoint) {
    setPending(inFlight + 1);
    fetch("/s/" + T + endpoint, { method: "POST", headers: { "Content-Type": "image/jpeg" }, body: blob })
      .then(function(r) { if (!r.ok) throw new Error("http"); return r.json(); })
      .then(function(j) {
        renderColorSync(j);
        if (endpoint === "/drawer-scan" && j && !j.ok && j.error) {
          banner.className = "nomatch"; bTxt.textContent = j.error;
        }
      })
      .catch(function() { banner.className = "nomatch"; bTxt.textContent = "Upload failed — check Wi-Fi"; edgeFlash("nomatch", false); })
      .then(function() { setPending(inFlight - 1); });
  }

  var pendingEndpoint = "/upload";
  function capture(endpoint) {
    if (!video.videoWidth) { pendingEndpoint = endpoint || "/upload"; fileInput.click(); return; }
    flash.classList.add("on"); setTimeout(function(){ flash.classList.remove("on"); }, 110);
    var vw = video.videoWidth, vh = video.videoHeight;
    var cropZ = (!hasHwZoom && curZoom > 1.01) ? curZoom : 1;
    var sw = vw / cropZ, sh = vh / cropZ, sx = (vw - sw) / 2, sy = (vh - sh) / 2;
    var sc = Math.min(1, 1600 / Math.max(sw, sh));
    var c = document.createElement("canvas"); c.width = Math.round(sw * sc); c.height = Math.round(sh * sc);
    c.getContext("2d").drawImage(video, sx, sy, sw, sh, 0, 0, c.width, c.height);
    c.toBlob(function(b){ if (b) sendUpload(b, endpoint); }, "image/jpeg", 0.88);
  }

  function sendAction(act) {
    fetch("/s/" + T + "/api/action", {
      method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify({ action: act })
    }).then(function(r){ if (!r.ok) throw new Error("http"); return r.json(); }).then(function(j){
      if (!j || !j.ok) throw new Error("bad");
      if (j.activeDrawer) drawerPill.textContent = "Drawer: " + j.activeDrawer;
      if (act === "plus1") {
        banner.className = "matched"; bTxt.textContent = "+1 Qty applied"; edgeFlash("matched", false);
      } else if (act === "undo") {
        banner.className = "variant"; bTxt.textContent = "Last scan undone"; edgeFlash("variant", false);
      } else if (act === "nextDrawer") {
        banner.className = "drawer"; bTxt.textContent = "Active Drawer: " + (j.activeDrawer || "—"); edgeFlash("drawer", false);
      }
      if (navigator.vibrate) navigator.vibrate(25);
    }).catch(function(){
      banner.className = "nomatch"; bTxt.textContent = "Connection lost — retry"; edgeFlash("nomatch", false);
    });
  }
)HTML";

    static const char kPart3[] = R"HTML(
  function pollLastScan() {
    fetch("/s/" + T + "/api/last-scan").then(function(r){ return r.json(); }).then(function(d){
      if (!d || !d.ok) return;
      if (d.activeDrawer) drawerPill.textContent = "Drawer: " + d.activeDrawer;
      if (d.colorName && d.colorId !== undefined) activeColorId = d.colorId;
      renderColorSync(d);
      if (d.seq && d.seq !== lastSeq) {
        lastSeq = d.seq;
        var st = d.status || "matched";
        banner.className = st;
        bDot.style.background = d.colorHex || "#475569";
        if (st === "nomatch") {
          bTxt.textContent = "No LEGO part recognized — try again";
          edgeFlash("nomatch", false); beep([210, 155], 0.11, "sawtooth"); showCue(cueFor(d, st));
          if (navigator.vibrate) navigator.vibrate(140);
        } else if (st === "drawer") {
          bTxt.textContent = "Active Drawer: " + (d.activeDrawer || "—");
          edgeFlash("drawer", false); beep([523, 659, 784], 0.06, "sine"); showCue(cueFor(d, st));
          if (navigator.vibrate) navigator.vibrate([25, 30, 25]);
        } else if (st === "variant") {
          var pct = d.confidence ? (" " + Math.round(d.confidence * 100) + "%") : "";
          bTxt.textContent = "Check variant: " + (d.itemId || "") + " " + (d.colorName || "") + pct;
          edgeFlash("variant", true); beep([784, 523], 0.12, "triangle"); showCue(cueFor(d, st));
          if (navigator.vibrate) navigator.vibrate([45, 45, 60]);
        } else {
          bTxt.textContent = (d.itemId || "") + " " + (d.itemName || "") + (d.colorName ? (" · " + d.colorName) : "") + (d.qty ? (" · ×" + d.qty) : "");
          edgeFlash("matched", false); beep([1046], 0.07, "sine"); showCue(cueFor(d, st));
          if (navigator.vibrate) navigator.vibrate(35);
        }
      }
    }).catch(function(){});
  }

  // Pinch-to-zoom on viewfinder
  var pinchDist = 0, pinchStartZoom = 1;
  stage.addEventListener("touchstart", function(e) {
    if (e.touches.length === 2) {
      pinchDist = Math.hypot(e.touches[0].clientX - e.touches[1].clientX, e.touches[0].clientY - e.touches[1].clientY);
      pinchStartZoom = curZoom;
    }
  }, { passive: true });
  stage.addEventListener("touchmove", function(e) {
    if (e.touches.length === 2 && pinchDist > 0) {
      var d = Math.hypot(e.touches[0].clientX - e.touches[1].clientX, e.touches[0].clientY - e.touches[1].clientY);
      applyZoom(pinchStartZoom * (d / pinchDist));
    }
  }, { passive: true });

  document.querySelectorAll(".zoombar .zbtn").forEach(function(b) {
    b.addEventListener("click", function(){ applyZoom(parseFloat(b.dataset.z)); });
  });
  zslider.addEventListener("input", function(){ applyZoom(parseFloat(zslider.value)); });
  shutter.addEventListener("click", function(){ capture("/upload"); });
  document.getElementById("drawerScanBtn").addEventListener("click", function(){ capture("/drawer-scan"); });
  var drawerModal = document.getElementById("drawerModal"), drawerInput = document.getElementById("drawerInput");
  function closeDrawerModal() {
    drawerModal.hidden = true;
    drawerInput.blur();
    ensureCameraLive();
  }
  function submitDrawerModal() {
    var code = (drawerInput.value || "").trim();
    closeDrawerModal();
    if (code) {
      fetch("/s/" + T + "/set-drawer", { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify({ drawer: code }) })
        .then(function(r){ if (!r.ok) throw new Error("http"); return r.json(); })
        .then(function(j){
          if (!j || !j.ok) throw new Error("bad");
          drawerPill.textContent = "Drawer: " + (j.drawer || code);
          banner.className = "drawer"; bTxt.textContent = "Active Drawer: " + (j.drawer || code);
          edgeFlash("drawer", false);
        })
        .catch(function(){
          banner.className = "nomatch"; bTxt.textContent = "Failed to set drawer — retry"; edgeFlash("nomatch", false);
        });
    }
  }
  document.getElementById("manualDrawerBtn").addEventListener("click", function(){
    drawerInput.value = "";
    drawerModal.hidden = false;
    setTimeout(function(){ drawerInput.focus(); }, 20);
  });
  document.getElementById("dmCancel").addEventListener("click", closeDrawerModal);
  document.getElementById("dmSave").addEventListener("click", submitDrawerModal);
  drawerModal.addEventListener("click", function(e){ if (e.target === drawerModal) closeDrawerModal(); });
  drawerInput.addEventListener("keydown", function(e){
    if (e.key === "Enter") { e.preventDefault(); submitDrawerModal(); }
    else if (e.key === "Escape") { e.preventDefault(); closeDrawerModal(); }
  });
  document.getElementById("actPlus").addEventListener("click", function(){ sendAction("plus1"); });
  document.getElementById("actUndo").addEventListener("click", function(){ sendAction("undo"); });
  document.getElementById("actNext").addEventListener("click", function(){ sendAction("nextDrawer"); });

  torchBtn.addEventListener("click", function(){
    torchOn = !torchOn;
    torchBtn.classList.toggle("active", torchOn);
    if (track && track.applyConstraints) {
      try { track.applyConstraints({ advanced: [{ torch: torchOn }] }); } catch (e) {}
    }
  });

  // Continuous drawer BarcodeDetector (optional toggle; NEVER auto-snaps parts)
  var detector = ("BarcodeDetector" in window) ? new window.BarcodeDetector({ formats: ["code_128", "code_39", "qr_code"] }) : null;
  if (!detector) bcBtn.style.display = "none";
  bcBtn.addEventListener("click", function(){
    autoBc = !autoBc;
    bcBtn.textContent = autoBc ? "Barcode: ON" : "Barcode: OFF";
    bcBtn.classList.toggle("active", autoBc);
  });
  setInterval(function(){
    if (!autoBc || !detector || bcBusy || !video.videoWidth) return;
    bcBusy = true;
    detector.detect(video).then(function(codes){
      if (codes && codes.length && codes[0].rawValue) {
        var val = codes[0].rawValue.trim(), now = Date.now();
        if (val && (val !== lastBc || (now - lastBcAt) > 2500)) {
          lastBc = val; lastBcAt = now;
          fetch("/s/" + T + "/set-drawer", { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify({ drawer: val }) });
        }
      }
    }).catch(function(){}).then(function(){ bcBusy = false; });
  }, 600);

  // Bluetooth / volume-key shutter
  window.addEventListener("keydown", function(e){
    if (!drawerModal.hidden || (document.activeElement && (document.activeElement.tagName === "INPUT" || document.activeElement.tagName === "TEXTAREA"))) return;
    if (e.key === "Enter" || e.key === " " || e.key === "AudioVolumeUp" || e.key === "VolumeUp") {
      e.preventDefault();
      capture("/upload");
    }
  });

  fileInput.addEventListener("change", function(){
    var f = fileInput.files && fileInput.files[0];
    if (f) sendUpload(f, pendingEndpoint || "/upload");
    pendingEndpoint = "/upload";
    fileInput.value = "";
  });

  var camStarting = false, camDenied = false, retryCamBtn = document.getElementById("retryCamBtn");
  function stopStream() {
    if (stream) {
      try { stream.getTracks().forEach(function(t){ t.stop(); }); } catch (e) {}
    }
    stream = null; track = null;
  }
  function startCamera() {
    if (camStarting || camDenied) return;
    if (!(navigator.mediaDevices && navigator.mediaDevices.getUserMedia)) {
      fallback.hidden = false;
      fbMsg.textContent = "Live preview needs HTTPS — tap Take Photo or the gold shutter to scan.";
      return;
    }
    camStarting = true;
    stopStream();
    navigator.mediaDevices.getUserMedia({ video: { facingMode: { ideal: "environment" }, width: { ideal: 1920 }, height: { ideal: 1080 } }, audio: false })
      .then(function(s){
        camDenied = false;
        stream = s; video.srcObject = s; track = s.getVideoTracks()[0] || null;
        fallback.hidden = true;
        if (retryCamBtn) retryCamBtn.style.display = "none";
        if (track) {
          track.onended = function(){ if (!document.hidden && !camDenied) setTimeout(ensureCameraLive, 150); };
          track.onunmute = function(){ video.play().catch(function(){}); };
          if (track.getCapabilities) {
            var cap = track.getCapabilities();
            hasHwZoom = Boolean(cap && cap.zoom);
            if (hasHwZoom) { zoomMin = cap.zoom.min || 1; zoomMax = Math.min(8, cap.zoom.max || 4); zslider.min = zoomMin; zslider.max = zoomMax; }
            else { zoomMin = 1; zoomMax = 4; zslider.min = 1; zslider.max = 4; }
            if (cap.torch) torchBtn.style.display = "inline-block";
          }
          if (curZoom > zoomMin) applyZoom(curZoom);
          if (torchOn && track.applyConstraints) { try { track.applyConstraints({ advanced: [{ torch: true }] }); } catch (e) {} }
        }
        return video.play();
      })
      .catch(function(err){
        var name = err && err.name ? err.name : "";
        if (name === "NotAllowedError" || name === "PermissionDeniedError" || name === "NotFoundError") {
          camDenied = true;
          fbMsg.textContent = (name === "NotFoundError")
            ? "No live camera found — tap Take Photo below."
            : "Camera permission denied — tap Take Photo below.";
        } else {
          fbMsg.textContent = "Live camera unavailable. Tap Take Photo below.";
        }
        fallback.hidden = false;
        if (retryCamBtn && navigator.mediaDevices && navigator.mediaDevices.getUserMedia)
          retryCamBtn.style.display = "inline-block";
      })
      .then(function(){ camStarting = false; });
  }
  if (retryCamBtn) {
    retryCamBtn.addEventListener("click", function(){ camDenied = false; startCamera(); });
  }
  function ensureCameraLive() {
    if (document.hidden || camDenied || !(navigator.mediaDevices && navigator.mediaDevices.getUserMedia)) return;
    if (!stream || !track || track.readyState !== "live") { startCamera(); return; }
    if (video.srcObject !== stream) video.srcObject = stream;
    if (video.paused || video.ended) { video.play().catch(function(){ startCamera(); }); }
  }
  video.addEventListener("pause", function(){ if (!document.hidden) setTimeout(ensureCameraLive, 120); });
  document.addEventListener("visibilitychange", function(){ if (!document.hidden) setTimeout(ensureCameraLive, 150); });
  window.addEventListener("focus", function(){ setTimeout(ensureCameraLive, 150); });
  window.addEventListener("pageshow", function(){ setTimeout(ensureCameraLive, 150); });

  var colorBar = document.getElementById("colorBar"), colorPills = document.getElementById("colorPills"), lockBadge = document.getElementById("lockBadge");
  var activeColorId = -1;
  function renderColorSync(d) {
    if (!d) return;
    if (lockBadge) {
      var lk = d.lockedColor;
      if (lk && lk.shortName) { lockBadge.textContent = "\uD83D\uDD12 " + lk.shortName; lockBadge.classList.add("on"); }
      else { lockBadge.textContent = ""; lockBadge.classList.remove("on"); }
    }
    if (!colorBar || !colorPills || !d.topColors) return;
    var tops = d.topColors.slice(0, 4);
    colorPills.innerHTML = "";
    tops.forEach(function(c) {
      var b = document.createElement("button");
      b.type = "button";
      b.className = "cpill" + ((c.id === activeColorId) ? " active" : "");
      var dot = document.createElement("span"); dot.className = "cdot"; dot.style.background = c.hex || "#475569";
      var nm = document.createElement("span"); nm.className = "cn"; nm.textContent = c.shortName || c.name || "";
      b.appendChild(dot); b.appendChild(nm);
      b.addEventListener("click", function() { setPhoneColor(c.id); });
      colorPills.appendChild(b);
    });
    colorBar.classList.toggle("on", tops.length > 0);
  }
  function setPhoneColor(id) {
    fetch("/s/" + T + "/api/action", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "set_color", colorId: id })
    }).then(function(r){ if (!r.ok) throw new Error("http"); return r.json(); }).then(function(j){
      if (!j || !j.ok) throw new Error("bad");
      activeColorId = j.colorId;
      if (j.colorHex) bDot.style.background = j.colorHex;
      if (j.bannerText) { banner.className = "matched"; bTxt.textContent = j.bannerText; }
      renderColorSync(j);
      if (navigator.vibrate) navigator.vibrate(20);
    }).catch(function(){
      banner.className = "nomatch"; bTxt.textContent = "Color not applied - retry";
    });
  }
  startCamera();
  setInterval(pollLastScan, 450);
})();
</script></body></html>
)HTML";

    QByteArray html;
    html.reserve(sizeof(kPart1) + sizeof(kPart2) + sizeof(kPart3));
    html.append(kPart1);
    html.append(kPart2);
    html.append(kPart3);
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
    QHttpServerResponse handleLastScan(const QString &requestToken);
    QHttpServerResponse handleAction(const QString &requestToken, const QHttpServerRequest &request);
    bool tokenOk(const QString &requestToken) const { return !token.isEmpty() && (requestToken == token); }

    QString activeDrawer;
    QJsonObject lastScan;
    qint64 lastScanSeq = 0;
    QJsonObject colorSync;

    PhoneCameraServer *q;
    QHttpServer *http = nullptr;
    QTcpServer *tcp = nullptr;
    QString token;
    QHostAddress address;
    QString lastError;
    bool https = false;
    SelfSignedCert cachedCert;

    // release/v2.9 API + discovery
    bool autoAdd = false;
    QUdpSocket *discovery = nullptr;
    void startDiscovery();
    void stopDiscovery();
    void handleDiscoveryDatagrams();
    QString requestTokenFrom(const QHttpServerRequest &request) const;
    QHttpServerResponse handleApiV1Status(const QHttpServerRequest &request);
    QHttpServerResponse handleApiV1Snap(const QHttpServerRequest &request);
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

static QHttpServerResponse jsonObject(const QJsonObject &obj);
static void mergeColorSync(QJsonObject &obj, const QJsonObject &sync);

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
    QJsonObject obj { { u"ok"_qs, true } };
    mergeColorSync(obj, colorSync);
    return jsonObject(obj);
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


static void mergeColorSync(QJsonObject &obj, const QJsonObject &sync)
{
    obj.insert(u"topColors"_qs, sync.value(u"topColors"_qs).toArray());
    if (sync.contains(u"lockedColor"_qs))
        obj.insert(u"lockedColor"_qs, sync.value(u"lockedColor"_qs));
    else
        obj.insert(u"lockedColor"_qs, QJsonValue::Null);
    if (sync.contains(u"colorId"_qs))
        obj.insert(u"colorId"_qs, sync.value(u"colorId"_qs));
}

QHttpServerResponse PhoneCameraServerPrivate::handleStatus(const QString &requestToken)
{
    if (!tokenOk(requestToken))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
    QJsonObject obj { { u"ok"_qs, true }, { u"drawer"_qs, activeDrawer } };
    mergeColorSync(obj, colorSync);
    return jsonObject(obj);
}

QHttpServerResponse PhoneCameraServerPrivate::handleLastScan(const QString &requestToken)
{
    if (!tokenOk(requestToken))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
    QJsonObject obj = lastScan;
    obj.insert(u"ok"_qs, true);
    obj.insert(u"seq"_qs, lastScanSeq);
    obj.insert(u"activeDrawer"_qs, activeDrawer);
    mergeColorSync(obj, colorSync);
    return jsonObject(obj);
}

QHttpServerResponse PhoneCameraServerPrivate::handleAction(const QString &requestToken,
                                                           const QHttpServerRequest &request)
{
    if (!tokenOk(requestToken))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
    if (request.body().size() > 4096)
        return jsonError(QHttpServerResponder::StatusCode::PayloadTooLarge, "too large");
    const QJsonDocument doc = QJsonDocument::fromJson(request.body());
    const QString act = doc.object().value(u"action"_qs).toString().trimmed();
    const int colorId = doc.object().value(u"colorId"_qs).toInt(-1);
    if (act != u"plus1"_qs && act != u"undo"_qs && act != u"nextDrawer"_qs && act != u"set_color"_qs)
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "invalid action");
    if ((act == u"set_color"_qs) && (colorId < 0))
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "missing colorId");
    if (q->thread() == QThread::currentThread()) {
        emit q->actionRequested(act, colorId);
    } else {
        QMetaObject::invokeMethod(q, [server = q, act, colorId]() {
            emit server->actionRequested(act, colorId);
        }, Qt::BlockingQueuedConnection);
    }
    QJsonObject obj { { u"ok"_qs, true }, { u"action"_qs, act }, { u"activeDrawer"_qs, activeDrawer } };
    mergeColorSync(obj, colorSync);
    if (act == u"set_color"_qs) {
        obj.insert(u"colorId"_qs, colorSync.value(u"colorId"_qs).toInt(colorId));
        obj.insert(u"colorName"_qs, colorSync.value(u"colorName"_qs));
        obj.insert(u"colorHex"_qs, colorSync.value(u"colorHex"_qs));
        obj.insert(u"bannerText"_qs, colorSync.value(u"bannerText"_qs));
        const QJsonValue locked = colorSync.value(u"lockedColor"_qs);
        if (locked.isObject()) {
            obj.insert(u"lockedColorId"_qs, locked.toObject().value(u"id"_qs));
            obj.insert(u"lockedColorName"_qs, locked.toObject().value(u"name"_qs));
        } else {
            obj.insert(u"lockedColorId"_qs, QJsonValue::Null);
            obj.insert(u"lockedColorName"_qs, QJsonValue::Null);
        }
        if (colorSync.contains(u"ok"_qs))
            obj.insert(u"ok"_qs, colorSync.value(u"ok"_qs));
    }
    return jsonObject(obj);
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
    activeDrawer = code;
    if (q->thread() == QThread::currentThread()) {
        emit q->drawerCodeReceived(code);
    } else {
        QMetaObject::invokeMethod(q, [server = q, code]() {
            emit server->drawerCodeReceived(code);
        }, Qt::BlockingQueuedConnection);
    }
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


constexpr quint16 DiscoveryPort = 45829;
constexpr const char *DiscoveryProbe = "BRICKSTORE_CAM_DISCOVER";
constexpr const char *ApiAppVersion = "2.9.0";

QString PhoneCameraServerPrivate::requestTokenFrom(const QHttpServerRequest &request) const
{
    const QByteArray hdr = request.headers().value(QByteArrayLiteral("X-BrickStore-Token")).toByteArray().trimmed();
    if (!hdr.isEmpty())
        return QString::fromUtf8(hdr);
    const QUrlQuery query(request.query());
    return query.queryItemValue(u"token"_s);
}

QHttpServerResponse PhoneCameraServerPrivate::handleApiV1Status(const QHttpServerRequest &request)
{
    if (!tokenOk(requestTokenFrom(request)))
        return jsonError(QHttpServerResponder::StatusCode::Unauthorized, "invalid or missing token");
    QJsonObject obj {
        { u"ok"_qs, true },
        { u"apiVersion"_qs, 1 },
        { u"appVersion"_qs, QString::fromLatin1(ApiAppVersion) },
        { u"host"_qs, QHostInfo::localHostName() },
        { u"autoAdd"_qs, autoAdd },
        { u"activeDrawer"_qs, activeDrawer },
    };
    return jsonObject(obj);
}

QHttpServerResponse PhoneCameraServerPrivate::handleApiV1Snap(const QHttpServerRequest &request)
{
    if (!tokenOk(requestTokenFrom(request)))
        return jsonError(QHttpServerResponder::StatusCode::Unauthorized, "invalid or missing token");

    const QByteArray body = request.body();
    if (body.size() > MaxUploadBytes)
        return jsonError(QHttpServerResponder::StatusCode::PayloadTooLarge, "image too large");
    if (body.isEmpty())
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "empty body");

    const QByteArray contentType = request.headers().value(QByteArrayLiteral("Content-Type")).toByteArray();
    const QByteArray imageBytes = PhoneCameraServer::imageBytesFromBody(body, contentType);
    if (imageBytes.isEmpty())
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "no image in body");

    QBuffer buffer;
    buffer.setData(imageBytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    const QSize sz = reader.size();
    if (sz.isValid() && (qsizetype(sz.width()) * sz.height() > MaxImagePixels))
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "image too large");
    QImage image = reader.read();
    if (image.isNull())
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "not an image");

    // Same recognition pipeline as the existing phone page upload.
    QMetaObject::invokeMethod(q, [server = q, img = image]() {
        emit server->imageReceived(img);
    }, Qt::QueuedConnection);

    QJsonObject obj { { u"ok"_qs, true }, { u"queued"_qs, true } };
    mergeColorSync(obj, colorSync);
    return jsonObject(obj);
}

void PhoneCameraServerPrivate::startDiscovery()
{
    stopDiscovery();
    auto *sock = new QUdpSocket(q);
    if (!sock->bind(QHostAddress::AnyIPv4, DiscoveryPort,
                    QAbstractSocket::ShareAddress | QAbstractSocket::ReuseAddressHint)) {
        // Port busy (another instance or app): discovery is optional, never fail startup.
        delete sock;
        return;
    }
    discovery = sock;
    QObject::connect(sock, &QUdpSocket::readyRead, q, [this]() { handleDiscoveryDatagrams(); });
}

void PhoneCameraServerPrivate::stopDiscovery()
{
    if (discovery) {
        discovery->close();
        discovery->deleteLater();
        discovery = nullptr;
    }
}

void PhoneCameraServerPrivate::handleDiscoveryDatagrams()
{
    if (!discovery)
        return;
    while (discovery->hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(int(discovery->pendingDatagramSize()));
        QHostAddress sender;
        quint16 senderPort = 0;
        discovery->readDatagram(datagram.data(), datagram.size(), &sender, &senderPort);
        if (!datagram.trimmed().startsWith(DiscoveryProbe))
            continue;
        if (!q->isListening() || senderPort == 0)
            continue;
        const QByteArray reply = q->discoveryReply();
        discovery->writeDatagram(reply, sender, senderPort);
    }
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
    d->http->route(u"/s/<arg>/api/last-scan"_s, QHttpServerRequest::Method::Get,
                   [this](const QString &token, const QHttpServerRequest &) {
        return d->handleLastScan(token);
    });
    d->http->route(u"/s/<arg>/api/action"_s, QHttpServerRequest::Method::Post,
                   [this](const QString &token, const QHttpServerRequest &request) {
        return d->handleAction(token, request);
    });

    d->http->route(u"/api/v1/status"_s, QHttpServerRequest::Method::Get,
                   [this](const QHttpServerRequest &request) {
        return d->handleApiV1Status(request);
    });
    d->http->route(u"/api/v1/snap"_s, QHttpServerRequest::Method::Post,
                   [this](const QHttpServerRequest &request) {
        return d->handleApiV1Snap(request);
    });

    newSessionToken();
    d->startDiscovery();
    return true;
}

void PhoneCameraServer::stop()
{
    d->stopDiscovery();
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

void PhoneCameraServer::setColorSync(const QJsonObject &sync)
{
    d->colorSync = sync;
}

QJsonObject PhoneCameraServer::colorSync() const
{
    return d->colorSync;
}

void PhoneCameraServer::setLastScanFeedback(const QJsonObject &feedback)
{
    d->lastScan = feedback;
    ++d->lastScanSeq;
}

QJsonObject PhoneCameraServer::lastScanFeedback() const
{
    QJsonObject obj = d->lastScan;
    obj.insert(u"seq"_qs, d->lastScanSeq);
    obj.insert(u"activeDrawer"_qs, d->activeDrawer);
    return obj;
}

QString PhoneCameraServer::lastError() const
{
    return d->lastError;
}


void PhoneCameraServer::setAutoAddEnabled(bool on)
{
    d->autoAdd = on;
}

bool PhoneCameraServer::autoAddEnabled() const
{
    return d->autoAdd;
}

bool PhoneCameraServer::isDiscoveryActive() const
{
    return d->discovery && (d->discovery->state() == QAbstractSocket::BoundState);
}

quint16 PhoneCameraServer::discoveryPort() const
{
    return isDiscoveryActive() ? d->discovery->localPort() : quint16(0);
}

quint16 PhoneCameraServer::defaultDiscoveryPort()
{
    return 45829;
}

QByteArray PhoneCameraServer::discoveryReply() const
{
    QJsonObject obj {
        { u"service"_qs, u"brickstore-cam"_qs },
        { u"apiVersion"_qs, 1 },
        { u"appVersion"_qs, u"2.9.0"_qs },
        { u"host"_qs, QHostInfo::localHostName() },
        { u"port"_qs, (d->tcp && d->tcp->isListening()) ? int(d->tcp->serverPort()) : 0 },
        { u"https"_qs, isHttps() },
    };
    // Security: never include the pairing token here.
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

QByteArray PhoneCameraServer::imageBytesFromBody(const QByteArray &body, const QByteArray &contentType)
{
    const QByteArray ct = contentType.toLower();
    if (!ct.startsWith("multipart/"))
        return body;

    const int bIdx = ct.indexOf("boundary=");
    if (bIdx < 0)
        return {};
    QByteArray boundary = contentType.mid(bIdx + 9).trimmed();
    if (boundary.startsWith('"') && boundary.endsWith('"') && boundary.size() >= 2)
        boundary = boundary.mid(1, boundary.size() - 2);
    if (boundary.isEmpty())
        return {};
    const QByteArray delim = "--" + boundary;

    qsizetype pos = body.indexOf(delim);
    while (pos >= 0) {
        const qsizetype partStart = pos + delim.size();
        if (body.mid(partStart, 2) == "--")
            break;
        const qsizetype next = body.indexOf(delim, partStart);
        const qsizetype partEnd = (next < 0) ? body.size() : next;
        QByteArray part = body.mid(partStart, partEnd - partStart);
        qsizetype sep = part.indexOf("\r\n\r\n");
        qsizetype sepLen = 4;
        if (sep < 0) {
            sep = part.indexOf("\n\n");
            sepLen = 2;
        }
        if (sep >= 0) {
            const QByteArray partHeaders = part.left(sep).toLower();
            QByteArray data = part.mid(sep + sepLen);
            if (data.endsWith("\r\n"))
                data.chop(2);
            else if (data.endsWith("\n"))
                data.chop(1);
            const bool looksImage = partHeaders.contains("image/")
                || data.startsWith("\xFF\xD8\xFF") || data.startsWith("\x89PNG");
            if (looksImage && !data.isEmpty())
                return data;
        }
        pos = next;
    }
    return {};
}

} // namespace Scanner

#include "moc_phonecamera.cpp"

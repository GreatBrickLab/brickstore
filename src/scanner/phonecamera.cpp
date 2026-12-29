// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QRegularExpression>
#include <QHttpHeaders>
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
#include <QFuture>
#include <QPromise>
#include <QTimer>
#include <QHash>
#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QProcess>
#include <QTemporaryDir>
#include <QtEndian>

#include <array>
#include <utility>
#include <functional>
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
#include "core.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QVector>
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

QByteArray pageHtml(const QString &token, bool fast)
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
#colorBar{display:none;align-items:center;gap:6px;position:absolute;left:8px;right:8px;top:8px;z-index:6;margin:0;min-width:0;padding:6px;border-radius:12px;background:rgba(13,17,23,.28)}
#colorBar.on{display:flex;touch-action:pan-x}
#colorPills{display:flex;gap:9px;flex:1;min-width:0;justify-content:flex-start;overflow-x:auto;overflow-y:hidden;padding:4px;margin:-4px 0;scrollbar-width:none;-webkit-overflow-scrolling:touch;touch-action:pan-x;overscroll-behavior-x:contain;scroll-padding-left:4px;scroll-snap-type:x proximity}
#colorPills::-webkit-scrollbar{display:none}
#colorPills .cpill.swatch{scroll-snap-align:start;touch-action:pan-x;flex:0 0 42px;width:42px;height:42px;min-width:42px;min-height:42px;padding:0;border-radius:9px;border:1px solid rgba(127,127,127,.8);font-size:11px;font-weight:800;text-transform:lowercase;text-shadow:none}
#colorPills .cpill.swatch.active{box-shadow:0 0 0 2px #fff,0 0 0 4px #22c55e;outline:none}
#colorBar .cpill.more{margin-left:auto;flex:0 0 auto}
.cpill{flex:1 1 0;min-width:0;min-height:42px;border-radius:10px;border:1px solid rgba(255,255,255,.45);background:rgba(13,17,23,.38);color:#fff;text-shadow:0 1px 2px rgba(0,0,0,.85);font-size:11px;font-weight:700;display:flex;align-items:center;justify-content:center;gap:5px;padding:4px 4px;overflow:hidden}
.cpill .cdot{width:16px;height:16px;border-radius:50%;border:1px solid rgba(255,255,255,.4);flex:0 0 auto}
.cpill .cn{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.cpill.active{border-color:#22c55e;box-shadow:0 0 0 1px #22c55e inset;background:rgba(17,38,27,.48)}
#banner{margin:6px 10px 0;padding:8px 10px;border-radius:10px;background:#161b22;border:1px solid #30363d;font-size:13px;display:flex;align-items:center;gap:8px;min-height:38px}
#banner .dot{width:14px;height:14px;border-radius:4px;border:1px solid rgba(255,255,255,.35);flex:0 0 auto;background:#475569}
#bImg{display:block;width:52px;height:52px;min-width:52px;object-fit:contain;object-position:center;border-radius:8px;background:#0d1117;flex:0 0 52px}
#bImg.photo-fallback{object-fit:cover}
#bImg[hidden]{display:none}
#banner .txt{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;font-weight:600}
#banner .bname{display:-webkit-box;-webkit-box-orient:vertical;-webkit-line-clamp:2;line-clamp:2;overflow:hidden;white-space:normal;overflow-wrap:anywhere;line-height:1.25}
#banner .bmeta{display:block;margin-top:2px;white-space:normal;overflow-wrap:anywhere;line-height:1.25}
#banner.matched{border-color:#22c55e;background:#11261b}
#banner.variant{border-color:#EEAC28;background:#2b2416;color:#fde68a}
#banner.nomatch{border-color:#ef4444;background:#2a1416;color:#fca5a5}
#banner.drawer{border-color:#38bdf8;background:#0e2533;color:#bae6fd}
#cueToast{position:fixed;left:50%;top:45%;transform:translateX(-50%);z-index:30;pointer-events:none;background:#0d1117;color:#f8fafc;border:1px solid #EEAC28;border-radius:10px;padding:5px 12px;font-size:14px;font-weight:700;max-width:90%;text-align:center;box-shadow:0 4px 12px rgba(0,0,0,.45)}
#cueToast[hidden]{display:none}
.stage{flex:1;min-height:0;position:relative;overflow:hidden;background:#000;margin:0;border-radius:0;touch-action:pan-x}
#video{position:absolute;left:0;top:0;right:0;bottom:0;display:block;width:100%;height:100%;min-width:0;max-width:none;max-height:none;object-fit:cover;object-position:center center;margin:0}
#video{touch-action:none;transform-origin:center center;transition:transform .08s ease-out}
#scanBox{position:absolute;z-index:3;border:2px solid #22c55e;border-radius:8px;pointer-events:none;box-sizing:border-box}
#scanBox.guide{border:1px solid rgba(34,197,94,.85);border-radius:12px;background:transparent;transition:none;animation:none}
#scanBox.guide::before,#scanBox.guide::after{content:"";position:absolute;inset:-2px;pointer-events:none;box-sizing:border-box}
#scanBox.guide::before{border-top:4px solid #22c55e;border-left:4px solid #22c55e;border-radius:13px;clip-path:polygon(0 0,28px 0,28px 6px,6px 6px,6px 28px,0 28px)}
#scanBox.guide::after{border-bottom:4px solid #22c55e;border-right:4px solid #22c55e;border-radius:13px;clip-path:polygon(100% 100%,calc(100% - 28px) 100%,calc(100% - 28px) calc(100% - 6px),calc(100% - 6px) calc(100% - 6px),calc(100% - 6px) calc(100% - 28px),100% calc(100% - 28px))}
#bImgWrap{position:relative;display:none;flex:0 0 52px;width:52px;height:52px}
#bImgWrap.on{display:block}
)HTML";

    static const char kPart2[] = R"HTML(#bImgWrap #bImg{width:52px;height:52px}
#partsHint{position:absolute;left:0;right:0;bottom:0;font-size:9px;line-height:12px;font-weight:800;text-align:center;color:#fff;background:rgba(13,17,23,.72);border-radius:0 0 8px 8px;pointer-events:none}
#drawerWarn{margin:4px 10px 0;padding:4px 10px;border-radius:8px;font-size:12px;font-weight:700;color:#fde68a;background:#2b2416;border:1px solid #EEAC28}
#drawerWarn[hidden]{display:none}
#partsSheet{position:fixed;inset:0;background:rgba(0,0,0,.45);display:flex;align-items:flex-end;justify-content:center;padding:14px;z-index:22}
#partsSheet[hidden]{display:none}
.ps-row{display:flex;align-items:center;gap:10px;padding:6px 8px;border-radius:10px;border:1px solid rgba(255,255,255,.18);background:rgba(255,255,255,.07);color:#fff}
.ps-row img{width:44px;height:44px;object-fit:contain;border-radius:6px;background:#0d1117;flex:0 0 44px}
.ps-main{flex:1;min-width:0}
.ps-id{font-weight:800;font-size:13px}
.ps-name{font-size:12px;opacity:.85;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.ps-col{font-size:11px;opacity:.75}
.ps-qty{font-weight:800;font-size:13px;flex:0 0 auto}
.ps-price{font-weight:700;font-size:13px;min-width:64px;text-align:right;flex:0 0 auto}
#partsTotal{display:flex;justify-content:space-between;font-weight:800;font-size:14px;padding:6px 8px 0;border-top:1px solid rgba(255,255,255,.2);color:#fff}
#partsList{overflow-y:auto;-webkit-overflow-scrolling:touch;display:flex;flex-direction:column;gap:6px;min-height:0}
#scanBox .guide-corner{display:none;position:absolute;width:28px;height:28px;box-sizing:border-box;pointer-events:none;border:0 solid #22c55e}
#scanBox.guide .guide-corner{display:block}
#scanBox .guide-corner.tr{top:-2px;right:-2px;border-top-width:4px;border-right-width:4px;border-top-right-radius:13px}
#scanBox .guide-corner.bl{bottom:-2px;left:-2px;border-bottom-width:4px;border-left-width:4px;border-bottom-left-radius:13px}
#scanBox[hidden]{display:none}
#flash{position:absolute;inset:0;background:#fff;opacity:0;pointer-events:none;transition:opacity .12s}
#photoBlink{position:absolute;inset:10px;border:5px solid transparent;border-radius:14px;pointer-events:none;z-index:4;opacity:0}
#photoBlink.on{animation:photoBlinkPulse .7s ease-in-out 2}
#photoBlink.matched{border-color:#22c55e}
#photoBlink.variant{border-color:#EEAC28}
#photoBlink.nomatch{border-color:#ef4444}
#photoBlink.drawer{border-color:#38bdf8}
@keyframes photoBlinkPulse{0%,100%{opacity:0}35%,65%{opacity:1}}
#flash.on{opacity:.55}
.zoombar{display:flex;align-items:center;gap:6px;position:absolute;left:8px;right:8px;bottom:8px;z-index:6;padding:6px 8px;border-radius:12px;background:rgba(13,17,23,.30)}
.zbtn{background:#21262d;color:#c9d1d9;border:1px solid #373e47;border-radius:8px;min-height:40px;padding:6px 11px;font-size:13px;font-weight:700}
.zoombar .zbtn{background:rgba(13,17,23,.40);color:#fff;border-color:rgba(255,255,255,.4);text-shadow:0 1px 2px rgba(0,0,0,.85)}
.zoombar .zbtn.active{background:rgba(11,91,117,.55);color:#fff;border-color:#38bdf8}
.zbtn.active{background:#0b5b75;color:#fff;border-color:#38bdf8}
#zslider{flex:1;min-height:40px;accent-color:#EEAC28}
.actions{display:flex;gap:8px;padding:6px 10px;background:#161b22;border-top:1px solid #30363d}
.abtn{flex:1;min-height:44px;background:#21262d;color:#e6edf3;border:1px solid #373e47;border-radius:10px;padding:10px 6px;font-size:13px;font-weight:700}
.abtn.on{background:#0b5b75;border-color:#38bdf8;color:#fff}
.controls{display:flex;align-items:center;justify-content:space-between;gap:12px;padding:8px 16px calc(10px + env(safe-area-inset-bottom));background:#161b22}
#shutter{width:68px;height:68px;border-radius:50%;border:4px solid #fff;background:#EEAC28;box-shadow:0 0 0 3px #161b22,0 4px 16px rgba(0,0,0,.5)}
#shutter:active{transform:scale(.93)}
.sidebtn{min-height:44px;background:#21262d;color:#e6edf3;border:1px solid #373e47;border-radius:10px;padding:10px 14px;font-size:13px;font-weight:700;min-width:94px;text-align:center}
#fallback{position:absolute;inset:0;z-index:7;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:12px;padding:20px;text-align:center;background:#0d1117}
#fallback[hidden]{display:none}
#drawerMenu{position:fixed;inset:0;background:rgba(0,0,0,.55);display:flex;align-items:flex-end;justify-content:center;padding:18px;z-index:19}
#drawerMenu[hidden]{display:none}
.drawer-sheet{width:100%;max-width:360px;background:#161b22;border:1px solid #373e47;border-radius:14px;padding:12px;display:flex;flex-direction:column;gap:8px}
.drawer-sheet button{min-height:48px}
#drawerMenuCancel{background:#21262d}
#drawerModal{position:fixed;inset:0;background:rgba(0,0,0,.68);display:flex;align-items:center;justify-content:center;padding:18px;z-index:20}
#drawerModal[hidden]{display:none}
.dm-card{width:100%;max-width:320px;background:#161b22;border:1px solid #373e47;border-radius:14px;padding:16px;display:flex;flex-direction:column;gap:10px}
.dm-title{font-size:15px;font-weight:700;color:#f8fafc}
#drawerInput{width:100%;padding:10px 12px;border-radius:8px;border:1px solid #373e47;background:#0d1117;color:#f8fafc;font-size:16px;outline:none}
#drawerInput:focus{border-color:#EEAC28}
.dm-row{display:flex;gap:8px;justify-content:flex-end}
.dm-ok{background:#EEAC28;color:#0d1117;border:1px solid #EEAC28;border-radius:8px;padding:8px 16px;font-size:13px;font-weight:800}

/* glass strip + approved phone additions */
.glass{-webkit-backdrop-filter:blur(14px) saturate(1.3);backdrop-filter:blur(14px) saturate(1.3);background:rgba(13,17,23,.34);border:1px solid rgba(255,255,255,.28)}
)HTML";

    static const char kPart3[] = R"HTML(#glassStrip{display:flex;align-items:center;gap:8px;flex:0 0 auto;overflow-x:auto;overflow-y:hidden;scroll-snap-type:x proximity;-webkit-overflow-scrolling:touch;scrollbar-width:none;padding:8px 10px calc(8px + env(safe-area-inset-bottom));background:#161b22;border-top:1px solid #30363d}
#glassStrip::-webkit-scrollbar{display:none}
.gbtn{flex:0 0 auto;scroll-snap-align:start;min-height:46px;min-width:76px;padding:8px 16px;border-radius:12px;color:#fff;font-size:13px;font-weight:700;text-shadow:0 1px 2px rgba(0,0,0,.85);background:rgba(255,255,255,.10);-webkit-backdrop-filter:blur(14px) saturate(1.3);backdrop-filter:blur(14px) saturate(1.3);border:1px solid rgba(255,255,255,.32)}
.gbtn:active{background:rgba(255,255,255,.22)}
.gbtn.on,.gbtn.active{background:rgba(11,91,117,.55);border-color:#38bdf8}
.gbtn[hidden]{display:none}
#drawerBtn.gbtn{border-color:rgba(238,172,40,.7);color:#fde68a}
.gcount{flex:0 0 auto;scroll-snap-align:start;align-self:center;padding:6px 10px;border-radius:999px;font-size:12px;font-weight:600;color:#e6edf3;white-space:nowrap;text-shadow:0 1px 2px rgba(0,0,0,.85);background:rgba(255,255,255,.06);border:1px solid rgba(255,255,255,.18)}
#drawerTag{position:absolute;left:8px;top:72px;z-index:6;padding:4px 10px;border-radius:999px;font-size:12px;font-weight:800;color:#fde68a;text-shadow:0 1px 2px rgba(0,0,0,.85);pointer-events:none;max-width:60%;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.cpill.more{flex:0 0 auto;min-width:52px;padding:4px 8px}
#matchChips{position:absolute;left:8px;right:8px;bottom:62px;z-index:6;display:flex;align-items:center;gap:6px;padding:5px 6px;border-radius:12px;overflow-x:auto;overflow-y:hidden;scrollbar-width:none;touch-action:pan-x;-webkit-overflow-scrolling:touch;overscroll-behavior-x:contain}
#matchChips[hidden]{display:none}
#matchChips::-webkit-scrollbar{display:none}
#matchChips .mlbl{flex:0 0 auto;font-size:10px;font-weight:800;color:#fde68a;letter-spacing:.04em;text-shadow:0 1px 2px rgba(0,0,0,.85)}
.mchip{flex:0 0 auto;display:flex;align-items:center;gap:6px;min-height:46px;max-width:150px;padding:3px 8px 3px 3px;border-radius:10px;border:1px solid rgba(255,255,255,.45);background:rgba(13,17,23,.42);color:#fff;font-size:11px;font-weight:700;text-shadow:0 1px 2px rgba(0,0,0,.85)}
.mchip img{width:40px;height:40px;object-fit:contain;border-radius:7px;background:rgba(255,255,255,.85);flex:0 0 auto}
.mchip img.noimg{visibility:hidden}
.mchip .mt{display:flex;flex-direction:column;align-items:flex-start;min-width:0;line-height:1.15}
.mchip .mn{max-width:92px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;font-weight:600;opacity:.9}
.mchip.active{border-color:#22c55e;box-shadow:0 0 0 1px #22c55e inset}
#colorSheet{position:fixed;inset:0;background:rgba(0,0,0,.45);display:flex;align-items:flex-end;justify-content:center;padding:14px;z-index:21}
#colorSheet[hidden]{display:none}
.cs-card{width:100%;max-width:420px;max-height:72dvh;display:flex;flex-direction:column;gap:8px;border-radius:16px;padding:12px;background:rgba(22,27,34,.62);-webkit-backdrop-filter:blur(18px) saturate(1.3);backdrop-filter:blur(18px) saturate(1.3);border:1px solid rgba(255,255,255,.28)}
.cs-head{display:flex;align-items:center;justify-content:space-between;gap:8px;color:#f8fafc;font-size:15px;font-weight:800}
.cs-head button{min-height:44px;min-width:72px}
#colorList{overflow-y:auto;-webkit-overflow-scrolling:touch;display:flex;flex-direction:column;gap:6px;min-height:0}
.crow{display:flex;align-items:center;gap:10px;min-height:46px;padding:6px 10px;border-radius:10px;border:1px solid rgba(255,255,255,.22);background:rgba(255,255,255,.08);color:#fff;font-size:14px;font-weight:600;text-align:left}
.crow .cdot{width:20px;height:20px;border-radius:50%;border:1px solid rgba(255,255,255,.45);flex:0 0 auto}
.crow .cn{flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.crow .cs{font-size:11px;opacity:.75;font-weight:600}
.crow.active{border-color:#22c55e;box-shadow:0 0 0 1px #22c55e inset;background:rgba(17,38,27,.55)}
#banner.added-flash{animation:addedFlash .6s ease-out 1}
@keyframes addedFlash{0%{box-shadow:0 0 0 0 rgba(34,197,94,.0);filter:brightness(1)}30%{box-shadow:0 0 0 4px rgba(34,197,94,.85);filter:brightness(1.6)}100%{box-shadow:0 0 0 0 rgba(34,197,94,0);filter:brightness(1)}}
</style></head><body>
<div id="app">
  <div class="top">
    <span class="pill pending" id="pendingPill">0 queued</span>
    <span class="pill lock" id="lockBadge"></span>
    <span class="spacer"></span>
    <button class="zbtn" id="sendPhotoBtn" type="button" hidden>Send Photo</button>
    <button class="zbtn" id="bcBtn">Barcode: OFF</button>
  </div>
  <div id="banner"><span id="bImgWrap"><img id="bImg" alt="" hidden><span id="partsHint" hidden>Parts</span></span><span class="dot" id="bDot"></span><span class="txt" id="bTxt">Ready — tap the picture to scan</span></div>
  <div id="cueToast" hidden role="status" aria-live="polite"></div>
  <div id="drawerWarn" role="status" hidden></div>
  <div class="stage" id="stage">
    <video id="video" playsinline autoplay muted></video>
    <div id="scanBox" aria-hidden="true" hidden><i class="guide-corner tr"></i><i class="guide-corner bl"></i></div>
    <div id="colorBar"><div id="colorPills"></div></div>
    <div id="drawerTag" class="glass" aria-live="polite">Drawer —</div>
    <div id="flash"></div>
    <div id="photoBlink" aria-hidden="true"></div>
    <div id="fallback" hidden>
      <div id="fbMsg">Tap Take Photo to scan a part.</div>
      <label class="sidebtn" for="fileInput">Take Photo</label>
      <button class="zbtn" id="retryCamBtn" type="button" style="display:none">Retry Live Camera</button>
      <input id="fileInput" type="file" accept="image/*" capture="environment" style="display:none">
    </div>
    <div id="matchChips" class="glass" hidden role="group" aria-label="Other matches"></div>
)HTML";

    static const char kPart4[] = R"HTML(    <div class="zoombar" id="zoomBar">
      <button class="zbtn active" data-z="1">1&times;</button>
      <button class="zbtn" data-z="2">2&times;</button>
      <button class="zbtn" data-z="3">3&times;</button>
      <input id="zslider" type="range" min="1" max="4" step="0.1" value="1">
    </div>
  </div>
  <div id="glassStrip" role="toolbar" aria-label="Scan actions">
    <button class="gbtn" id="drawerBtn" type="button" aria-haspopup="dialog">Drawer</button>
    <button class="gbtn" id="torchBtn" type="button" aria-pressed="false" hidden>Flashlight</button>
    <button class="gbtn" id="actPlus" type="button">+1 Qty</button>
    <button class="gbtn" id="actUndo" type="button">Undo</button>
    <span class="gcount" id="sessionCount" aria-live="off">__DOCLOTS__</span>
  </div>
  <div id="drawerMenu" hidden>
    <div class="drawer-sheet" role="dialog" aria-label="Drawer">
      <button class="sidebtn" id="drawerScanBtn" type="button">Scan Drawer</button>
      <button class="sidebtn" id="manualDrawerBtn" type="button">Set Drawer</button>
      <button class="sidebtn" id="actNext" type="button">Next Drawer</button>
      <button class="sidebtn" id="drawerMenuCancel" type="button">Cancel</button>
    </div>
  </div>
  <div id="colorSheet" hidden>
    <div class="cs-card" role="dialog" aria-modal="true" aria-label="All colors">
      <div class="cs-head"><span>Colors</span><button class="gbtn" id="colorSheetClose" type="button">Close</button></div>
      <div id="colorList" role="listbox" aria-label="Colors"></div>
    </div>
  </div>
  <div id="partsSheet" hidden>
    <div class="cs-card" role="dialog" aria-modal="true" aria-label="Parts">
      <div class="cs-head"><span id="partsTitle">Parts</span><button class="gbtn" id="partsSheetClose" type="button">Close</button></div>
      <div id="partsList"></div>
      <div id="partsTotal"><span>Total</span><span id="partsTotalValue"></span></div>
    </div>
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
<script>
(function(){
  var T = "__TOKEN__";
  var app = document.getElementById("app"), video = document.getElementById("video"),
      stage = document.getElementById("stage"), flash = document.getElementById("flash"),
      shutter = document.getElementById("shutter"), fileInput = document.getElementById("fileInput"),
      fallback = document.getElementById("fallback"), fbMsg = document.getElementById("fbMsg"),
      pendingPill = document.getElementById("pendingPill"),
      banner = document.getElementById("banner"), bDot = document.getElementById("bDot"), bTxt = document.getElementById("bTxt"),
      zslider = document.getElementById("zslider"), torchBtn = document.getElementById("torchBtn"), bcBtn = document.getElementById("bcBtn");
  var drawerTag = document.getElementById("drawerTag");
  function setDrawerLabel(name) {
    var n = (name === undefined || name === null || name === "") ? "" : String(name);
    if (drawerTag) drawerTag.textContent = "Drawer " + (n || "—");
  }
  var stream = null, track = null, inFlight = 0, lastSeq = 0, zoomMin = 1, zoomMax = 4, curZoom = 1, hasHwZoom = false, torchOn = false, autoBc = false, bcBusy = false, lastBc = "", lastBcAt = 0;
  var audioCtx = null;
  var cueToast = document.getElementById("cueToast"), cueTimer = 0;
  function showCue(text) {
    if (!cueToast || !text) return;
    cueToast.textContent = text;
    cueToast.hidden = false;
    var cb = document.getElementById("colorBar"), dt = document.getElementById("drawerTag");
    var below = stage ? stage.getBoundingClientRect().top : 0;
    [cb, dt].forEach(function(el) {
      if (el) {
        var r = el.getBoundingClientRect();
        if (r.height) below = Math.max(below, r.bottom);
      }
    });
    cueToast.style.top = Math.round(below + 8) + "px";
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
)HTML";

    static const char kPart5[] = R"HTML(    pendingPill.textContent = inFlight + " queued";
    pendingPill.className = inFlight > 0 ? "pill pending show" : "pill pending";
  }

  function applyDigitalZoom() {
    video.style.transform = (curZoom > 1.01) ? ("scale(" + curZoom.toFixed(2) + ")") : "";
    layoutCamera();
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

  var scanBox = document.getElementById("scanBox");
  function coverRect(iw, ih, W, H) {
    var scale = Math.max(W / iw, H / ih);
    var w = iw * scale, h = ih * scale;
    return { x: (W - w) / 2, y: (H - h) / 2, w: w, h: h };
  }
  var lastGuideLayout = "";
  function layoutCamera() {
    var W = stage.clientWidth, H = stage.clientHeight;
    if (!W || !H) return;
    var showing = cameraShowing();
    var key = W + ":" + H + ":" + guideScale + ":" + showing;
    if (key === lastGuideLayout) return;
    lastGuideLayout = key;
    video.style.width = "100%";
    video.style.height = "100%";
    video.style.objectFit = "cover";
    layoutLiveBox(W, H);
  }
  var guideStorageKey = "brickstore.centerGuideSize";
  var guideScale = 0.62;
  function clampGuide(v) { return Math.max(0.25, Math.min(0.90, v)); }
  try {
    var savedGuide = parseFloat(localStorage.getItem(guideStorageKey));
    if (isFinite(savedGuide)) guideScale = clampGuide(savedGuide);
  } catch (e) {}
  function setGuideScale(v) {
    guideScale = clampGuide(v);
    layoutCamera();
  }
  function saveGuideScale() {
    try { localStorage.setItem(guideStorageKey, String(guideScale)); } catch (e) {}
  }
  function cameraShowing() {
    return !!(video.videoWidth && stream && !document.hidden);
  }
  function layoutLiveBox(W, H) {
    if (!cameraShowing()) { scanBox.hidden = true; return; }
    var size = Math.min(W, H) * guideScale;
    scanBox.classList.add("guide");
    scanBox.style.left = ((W - size) / 2) + "px";
    scanBox.style.top = ((H - size) / 2) + "px";
    scanBox.style.width = size + "px";
    scanBox.style.height = size + "px";
    scanBox.hidden = false;
  }
  function centerGuideRegion(vw, vh, zoom) {
    var W = stage.clientWidth, H = stage.clientHeight;
    if (!W || !H) return null;
    var size = Math.min(W, H) * guideScale;
    var half = size * (0.5 + 0.08);
    var c = coverRect(vw, vh, W, H);
    function vx(x) { return (((x - W / 2) / zoom + W / 2 - c.x) / c.w) * vw; }
    function vy(y) { return (((y - H / 2) / zoom + H / 2 - c.y) / c.h) * vh; }
    return { left: vx(W / 2 - half), top: vy(H / 2 - half),
             right: vx(W / 2 + half), bottom: vy(H / 2 + half) };
  }

)HTML";

    static const char kPart6[] = R"HTML(  // Full frames are retained only for a retry or for the multi-part scanner.
  var fastPhoneScans = __FAST_SCANS__;
  var scanPageId = Date.now().toString(36) + Math.random().toString(36).slice(2, 10);
  var scanCounter = 0, retainedFrames = {}, retainedOrder = [];
  var scanTimings = {}, pollRevision = -1, pollBusy = false, pollAgain = false, pollTimer = 0;
  video.addEventListener("loadedmetadata", function(){ layoutCamera(); });
  video.addEventListener("resize", layoutCamera);
  video.addEventListener("playing", function(){ layoutCamera(); });
  window.addEventListener("resize", layoutCamera);
  window.addEventListener("orientationchange", function(){ layoutCamera(); setTimeout(layoutCamera, 250); });
  if (window.visualViewport) window.visualViewport.addEventListener("resize", layoutCamera);
  if (window.ResizeObserver) new ResizeObserver(layoutCamera).observe(stage);

  function releaseFrame(id) {
    var f = retainedFrames[id];
    if (f) { f.width = 0; f.height = 0; delete retainedFrames[id]; }
    var i = retainedOrder.indexOf(id);
    if (i >= 0) retainedOrder.splice(i, 1);
  }
  function retainFrame(id, canvas) {
    retainedFrames[id] = canvas;
    retainedOrder.push(id);
    while (retainedOrder.length > 4) releaseFrame(retainedOrder[0]);
    setTimeout(function(){ releaseFrame(id); }, 30000);
  }

  function refreshScanSoon() {
    if (pollBusy) { pollAgain = true; return; }
    if (pollTimer) clearTimeout(pollTimer);
    pollTimer = 0;
    pollLastScan();
  }

  function receiveUploadResult(j) {
    if (!j) return;
    if (j.result) {
      renderScanData(j.result);
      refreshScanSoon();
    }
    if (j.needFullFrame) requestFullFrame(j.needFullFrame);
  }

  function requestFullFrame(req) {
    var id = req.id, canvas = retainedFrames[id];
    if (!canvas) return;
    delete retainedFrames[id];
    var idx = retainedOrder.indexOf(id);
    if (idx >= 0) retainedOrder.splice(idx, 1);
    var out = canvas;
    if (!req.multipart && Math.max(canvas.width, canvas.height) > 1024) {
      var scale = 1024 / Math.max(canvas.width, canvas.height);
      out = document.createElement("canvas");
      out.width = Math.round(canvas.width * scale);
      out.height = Math.round(canvas.height * scale);
      out.getContext("2d").drawImage(canvas, 0, 0, out.width, out.height);
      canvas.width = 0; canvas.height = 0;
    }
    out.toBlob(function(full) {
      out.width = 0; out.height = 0;
      var query = "?client=" + encodeURIComponent(id) + "&wait=1" + (full ? "" : "&cancel=1");
      fetch("/s/" + T + "/api/full-frame" + query, {
        method: "POST", headers: { "Content-Type": "image/jpeg" }, body: full || new Blob([])
      }).then(function(r) { if (!r.ok) throw new Error("http"); return r.json(); })
        .then(receiveUploadResult)
        .catch(function() {
          banner.className = "nomatch"; bTxt.textContent = "Upload failed — check Wi-Fi";
          edgeFlash("nomatch", false);
          refreshScanSoon();
        });
    }, "image/jpeg", req.multipart ? 0.88 : 0.8);
  }

  var sendPhotoBtn = document.getElementById("sendPhotoBtn");
  var sendingPhoto = false;
  function uploadStillPhoto(blob) {
    function done(ok) {
      sendingPhoto = false;
      sendPhotoBtn.disabled = false;
      sendPhotoBtn.textContent = ok ? "Photo sent" : "Send Photo";
      if (ok) setTimeout(function(){ if (!sendingPhoto) sendPhotoBtn.textContent = "Send Photo"; }, 1800);
      else { banner.className = "nomatch"; bTxt.textContent = "Upload failed — check Wi-Fi"; edgeFlash("nomatch", false); }
    }
    if (!blob) { done(false); return; }
    var id = scanPageId + "-photo-" + (++scanCounter);
    fetch("/s/" + T + "/api/full-frame?client=" + encodeURIComponent(id) + "&photo=1", {
      method: "POST", headers: { "Content-Type": "image/jpeg" }, body: blob
    }).then(function(r) { done(r.ok); }).catch(function() { done(false); });
  }
  function sendPhoto() {
    if (sendingPhoto) return;
    if (!video.videoWidth) { pendingEndpoint = "/photo"; fileInput.click(); return; }
    sendingPhoto = true;
    sendPhotoBtn.disabled = true;
    sendPhotoBtn.textContent = "Sending…";
    flash.classList.add("on"); setTimeout(function(){ flash.classList.remove("on"); }, 110);
    var vw = video.videoWidth, vh = video.videoHeight;
    var cropZ = (!hasHwZoom && curZoom > 1.01) ? curZoom : 1;
    var sw = vw / cropZ, sh = vh / cropZ;
    var c = document.createElement("canvas");
    c.width = Math.round(sw); c.height = Math.round(sh);
    c.getContext("2d").drawImage(video, (vw - sw) / 2, (vh - sh) / 2, sw, sh, 0, 0, c.width, c.height);
    c.toBlob(function(b){ c.width = 0; c.height = 0; uploadStillPhoto(b); }, "image/jpeg", 0.9);
  }
  if (sendPhotoBtn && fastPhoneScans) {
    sendPhotoBtn.hidden = false;
    sendPhotoBtn.addEventListener("click", sendPhoto);
  }

  function sendUpload(blob, endpoint, cameraInfo) {
    setPending(inFlight + 1);
    var uploadBody = blob, uploadQuery = "";
    var id = "";
    if (endpoint === "/upload" && fastPhoneScans) {
      id = scanPageId + "-" + (++scanCounter);
      uploadQuery = "?client=" + encodeURIComponent(id) + "&wait=1";
      scanTimings[id] = cameraInfo && cameraInfo.started ? cameraInfo : { started: performance.now() };
      scanTimings[id].uploaded = performance.now();
      scanTimings[id].bytes = blob.size;
      if (cameraInfo && cameraInfo.fullCanvas) {
        retainFrame(id, cameraInfo.fullCanvas);
        uploadQuery += "&deferred=1";
      }
    } else if (endpoint === "/upload" && cameraInfo && cameraInfo.region && cameraInfo.full) {
      uploadBody = new Blob([blob, cameraInfo.full], { type: "image/jpeg" });
      uploadQuery = "?fallback=" + blob.size;
    }
    var pending = true;
    function finishUpload() { if (pending) { pending = false; setPending(inFlight - 1); } }
    fetch("/s/" + T + endpoint + uploadQuery, { method: "POST", headers: { "Content-Type": "image/jpeg" }, body: uploadBody })
      .then(function(r) { if (!r.ok) throw new Error("http"); return r.json(); })
      .then(function(j) {
        if (j && j.result) {
          var timing = scanTimings[id];
          if (timing) {
            console.debug("Phone scan", { captureMs: Math.round(timing.uploaded - timing.started),
              resultMs: Math.round(performance.now() - timing.started), bytes: timing.bytes });
          }
        }
        finishUpload();
        receiveUploadResult(j);
        // The regular poll syncs colors; don't rebuild controls before showing the result.
        if (!j || !j.result) renderColorSync(j);
        if (endpoint === "/drawer-scan" && j && !j.ok && j.error) {
          banner.className = "nomatch"; bTxt.textContent = j.error;
        }
        if (id) delete scanTimings[id];
      })
      .catch(function() {
        finishUpload();
        if (id) { releaseFrame(id); delete scanTimings[id]; }
        banner.className = "nomatch"; bTxt.textContent = "Upload failed — check Wi-Fi"; edgeFlash("nomatch", false);
      });
  }

  var pendingEndpoint = "/upload";
  function capture(endpoint) {
    var started = performance.now();
    if (!video.videoWidth) { pendingEndpoint = endpoint || "/upload"; fileInput.click(); return; }
    flash.classList.add("on"); setTimeout(function(){ flash.classList.remove("on"); }, 110);
    var vw = video.videoWidth, vh = video.videoHeight;
    var cropZ = (!hasHwZoom && curZoom > 1.01) ? curZoom : 1;
    var sw = vw / cropZ, sh = vh / cropZ, sx = (vw - sw) / 2, sy = (vh - sh) / 2;
    var c = document.createElement("canvas");
    var region = null, fullCanvas = null;
    var guideRegion = (endpoint || "/upload") === "/upload" ? centerGuideRegion(vw, vh, cropZ) : null;
    if (guideRegion) {
      var x1 = Math.max(sx, guideRegion.left), y1 = Math.max(sy, guideRegion.top);
      var x2 = Math.min(sx + sw, guideRegion.right), y2 = Math.min(sy + sh, guideRegion.bottom);
      if (x2 - x1 >= 8 && y2 - y1 >= 8) {
        // Snapshot this same frame for retries and multi-part scanning.
        fullCanvas = document.createElement("canvas");
        var fullScale = Math.min(1, 1600 / Math.max(sw, sh));
        fullCanvas.width = Math.round(sw * fullScale); fullCanvas.height = Math.round(sh * fullScale);
        fullCanvas.getContext("2d").drawImage(video, sx, sy, sw, sh, 0, 0, fullCanvas.width, fullCanvas.height);
        region = { left: x1 / vw, top: y1 / vh, right: x2 / vw, bottom: y2 / vh };
        sx = x1; sy = y1; sw = x2 - x1; sh = y2 - y1;
      }
    }
    var partScan = (endpoint || "/upload") === "/upload";
    var sc = Math.min(1, (partScan ? 1024 : 1600) / Math.max(sw, sh));
    c.width = Math.round(sw * sc); c.height = Math.round(sh * sc);
    c.getContext("2d").drawImage(video, sx, sy, sw, sh, 0, 0, c.width, c.height);
    c.toBlob(function(b){
      if (!b) {
        if (fullCanvas) { fullCanvas.width = 0; fullCanvas.height = 0; }
        return;
      }
      if (fullCanvas && fastPhoneScans) {
        sendUpload(b, endpoint, { zoom: cropZ, region: region, fullCanvas: fullCanvas, started: started });
      } else if (fullCanvas) {
        fullCanvas.toBlob(function(full){
          sendUpload(b, endpoint, { zoom: cropZ, region: region, full: full, started: started });
        }, "image/jpeg", 0.88);
      } else sendUpload(b, endpoint, { zoom: cropZ, region: region, started: started });
    }, "image/jpeg", partScan ? 0.8 : 0.88);
  }

  function sendAction(act) {
    fetch("/s/" + T + "/api/action", {
      method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify({ action: act })
    }).then(function(r){ if (!r.ok) throw new Error("http"); return r.json(); }).then(function(j){
      if (!j || !j.ok) throw new Error("bad");
      renderCounts(j);
      if (j.activeDrawer) setDrawerLabel(j.activeDrawer);
      if (act === "plus1") {
        banner.className = "matched"; bTxt.textContent = "+1 Qty applied"; edgeFlash("matched", false);
      } else if (act === "undo") {
)HTML";

    static const char kPart7[] = R"HTML(        banner.className = "variant"; bTxt.textContent = "Last scan undone"; edgeFlash("variant", false);
      } else if (act === "nextDrawer") {
        banner.className = "drawer"; bTxt.textContent = "Active Drawer: " + (j.activeDrawer || "—"); edgeFlash("drawer", false);
      }
      if (navigator.vibrate) navigator.vibrate(25);
    }).catch(function(){
      banner.className = "nomatch"; bTxt.textContent = "Connection lost — retry"; edgeFlash("nomatch", false);
    });
  }

  var bannerImageKey = "";
  function unitPriceText(d) {
    var price = d ? Number(d.unitPrice) : 0;
    if (!price || !isFinite(price) || price < 0) return "";
    var digits = Math.abs(price * 100 - Math.round(price * 100)) > .0001 ? 3 : 2;
    var currency = String(d.priceCurrency || "");
    try {
      if (currency) {
        var fk = currency + ":" + digits;
        if (!priceFormatters[fk]) priceFormatters[fk] = new Intl.NumberFormat("en-US", { style: "currency", currency: currency,
          currencyDisplay: "narrowSymbol", minimumFractionDigits: digits, maximumFractionDigits: digits });
        return priceFormatters[fk].format(price) + " ea";
      }
    } catch (e) {}
    return (currency ? currency + " " : "") + price.toFixed(digits) + " ea";
  }
  function updateBannerPrice(d) {
    var name = bTxt.querySelector(".bname");
    if (!name) return;
    var meta = bTxt.querySelector(".bmeta");
    var text = unitPriceText(d);
    var el = bTxt.querySelector(".bprice");
    if (!text) {
      if (el) {
        el.remove();
        if (meta && !meta.textContent) meta.remove();
      }
      return;
    }
    if (!meta) {
      meta = document.createElement("span"); meta.className = "bmeta";
      bTxt.appendChild(meta);
    }
    if (!el) {
      el = document.createElement("span"); el.className = "bprice";
      el.setAttribute("data-prefix", meta.textContent ? "1" : "");
      meta.appendChild(el);
    }
    var full = (el.getAttribute("data-prefix") ? " · " : "") + text;
    if (el.textContent !== full) el.textContent = full;
  }
  function renderBannerPart(d, prefix, extra) {
    bTxt.textContent = "";
    var name = document.createElement("span"); name.className = "bname";
    name.textContent = prefix + [(d.itemId || ""), (d.itemName || "")].filter(Boolean).join(" ");
    bTxt.appendChild(name);
    var details = [];
    if (d.colorName && !d.colorless && !d.bannerNoColor && !isNAColor(d.colorName)) details.push(d.colorName);
    if (d.qty) details.push("×" + d.qty);
    if (extra) details.push(extra);
    if (details.length) {
      var meta = document.createElement("span"); meta.className = "bmeta";
      meta.textContent = details.join(" · ");
      bTxt.appendChild(meta);
    }
    updateBannerPrice(d);
  }
  function renderBannerImage(d, fresh) {
    var bImg = document.getElementById("bImg");
    if (!bImg) return;
    if (d.status === "nomatch" || d.status === "drawer") {
      if (fresh) {
        bannerImageKey = "";
        bImg.hidden = true;
        bImg.removeAttribute("src");
        syncBannerPicture();
      }
      return;
    }
    var key = d.seq + ":" + (d.imageVersion || 0);
    if (!fresh && key === bannerImageKey) return;
    bannerImageKey = key;
    var url = "/s/" + T + "/api/last-scan-image?seq=" + d.seq + "&img=" + (d.imageVersion || 0);
    bImg.hidden = false;
    syncBannerPicture();
    if (!fresh && d.imageCatalog) {
      // Keep the current photo until the catalog picture has loaded.
      var tries = 0;
      var load = function() {
        var pre = new Image();
        pre.onload = function() {
          if (bannerImageKey !== key) return;
          bImg.className = "";
          bImg.src = url;
        };
        pre.onerror = function() {
          if (bannerImageKey !== key) return;
          tries++;
          if (tries <= 6) setTimeout(function(){ if (bannerImageKey === key) load(); }, 900 * tries);
        };
        pre.src = url + (tries ? ("&r=" + tries) : "");
      };
      load();
    } else {
      bImg.className = d.imageCatalog ? "" : "photo-fallback";
      bImg.src = url;
    }
  }

  var partsSheet = document.getElementById("partsSheet"), partsList = document.getElementById("partsList");
  var partsHint = document.getElementById("partsHint"), bImgWrap = document.getElementById("bImgWrap");
  var partsTimer = 0, partsTries = 0, partsSeq = 0, hasInventory = false;
  var drawerWarn = document.getElementById("drawerWarn"), drawerWarnTimer = 0, drawerWarnSeq = 0;
  function moneyText(v, currency) {
    var digits = 2;
    try {
      if (currency) return new Intl.NumberFormat("en-US", { style: "currency", currency: currency,
        currencyDisplay: "narrowSymbol", minimumFractionDigits: digits, maximumFractionDigits: digits }).format(v);
    } catch (e) {}
    return (currency ? currency + " " : "") + Number(v).toFixed(digits);
  }
  function syncBannerPicture() {
    var img = document.getElementById("bImg");
    if (!bImgWrap || !img) return;
    bImgWrap.classList.toggle("on", !img.hidden);
    var show = hasInventory && !img.hidden;
    if (partsHint) partsHint.hidden = !show;
    bImgWrap.style.cursor = show ? "pointer" : "";
    if (show) { bImgWrap.setAttribute("role", "button"); bImgWrap.setAttribute("aria-label", "Show parts"); }
    else { bImgWrap.removeAttribute("role"); bImgWrap.removeAttribute("aria-label"); }
  }
  function loadPartImage(img, index, tries) {
    img.decoding = "async";
    img.onload = function(){};
    img.onerror = function() {
      if (tries >= 6 || partsSheet.hidden) return;
      setTimeout(function(){ if (!partsSheet.hidden) loadPartImage(img, index, tries + 1); }, 900 * (tries + 1));
    };
    img.src = "/s/" + T + "/api/inventory-image?i=" + index + "&r=" + tries;
  }
  function renderParts(inv) {
    if (!inv || !inv.hasInventory) {
      partsList.textContent = "No parts list for this item.";
      document.getElementById("partsTotalValue").textContent = "";
      return false;
    }
)HTML";

    static const char kPart8[] = R"HTML(    document.getElementById("partsTitle").textContent = "Parts · " + (inv.itemId || "");
    partsList.innerHTML = "";
    (inv.parts || []).forEach(function(p) {
      var row = document.createElement("div"); row.className = "ps-row";
      var img = document.createElement("img"); img.alt = "";
      loadPartImage(img, p.index, 0);
      var main = document.createElement("div"); main.className = "ps-main";
      var id = document.createElement("div"); id.className = "ps-id"; id.textContent = p.itemId || "";
      var nm = document.createElement("div"); nm.className = "ps-name"; nm.textContent = p.itemName || "";
      main.appendChild(id); main.appendChild(nm);
      if (p.colorName) { var col = document.createElement("div"); col.className = "ps-col"; col.textContent = p.colorName; main.appendChild(col); }
      var qty = document.createElement("div"); qty.className = "ps-qty"; qty.textContent = "×" + (p.qty || 1);
      var price = document.createElement("div"); price.className = "ps-price";
      price.textContent = p.pending ? "…" : (p.linePrice > 0 ? moneyText(p.linePrice, inv.currency) : "—");
      row.appendChild(img); row.appendChild(main); row.appendChild(qty); row.appendChild(price);
      partsList.appendChild(row);
    });
    document.getElementById("partsTotalValue").textContent = inv.pending ? "…" : (inv.total > 0 ? moneyText(inv.total, inv.currency) : "—");
    return !!inv.pending;
  }
  function pollParts() {
    if (partsSheet.hidden) return;
    fetch("/s/" + T + "/api/inventory").then(function(r){ return r.json(); }).then(function(inv){
      if (partsSheet.hidden) return;
      var pending = renderParts(inv);
      partsTries++;
      if (pending && partsTries <= 6) partsTimer = setTimeout(pollParts, 900 * partsTries);
      else if (pending) partsTimer = setTimeout(pollParts, 8000);
    }).catch(function(){});
  }
  function openPartsSheet() {
    if (!hasInventory) return;
    partsSheet.hidden = false;
    partsTries = 0;
    pollParts();
  }
  function closePartsSheet() {
    partsSheet.hidden = true;
    if (partsTimer) clearTimeout(partsTimer);
    partsTimer = 0;
  }
  document.getElementById("partsSheetClose").addEventListener("click", closePartsSheet);
  partsSheet.addEventListener("click", function(e){ if (e.target === partsSheet) closePartsSheet(); });
  if (bImgWrap) bImgWrap.addEventListener("click", function(e){ e.stopPropagation(); openPartsSheet(); });
  function updateInventoryState(d) {
    hasInventory = !!(d && d.hasInventory);
    if (d && d.seq && d.seq !== partsSeq) {
      partsSeq = d.seq;
      if (!partsSheet.hidden) { if (!hasInventory) closePartsSheet(); else { partsTries = 0; pollParts(); } }
    }
    syncBannerPicture();
  }
  function updateDrawerWarn(d) {
    if (!drawerWarn || !d || !d.seq || d.seq === drawerWarnSeq) return;
    drawerWarnSeq = d.seq;
    var text = d.drawerLookAlike || "";
    if (drawerWarnTimer) clearTimeout(drawerWarnTimer);
    if (!text) { drawerWarn.hidden = true; drawerWarn.textContent = ""; return; }
    drawerWarn.textContent = text;
    drawerWarn.hidden = false;
    if (d.status !== "variant") beep([784, 523], 0.12, "triangle");
    drawerWarnTimer = setTimeout(function(){ drawerWarn.hidden = true; }, 5000);
  }

  var priceFormatters = {};
  var shownClientScan = "", pendingDetails = 0;

  function afterPaint(fn) {
    var done = false;
    function run() { if (!done) { done = true; fn(); } }
    if (window.requestAnimationFrame && !document.hidden) {
      window.requestAnimationFrame(function(){ setTimeout(run, 0); });
      setTimeout(run, 100);
    } else setTimeout(run, 0);
  }

  function renderScanData(d) {
    if (!d || !d.ok) return;
    if (d.fullFrameRequests) d.fullFrameRequests.forEach(requestFullFrame);
    if (d.seq && d.seq < lastSeq) return;

    if (d.seq && d.seq !== lastSeq) {
      lastSeq = d.seq;
      shownClientScan = d.clientScan || "";
      var st = d.status || "matched";
      banner.className = st;
      if (d.preliminary) {
        releaseFrame(d.clientScan);
        bTxt.textContent = "";
        var initialName = document.createElement("span");
        initialName.className = "bname";
        initialName.textContent = [(d.itemId || ""), (d.itemName || "")].filter(Boolean).join(" ");
        bTxt.appendChild(initialName);
        if (matchChips) { matchChips.hidden = true; matchKey = ""; }
        bannerImageKey = "";
        var oldImage = document.getElementById("bImg");
        if (oldImage) { oldImage.hidden = true; oldImage.removeAttribute("src"); }
        hasInventory = false;
        syncBannerPicture();
        return;
      }
      if (d.clientScan) releaseFrame(d.clientScan);
      if (st === "nomatch") bTxt.textContent = "No LEGO part recognized — try again";
      else if (st === "drawer") bTxt.textContent = "Active Drawer: " + (d.activeDrawer || "—");
      else if (st === "variant") {
        var pct = d.confidence ? (Math.round(d.confidence * 100) + "%") : "";
        renderBannerPart(Object.assign({}, d, { unitPrice: 0 }), "", pct);
      } else renderBannerPart(Object.assign({}, d, { unitPrice: 0 }), "", "");

      pendingDetails = d.seq;
      afterPaint(function() {
        if (pendingDetails === d.seq) pendingDetails = 0;
        playScanFeedback(d, st);
        if (d.seq === lastSeq) renderScanDetails(d, true);
      });
      return;
    }
    if (!d.preliminary) {
      if (!pendingDetails || pendingDetails !== d.seq) renderScanDetails(d, false);
    } else renderCounts(d);
  }

  function playScanFeedback(d, st) {
      if (st === "nomatch") {
        edgeFlash("nomatch", false); beep([210, 155], 0.11, "sawtooth"); showCue(cueFor(d, st));
        if (navigator.vibrate) navigator.vibrate(140);
      } else if (st === "drawer") {
        edgeFlash("drawer", false); beep([523, 659, 784], 0.06, "sine"); showCue(cueFor(d, st));
        if (navigator.vibrate) navigator.vibrate([25, 30, 25]);
      } else if (st === "variant") {
        edgeFlash("variant", true); beep([784, 523], 0.12, "triangle"); showCue(cueFor(d, st));
        if (navigator.vibrate) navigator.vibrate([45, 45, 60]);
      } else {
        edgeFlash("matched", false); beep([1046], 0.07, "sine"); showCue(cueFor(d, st));
        if (navigator.vibrate) navigator.vibrate(35);
        addedFlash();
      }
  }

  function renderScanDetails(d, fresh) {
    bDot.style.background = d.seq && (d.status === "matched" || d.status === "variant")
      ? (d.colorHex || "#475569") : bDot.style.background;
    if (d.activeDrawer && (!drawerTag || drawerTag.textContent !== "Drawer " + d.activeDrawer))
      setDrawerLabel(d.activeDrawer);
    if (d.colorName && d.colorId !== undefined) activeColorId = d.colorId;
    renderColorSync(d);
    renderCounts(d);
    updateInventoryState(d);
    updateDrawerWarn(d);
    if (d.seq) {
      renderBannerImage(d, fresh);
      renderMatches(d);
    }
    updateBannerPrice(d);
  }

  function schedulePoll(delay) {
    if (pollTimer) clearTimeout(pollTimer);
    pollTimer = setTimeout(function() {
      pollTimer = 0;
      pollLastScan();
    }, delay);
  }

  function pollLastScan() {
    if (pollBusy) return;
    pollBusy = true;
    pollAgain = false;
    var query = fastPhoneScans && pollRevision >= 0 ? "?rev=" + pollRevision : "";
    var controller = window.AbortController ? new AbortController() : null;
    var timeout = controller ? setTimeout(function(){ controller.abort(); }, 5000) : 0;
    var failed = false;
    fetch("/s/" + T + "/api/last-scan" + query, {
      cache: "no-store", signal: controller ? controller.signal : undefined
    }).then(function(r){ return r.json(); }).then(function(d){
      if (!d || !d.ok) { failed = true; return; }
      if (typeof d.rev === "number") pollRevision = d.rev;
      renderScanData(d);
    }).catch(function(){ failed = true; }).then(function(){
      if (timeout) clearTimeout(timeout);
      pollBusy = false;
      if (pollAgain) {
        pollAgain = false;
        // End an older long poll so a newly displayed result can fetch its details.
        schedulePoll(0);
      } else if (document.hidden) schedulePoll(1000);
      else if (failed) schedulePoll(450);
      else schedulePoll(fastPhoneScans ? 30 : 450);
    });
  }


  // Pinch or drag a corner to resize the centered guide.
  // Camera zoom remains available through the zoom buttons and slider.
  var guideGesture = null, guideSuppressClick = false;
  function guideVisible() {
    return !scanBox.hidden && scanBox.classList.contains("guide");
  }
  function cameraTouchTarget(t) {
    return t === stage || t === video || scanBox.contains(t);
  }
  function touchDistance(a, b) {
    return Math.hypot(a.clientX - b.clientX, a.clientY - b.clientY);
  }
  stage.addEventListener("touchstart", function(e) {
)HTML";

    static const char kPart9[] = R"HTML(    if (e.touches.length === 1) guideSuppressClick = false;
    if (e.touches.length >= 2) {
      if (cameraTouchTarget(e.touches[0].target) && cameraTouchTarget(e.touches[1].target)) {
        guideSuppressClick = true;
        if (guideVisible()) {
          guideGesture = { type: "pinch", dist: touchDistance(e.touches[0], e.touches[1]), scale: guideScale };
          if (e.cancelable) e.preventDefault();
        } else guideGesture = { type: "ignore" };
      }
      return;
    }
    if (e.touches.length === 1 && guideVisible() && cameraTouchTarget(e.target)) {
      var t = e.touches[0], r = scanBox.getBoundingClientRect();
      var corners = [[r.left,r.top],[r.right,r.top],[r.left,r.bottom],[r.right,r.bottom]];
      for (var i = 0; i < corners.length; i++) {
        if (Math.abs(t.clientX-corners[i][0]) <= 30 && Math.abs(t.clientY-corners[i][1]) <= 30) {
          guideGesture = { type: "corner", x: t.clientX, y: t.clientY, scale: guideScale,
                           cx: (r.left+r.right)/2, cy: (r.top+r.bottom)/2, moved: false };
          guideSuppressClick = true;
          if (e.cancelable) e.preventDefault();
          break;
        }
      }
    }
  }, { passive: false });
  stage.addEventListener("touchmove", function(e) {
    var g = guideGesture;
    if (!g || g.type === "ignore") return;
    if (e.cancelable) e.preventDefault();
    if (g.type === "pinch" && e.touches.length >= 2 && g.dist > 0) {
      setGuideScale(g.scale * touchDistance(e.touches[0], e.touches[1]) / g.dist);
    } else if (g.type === "corner" && e.touches.length === 1) {
      var t = e.touches[0];
      if (Math.hypot(t.clientX-g.x,t.clientY-g.y) > 3) g.moved = true;
      if (!g.moved) return;
      var sx = g.x >= g.cx ? 1 : -1, sy = g.y >= g.cy ? 1 : -1;
      var dx = (t.clientX-g.x)*sx, dy = (t.clientY-g.y)*sy;
      var shorter = Math.min(stage.clientWidth, stage.clientHeight);
      if (shorter > 0) setGuideScale(g.scale + (dx+dy)/shorter);
    }
  }, { passive: false });
  function endGuideGesture(e) {
    var g = guideGesture;
    if (!g) return;
    if (g.type !== "ignore" && e.cancelable) e.preventDefault();
    if (e.touches.length === 0) {
      if (g.type !== "ignore") saveGuideScale();
      guideGesture = null;
    } else if (g.type === "pinch") {
      saveGuideScale();
      guideGesture = { type: "ignore" };
    }
  }
  stage.addEventListener("touchend", endGuideGesture, { passive: false });
  stage.addEventListener("touchcancel", endGuideGesture, { passive: false });

  // Mouse dragging on a corner offers the same resize on desktop browsers.
  stage.addEventListener("mousedown", function(e) {
    if (!guideVisible() || !cameraTouchTarget(e.target)) return;
    var r = scanBox.getBoundingClientRect();
    var corners = [[r.left,r.top],[r.right,r.top],[r.left,r.bottom],[r.right,r.bottom]];
    var hit = corners.some(function(c){ return Math.abs(e.clientX-c[0]) <= 22 && Math.abs(e.clientY-c[1]) <= 22; });
    guideSuppressClick = false;
    if (!hit) return;
    guideSuppressClick = true;
    e.preventDefault();
    var x = e.clientX, y = e.clientY, initial = guideScale;
    var sx = x >= (r.left+r.right)/2 ? 1 : -1, sy = y >= (r.top+r.bottom)/2 ? 1 : -1;
    function move(ev) {
      var shorter = Math.min(stage.clientWidth,stage.clientHeight);
      if (shorter > 0) setGuideScale(initial + ((ev.clientX-x)*sx + (ev.clientY-y)*sy)/shorter);
    }
    function up() {
      window.removeEventListener("mousemove",move);
      window.removeEventListener("mouseup",up);
      saveGuideScale();
    }
    window.addEventListener("mousemove",move);
    window.addEventListener("mouseup",up);
  });

  document.querySelectorAll(".zoombar .zbtn").forEach(function(b) {
    b.addEventListener("click", function(){ applyZoom(parseFloat(b.dataset.z)); });
  });
  zslider.addEventListener("input", function(){ applyZoom(parseFloat(zslider.value)); });
  if (shutter) shutter.addEventListener("click", function(){ capture("/upload"); });
  stage.addEventListener("click", function(e) {
    if (guideSuppressClick) {
      guideSuppressClick = false;
      return;
    }
    if (e.target !== stage && e.target !== video)
      return;
    capture("/upload");
  });
  var drawerMenu = document.getElementById("drawerMenu");
  function closeDrawerMenu() { drawerMenu.hidden = true; }
  document.getElementById("drawerBtn").addEventListener("click", function(){ drawerMenu.hidden = false; });
  document.getElementById("drawerMenuCancel").addEventListener("click", closeDrawerMenu);
  drawerMenu.addEventListener("click", function(e){ if (e.target === drawerMenu) closeDrawerMenu(); });
  document.getElementById("drawerScanBtn").addEventListener("click", function(){ closeDrawerMenu(); capture("/drawer-scan"); });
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
          setDrawerLabel(j.drawer || code);
          banner.className = "drawer"; bTxt.textContent = "Active Drawer: " + (j.drawer || code);
          edgeFlash("drawer", false);
        })
        .catch(function(){
          banner.className = "nomatch"; bTxt.textContent = "Failed to set drawer — retry"; edgeFlash("nomatch", false);
        });
    }
  }
)HTML";

    static const char kPart10[] = R"HTML(  document.getElementById("manualDrawerBtn").addEventListener("click", function(){
    closeDrawerMenu();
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
  document.getElementById("actNext").addEventListener("click", function(){ closeDrawerMenu(); sendAction("nextDrawer"); });

  torchBtn.addEventListener("click", function(){
    torchOn = !torchOn;
    torchBtn.classList.toggle("active", torchOn);
    torchBtn.setAttribute("aria-pressed", torchOn ? "true" : "false");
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
    if (!drawerModal.hidden || !colorSheet.hidden || (document.activeElement && (document.activeElement.tagName === "INPUT" || document.activeElement.tagName === "TEXTAREA"))) return;
    if (e.key === "Enter" || e.key === " " || e.key === "AudioVolumeUp" || e.key === "VolumeUp") {
      e.preventDefault();
      capture("/upload");
    }
  });

  fileInput.addEventListener("change", function(){
    var f = fileInput.files && fileInput.files[0];
    if (f && pendingEndpoint === "/photo") { sendingPhoto = true; sendPhotoBtn.disabled = true; uploadStillPhoto(f); }
    else if (f) sendUpload(f, pendingEndpoint || "/upload");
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
  function cameraConstraints() {
    return { video: { facingMode: { ideal: "environment" }, width: { ideal: 1920 }, height: { ideal: 1080 } }, audio: false };
  }
  function startCamera() {
    if (camStarting || camDenied) return;
    if (!(navigator.mediaDevices && navigator.mediaDevices.getUserMedia)) {
      fallback.hidden = false;
      fbMsg.textContent = "Live preview needs HTTPS — tap Take Photo to scan.";
      return;
    }
    camStarting = true;
    stopStream();
    navigator.mediaDevices.getUserMedia(cameraConstraints())
      .then(function(s){
        camDenied = false;
        if (document.hidden) {
          s.getTracks().forEach(function(t){ t.stop(); });
          return;
        }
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
            torchBtn.hidden = !cap.torch;
            if (!cap.torch) { torchOn = false; torchBtn.classList.remove("active"); torchBtn.setAttribute("aria-pressed", "false"); }
          }
          if (curZoom > zoomMin) applyZoom(curZoom);
          if (torchOn && track.applyConstraints) { try { track.applyConstraints({ advanced: [{ torch: true }] }); } catch (e) {} }
        }
        layoutCamera();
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
)HTML";

    static const char kPart11[] = R"HTML(        if (retryCamBtn && navigator.mediaDevices && navigator.mediaDevices.getUserMedia)
          retryCamBtn.style.display = "inline-block";
      })
      .then(function(){ camStarting = false; layoutCamera(); });
  }
  if (retryCamBtn) {
    retryCamBtn.addEventListener("click", function(){ camDenied = false; startCamera(); });
  }
  function ensureCameraLive() {
    layoutCamera();
    if (document.hidden || camDenied || !(navigator.mediaDevices && navigator.mediaDevices.getUserMedia)) return;
    if (!stream || !track || track.readyState !== "live") { startCamera(); return; }
    if (video.srcObject !== stream) video.srcObject = stream;
    if (video.paused || video.ended) { video.play().catch(function(){ startCamera(); }); }
  }
  var resumeTimer = 0, cameraHidden = false, lastCameraResume = 0;
  function resumeCamera() {
    layoutCamera();
    if (document.hidden) return;
    if (resumeTimer) clearTimeout(resumeTimer);
    resumeTimer = setTimeout(function() {
      resumeTimer = 0;
      layoutCamera();
      if (document.hidden || camDenied) return;
      if (camStarting) {
        resumeTimer = setTimeout(function(){ resumeTimer = 0; resumeCamera(); }, 200);
        return;
      }
      var now = Date.now();
      if (cameraHidden || !stream || !track || track.readyState !== "live" || now - lastCameraResume > 1000) {
        lastCameraResume = now;
        startCamera();
      }
      cameraHidden = false;
      layoutCamera();
      setTimeout(layoutCamera, 300);
    }, 150);
  }
  video.addEventListener("pause", function(){ if (!document.hidden) setTimeout(ensureCameraLive, 120); });
  document.addEventListener("visibilitychange", function(){
    if (!document.hidden && !pollBusy) schedulePoll(0);
    if (document.hidden) {
      cameraHidden = true;
      if (resumeTimer) { clearTimeout(resumeTimer); resumeTimer = 0; }
      stopStream();
      video.srcObject = null;
    } else {
      resumeCamera();
    }
  });
  window.addEventListener("focus", function(){
    if (!(navigator.mediaDevices && navigator.mediaDevices.getUserMedia)) { layoutCamera(); return; }
    resumeCamera();
  });
  window.addEventListener("pagehide", function(){ cameraHidden = true; });
  window.addEventListener("pageshow", function(e){
    if (e.persisted || cameraHidden) resumeCamera();
    else layoutCamera();
  });

  var colorBar = document.getElementById("colorBar"), colorPills = document.getElementById("colorPills"), lockBadge = document.getElementById("lockBadge");
  var activeColorId = -1;
  var renderedColorKey = "";
  var colorAbbreviations = {
    "white":"wht","black":"blk","red":"red","light bluish gray":"lbg","dark bluish gray":"dbg",
    "tan":"tan","dark tan":"dtn","reddish brown":"rbr","brown":"brn","dark brown":"dbr",
    "yellow":"yel","orange":"org","dark orange":"dor","green":"grn","dark green":"dgr",
    "light green":"lgn","bright green":"bgr","sand green":"sgr","olive green":"olv",
    "blue":"blu","dark blue":"dbl","light blue":"lbl","medium blue":"mbl","sand blue":"sbl",
    "dark red":"drd","sand red":"srd","pink":"pnk","bright pink":"bpk","dark pink":"dpk",
    "light pink":"lpk","purple":"pur","dark purple":"dpu","sand purple":"spu","lavender":"lav",
    "medium lavender":"mlv","magenta":"mag","lime":"lim","gray":"gry","light gray":"lgy",
    "dark gray":"dgy","very light bluish gray":"vlg","nougat":"ngt","medium nougat":"mng",
    "light nougat":"lng","dark nougat":"dng","flesh":"fls","medium dark flesh":"mdf",
    "light flesh":"lfl","dark flesh":"dfl","gold":"gld","pearl gold":"pgd","silver":"slv",
    "flat silver":"fsv","metallic silver":"msv","pearl light gray":"plg","pearl dark gray":"pdg",
    "trans-clear":"tcl","trans-red":"trd","trans-blue":"tbl","trans-yellow":"tyl",
    "trans-green":"tgr","trans-orange":"tor","trans-black":"tbk","dark azure":"daz",
    "medium azure":"maz","light aqua":"laq","aqua":"aqu","turquoise":"tur","dark turquoise":"dtq",
    "bright light orange":"blo","bright light yellow":"bly","medium orange":"mor",
    "coral":"cor","salmon":"sal","violet":"vio","chrome gold":"cgd","chrome silver":"csv",
    "copper":"cop","bronze":"brz","yellowish green":"ygr","(not applicable)":"n/a","not applicable":"n/a"
  };
  function isNAColor(name) {
    return /^\(?\s*(not applicable|n\/?a)\s*\)?$/i.test(String(name || "").trim());
  }
  function isColorless(d) {
    if (d.colorless) return true;
    var list = (d.allColors && d.allColors.length) ? d.allColors : (d.topColors || []);
    return list.length > 0 && list.every(function(c){ return c.id === 0 || isNAColor(c.name); });
  }
  function colorAbbreviation(c) {
    var name = String(c.name || c.shortName || "").toLowerCase().replace(/grey/g, "gray").trim();
    if (colorAbbreviations[name]) return colorAbbreviations[name];
    if (name.indexOf("trans-") === 0) return ("t" + name.slice(6).replace(/[^a-z0-9]/g, "").slice(0, 2));
    var words = name.replace(/[^a-z0-9 ]/g, " ").trim().split(/\s+/).filter(Boolean);
    if (!words.length) return "";
    if (words.length === 1) return words[0].slice(0, 3);
    var out = words.map(function(w){ return w[0]; }).join("").slice(0, 3);
    if (out.length < 3) out += words[words.length - 1].slice(1, 1 + 3 - out.length);
    return out.toLowerCase();
  }
  function renderColorSync(d) {
    if (!d) return;
    if (lockBadge) {
      var lk = d.lockedColor;
      if (lk && lk.shortName) { lockBadge.textContent = "\uD83D\uDD12 " + lk.shortName; lockBadge.classList.add("on"); }
      else { lockBadge.textContent = ""; lockBadge.classList.remove("on"); }
    }
    if (!colorBar || !colorPills || !d.topColors) return;
    if (isColorless(d)) {
      colorBar.classList.remove("on");
      colorPills.innerHTML = "";
      renderedColorKey = "";
      var oldMore = document.getElementById("colorMoreBtn");
      if (oldMore) oldMore.remove();
      var sheet = document.getElementById("colorSheet");
)HTML";

    static const char kPart12[] = R"HTML(      if (sheet) sheet.hidden = true;
      return;
    }
    var colorChoices = (d.allColors && d.allColors.length) ? d.allColors : d.topColors;
    colorBar.classList.toggle("on", d.topColors.length > 0);
    var tops = colorChoices;
    var colorKey = JSON.stringify(tops.map(function(c){ return [c.id, c.name, c.hex]; }));
    if (colorKey === renderedColorKey && colorPills.children.length === tops.length) {
      Array.prototype.forEach.call(colorPills.children, function(b, i) {
        var selected = tops[i].id === activeColorId;
        b.classList.toggle("active", selected);
        b.setAttribute("aria-pressed", selected ? "true" : "false");
      });
      colorBar.classList.toggle("on", tops.length > 0);
      return;
    }
    renderedColorKey = colorKey;
    colorPills.innerHTML = "";
    colorPills.scrollLeft = 0;
    tops.forEach(function(c) {
      var b = document.createElement("button");
      b.type = "button";
      b.className = "cpill swatch" + ((c.id === activeColorId) ? " active" : "");
      var hex = /^#[0-9a-f]{6}$/i.test(c.hex || "") ? c.hex : "#475569";
      var rgb = [1,3,5].map(function(i) {
        var v = parseInt(hex.substr(i, 2), 16) / 255;
        return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4);
      });
      var lum = .2126 * rgb[0] + .7152 * rgb[1] + .0722 * rgb[2];
      b.style.background = hex;
      b.style.color = ((lum + .05) / .05 >= 1.05 / (lum + .05)) ? "#000" : "#fff";
      var nm = document.createElement("span"); nm.className = "cn"; nm.textContent = colorAbbreviation(c);
      b.setAttribute("aria-label", c.name || c.shortName || "");
      b.setAttribute("aria-pressed", c.id === activeColorId ? "true" : "false");
      b.title = c.name || "";
      b.appendChild(nm);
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
  // Added feedback: brief banner flash (vibration where the phone supports it)
  function addedFlash() {
    banner.classList.remove("added-flash");
    void banner.offsetWidth;
    banner.classList.add("added-flash");
    setTimeout(function(){ banner.classList.remove("added-flash"); }, 650);
  }

  // Document counter from the desktop (current document: lots and pieces)
  var sessionCount = document.getElementById("sessionCount");
  function renderCounts(d) {
    if (!sessionCount || !d || d.docLots === undefined) return;
    var lots = d.docLots | 0, pcs = d.docPcs | 0;
    var countText = lots + (lots === 1 ? " lot" : " lots") + " · " + pcs + " pcs";
    if (sessionCount.textContent !== countText) sessionCount.textContent = countText;
  }

  // Other matches: chips for the runner-up candidates of the last scan
  var matchChips = document.getElementById("matchChips");
  var matchKey = "";
  function renderMatches(d) {
    if (!matchChips) return;
    var list = (d && d.candidates) || [];
    var st = d ? (d.status || "") : "";
    var hasWarning = st === "variant" || !!(d && d.variantWarning);
    var show = list.length >= 2 || ((hasWarning || !!(d && d.showCandidates)) && list.length > 1);
    if (!d || !show || st === "nomatch" || st === "drawer") {
      matchChips.hidden = true; matchChips.innerHTML = ""; matchKey = "";
      return;
    }
    var key = d.seq + ":" + (d.activeCandidate || 0) + ":" + list.map(function(c){ return c.index + c.itemId; }).join(",");
    if (key === matchKey && !matchChips.hidden) return;
    var previousScroll = (!matchChips.hidden && d.cue === "Match changed") ? matchChips.scrollLeft : 0;
    matchKey = key;
    matchChips.innerHTML = "";
    var lbl = document.createElement("span"); lbl.className = "mlbl"; lbl.textContent = "OTHER MATCHES";
    matchChips.appendChild(lbl);
    var active = d.activeCandidate || 0;
    list.forEach(function(c) {
      if (c.index === active) return;
      var b = document.createElement("button");
      b.type = "button"; b.className = "mchip";
      b.setAttribute("aria-label", "Use " + (c.itemId || "") + " " + (c.itemName || ""));
      {
        var im = document.createElement("img"); im.alt = "";
        var imBase = "/s/" + T + "/api/candidate-image?i=" + c.index + "&seq=" + d.seq;
        var imTry = 0;
        im.decoding = "async";
        im.loading = "lazy";
        im.addEventListener("error", function() {
          if (!im.isConnected) return;
          imTry++;
          if (imTry > 6) { im.classList.add("noimg"); return; }
          setTimeout(function(){ if (im.isConnected) im.src = imBase + "&r=" + imTry; }, 900 * imTry);
        });
        im.src = imBase;
        b.appendChild(im);
      }
      var t = document.createElement("span"); t.className = "mt";
      var id = document.createElement("span"); id.textContent = c.itemId || "";
      var nm = document.createElement("span"); nm.className = "mn"; nm.textContent = c.itemName || "";
      t.appendChild(id); t.appendChild(nm);
      if (c.score) { var pc = document.createElement("span"); pc.className = "mn"; pc.textContent = Math.round(c.score * 100) + "%"; t.appendChild(pc); }
      b.appendChild(t);
      b.addEventListener("click", function(e){ e.stopPropagation(); pickCandidate(c.index); });
      matchChips.appendChild(b);
    });
    matchChips.scrollLeft = previousScroll;
)HTML";

    static const char kPart13[] = R"HTML(    matchChips.hidden = matchChips.children.length < 2;
  }
  // The camera stage disables touch gestures, so scroll this row explicitly.
  (function() {
    var sx = 0, sy = 0, start = 0, dragging = false, moved = false;
    matchChips.addEventListener("touchstart", function(e) {
      dragging = e.touches.length === 1;
      moved = false;
      if (dragging) {
        sx = e.touches[0].clientX; sy = e.touches[0].clientY; start = matchChips.scrollLeft;
      }
    }, { passive: true });
    matchChips.addEventListener("touchmove", function(e) {
      if (!dragging || e.touches.length !== 1) { dragging = false; return; }
      var dx = e.touches[0].clientX - sx, dy = e.touches[0].clientY - sy;
      if (!moved && Math.abs(dx) > 6 && Math.abs(dx) > Math.abs(dy)) moved = true;
      if (moved) {
        matchChips.scrollLeft = start - dx;
        if (e.cancelable) e.preventDefault();
      }
    }, { passive: false });
    matchChips.addEventListener("touchend", function(){ dragging = false; });
    matchChips.addEventListener("touchcancel", function(){ dragging = false; });
    matchChips.addEventListener("click", function(e) {
      if (moved && e.detail !== 0) { e.stopPropagation(); e.preventDefault(); moved = false; }
    }, true);
  })();
  function pickCandidate(index) {
    fetch("/s/" + T + "/api/action", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "pick_candidate", colorId: index })
    }).then(function(r){ if (!r.ok) throw new Error("http"); return r.json(); }).then(function(j){
      if (!j || !j.ok) throw new Error("bad");
      if (navigator.vibrate) navigator.vibrate(25);
      setTimeout(pollLastScan, 120);
    }).catch(function(){
      banner.className = "nomatch"; bTxt.textContent = "Match not changed - retry";
    });
  }

  // More colors: full desktop color list in a glass sheet
  var colorSheet = document.getElementById("colorSheet"), colorList = document.getElementById("colorList");
  var lastColorSync = null;
  function openColorSheet() {
    if (lastColorSync && isColorless(lastColorSync)) return;
    renderColorList();
    colorSheet.hidden = false;
    var closeBtn = document.getElementById("colorSheetClose");
    if (closeBtn) closeBtn.focus();
  }
  function closeColorSheet() { colorSheet.hidden = true; }
  function renderColorList() {
    if (!colorList || !lastColorSync) return;
    var all = lastColorSync.allColors || lastColorSync.topColors || [];
    colorList.innerHTML = "";
    all.forEach(function(c) {
      var b = document.createElement("button");
      b.type = "button"; b.className = "crow" + ((c.id === activeColorId) ? " active" : "");
      b.setAttribute("role", "option");
      b.setAttribute("aria-selected", c.id === activeColorId ? "true" : "false");
      var dot = document.createElement("span"); dot.className = "cdot"; dot.style.background = c.hex || "#475569";
      var nm = document.createElement("span"); nm.className = "cn"; nm.textContent = c.name || c.shortName || "";
      b.appendChild(dot); b.appendChild(nm);
      if (c.sets > 0) { var s = document.createElement("span"); s.className = "cs"; s.textContent = c.sets + (c.sets === 1 ? " set" : " sets"); b.appendChild(s); }
      b.addEventListener("click", function(){ closeColorSheet(); setPhoneColor(c.id); });
      colorList.appendChild(b);
    });
  }
  document.getElementById("colorSheetClose").addEventListener("click", closeColorSheet);
  colorSheet.addEventListener("click", function(e){ if (e.target === colorSheet) closeColorSheet(); });

  var baseRenderColorSync = renderColorSync;
  renderColorSync = function(d) {
    baseRenderColorSync(d);
    if (!d) return;
    if (d.allColors || d.topColors) lastColorSync = d;
    if (isColorless(d)) return;
    if (!colorBar || !colorPills || !d.topColors || !d.topColors.length) return;
    var more = document.getElementById("colorMoreBtn");
    if (!more) {
      more = document.createElement("button");
      more.type = "button"; more.id = "colorMoreBtn";
      more.textContent = "More";
      more.setAttribute("aria-haspopup", "dialog");
      more.addEventListener("click", function(e){ e.stopPropagation(); openColorSheet(); });
      colorBar.appendChild(more);
    }
    var inTop = Array.prototype.some.call(colorPills.querySelectorAll(".swatch"), function(b){
      return b.getAttribute("aria-pressed") === "true";
    });
    more.className = "cpill more" + ((!inTop && activeColorId >= 0) ? " active" : "");
    if (!colorSheet.hidden) renderColorList();
  };

  window.addEventListener("resize", function(){ if (lastColorSync) renderColorSync(lastColorSync); });
  pollLastScan();
  startCamera();
})();
</script></body></html>
)HTML";

    QByteArray html;
    html.reserve(sizeof(kPart1) + sizeof(kPart2) + sizeof(kPart3) + sizeof(kPart4) + sizeof(kPart5) + sizeof(kPart6) + sizeof(kPart7) + sizeof(kPart8) + sizeof(kPart9) + sizeof(kPart10) + sizeof(kPart11) + sizeof(kPart12) + sizeof(kPart13));
    html.append(kPart1);
    html.append(kPart2);
    html.append(kPart3);
    html.append(kPart4);
    html.append(kPart5);
    html.append(kPart6);
    html.append(kPart7);
    html.append(kPart8);
    html.append(kPart9);
    html.append(kPart10);
    html.append(kPart11);
    html.append(kPart12);
    html.append(kPart13);
    html.replace("__TOKEN__", token.toLatin1());
    html.replace("__FAST_SCANS__", fast ? "true" : "false");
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
    QHttpServerResponse handleLastScanImage(const QString &requestToken);
    QHttpServerResponse handleCandidateImage(const QString &requestToken, const QHttpServerRequest &request);
    QHttpServerResponse handleAction(const QString &requestToken, const QHttpServerRequest &request);
    QHttpServerResponse handleInventory(const QString &requestToken);
    QHttpServerResponse handleInventoryImage(const QString &requestToken, const QHttpServerRequest &request);
    bool tokenOk(const QString &requestToken) const { return !token.isEmpty() && (requestToken == token); }

    using ResponsePromise = std::shared_ptr<QPromise<QHttpServerResponse>>;
    PhoneCameraServer::SessionHandler sessionHandler;
    QString sessionPhone;
    QElapsedTimer sessionSeen;

    QJsonObject sessionCall(const QString &op, const QJsonObject &patch = {})
    {
        if (!sessionHandler || sessionPhone.isEmpty())
            return {};
        if (q->thread() == QThread::currentThread())
            return sessionHandler(op, sessionPhone, patch);
        QJsonObject result;
        const QString key = sessionPhone;
        QMetaObject::invokeMethod(q, [this, &result, op, key, patch]() {
            if (sessionHandler)
                result = sessionHandler(op, key, patch);
        }, Qt::BlockingQueuedConnection);
        return result;
    }

    void touchSession(const QHttpServerRequest &request, bool reconnect = false)
    {
        if (!sessionHandler)
            return;
        QString id = QString::fromLatin1(request.headers().value(QByteArrayLiteral("X-Phone-Id")).toByteArray());
        if (id.isEmpty())
            id = request.query().queryItemValue(u"phoneId"_qs);
        static const QRegularExpression valid(u"^[A-Za-z0-9_-]{8,128}$"_qs);
        QString identity;
        if (valid.match(id).hasMatch()) {
            identity = u"id:"_qs + id;
        } else {
            // Existing phone pages do not send an id. Distinguish those phones by their
            // local address and browser, and store only a hash on the desktop.
            identity = u"legacy:"_qs + request.remoteAddress().toString() + u"|"_qs
                    + QString::fromLatin1(request.headers().value(QByteArrayLiteral("User-Agent")).toByteArray());
        }
        const QString key = QString::fromLatin1(QCryptographicHash::hash(identity.toUtf8(),
                                                                          QCryptographicHash::Sha256).toHex());
        const bool gap = sessionSeen.isValid() && sessionSeen.elapsed() > 15000;
        const bool changedPhone = key != sessionPhone;
        // Save the previous phone only when switching phones. On a reconnect, the saved
        // state is the one to restore.
        if (!sessionPhone.isEmpty() && changedPhone
            && !(sessionSeen.isValid() && sessionSeen.elapsed() > 15000))
            sessionCall(u"save"_qs);
        sessionPhone = key;
        sessionSeen.start();
        if (changedPhone || gap || reconnect)
            sessionCall(u"connect"_qs);
    }

    bool fastScans = false;
    std::function<void()> inventoryLoader;
    qint64 revision = 0;
    quint64 nextPollWaiter = 0;
    QHash<QString, ResponsePromise> uploadWaiters;
    QHash<quint64, ResponsePromise> pollWaiters;
    QHash<QString, QJsonObject> fullFrameRequests;
    QElapsedTimer uploadTimer;

    static ResponsePromise promise() {
        auto p = std::make_shared<QPromise<QHttpServerResponse>>();
        p->start();
        return p;
    }
    static void complete(const ResponsePromise &p, QHttpServerResponse response) {
        p->addResult(std::move(response));
        p->finish();
    }
    QFuture<QHttpServerResponse> waitUpload(const QHttpServerRequest &request,
                                           QHttpServerResponse response);
    QFuture<QHttpServerResponse> waitPoll(const QHttpServerRequest &request);
    QHttpServerResponse handleFullFrame(const QString &requestToken, const QHttpServerRequest &request);
    void changed();
    void finishAllWaiters();

    QString activeDrawer;
    QJsonObject lastScan;
    qint64 lastScanSeq = 0;
    QByteArray lastScanImage;
    bool lastScanImageCatalog = false;
    qint64 lastScanImageVersion = 0;
    QVector<QByteArray> candidateImages;
    QJsonObject phoneInventory;
    QVector<QByteArray> inventoryImages;
    QJsonObject colorSync;
    double phoneLotPrice = 0;
    QString phoneLotCurrency;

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
                                                         const QHttpServerRequest &request)
{
    if (this->token.isEmpty() || (requestToken != this->token))
        return QHttpServerResponse("text/plain; charset=utf-8",
                                   QByteArray("This session code is not valid. Scan the QR code in BrickStore again."),
                                   QHttpServerResponder::StatusCode::Forbidden);

    touchSession(request, true);
    emit q->clientConnected();
    if (q->thread() == QThread::currentThread()) {
        emit q->documentCountsRequested();
    } else {
        QMetaObject::invokeMethod(q, [server = q]() {
            emit server->documentCountsRequested();
        }, Qt::BlockingQueuedConnection);
    }
    QByteArray page = pageHtml(this->token, fastScans);
    QByteArray counts;
    if (colorSync.contains(u"docLots"_qs)) {
        const int lots = colorSync.value(u"docLots"_qs).toInt();
        const int pcs = colorSync.value(u"docPcs"_qs).toInt();
        counts = QByteArray::number(lots) + (lots == 1 ? " lot" : " lots") + "\303\267 "
                 + QByteArray::number(pcs) + " pcs";
    }
    page.replace("__DOCLOTS__", counts);
    return QHttpServerResponse("text/html; charset=utf-8", page);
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

    QByteArray primary = body, fallbackBytes;
    const QUrlQuery query = request.query();
    if (query.hasQueryItem(u"fallback"_qs)) {
        bool ok = false;
        const qlonglong split = query.queryItemValue(u"fallback"_qs).toLongLong(&ok);
        if (!ok || split <= 0 || split >= body.size())
            return jsonError(QHttpServerResponder::StatusCode::BadRequest, "invalid fallback image");
        primary = body.left(split);
        fallbackBytes = body.mid(split);
    }

    bool tooLarge = false;
    auto decode = [&tooLarge](const QByteArray &bytes) -> QImage {
        QBuffer buffer;
        buffer.setData(bytes);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        reader.setAutoTransform(true); // apply EXIF orientation from phone cameras
        const QSize sz = reader.size();
        if (sz.isValid() && (qsizetype(sz.width()) * sz.height() > MaxImagePixels)) {
            tooLarge = true;
            return { };
        }
        return reader.read();
    };
    const QImage image = decode(primary);
    if (tooLarge)
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "image too large");
    if (image.isNull())
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "not an image");
    const QImage fullFrame = fallbackBytes.isEmpty() ? QImage() : decode(fallbackBytes);
    if (tooLarge)
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "image too large");

    const QString clientScan = fastScans ? query.queryItemValue(u"client"_qs) : QString();
    const bool deferred = query.queryItemValue(u"deferred"_qs) == u"1";
    if (clientScan.size() > 80 || (deferred && clientScan.isEmpty()))
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "invalid scan");
    if (!clientScan.isEmpty()) {
        qCInfo(LogScanner) << "Phone upload decoded:" << primary.size() << "bytes,"
                          << image.size() << "deferred full frame:" << deferred;
    }

    QMetaObject::invokeMethod(q, [server = q, img = image, fullFrame, clientScan, deferred]() {
        if (!clientScan.isEmpty())
            emit server->clientImageReceived(img, fullFrame, clientScan, deferred);
        else if (!fullFrame.isNull())
            emit server->imageWithFallbackReceived(img, fullFrame);
        else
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
    obj.insert(u"colorless"_qs, sync.value(u"colorless"_qs).toBool(false));
    obj.insert(u"topColors"_qs, sync.value(u"topColors"_qs).toArray());
    if (sync.contains(u"allColors"_qs))
        obj.insert(u"allColors"_qs, sync.value(u"allColors"_qs).toArray());
    if (sync.contains(u"docLots"_qs)) {
        obj.insert(u"docLots"_qs, sync.value(u"docLots"_qs));
        obj.insert(u"docPcs"_qs, sync.value(u"docPcs"_qs));
    }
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
    if (q->thread() == QThread::currentThread()) {
        emit q->documentCountsRequested();
    } else {
        QMetaObject::invokeMethod(q, [server = q]() {
            emit server->documentCountsRequested();
        }, Qt::BlockingQueuedConnection);
    }
    QJsonObject obj { { u"ok"_qs, true }, { u"drawer"_qs, activeDrawer } };
    mergeColorSync(obj, colorSync);
    return jsonObject(obj);
}

QHttpServerResponse PhoneCameraServerPrivate::handleCandidateImage(const QString &requestToken,
                                                                  const QHttpServerRequest &request)
{
    if (!tokenOk(requestToken))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
    bool ok = false;
    const int idx = QUrlQuery(request.query()).queryItemValue(u"i"_qs).toInt(&ok);
    if (!ok || idx < 0 || idx >= candidateImages.size() || candidateImages.at(idx).isEmpty())
        return QHttpServerResponse("text/plain; charset=utf-8", QByteArray("no image"), QHttpServerResponder::StatusCode::NotFound);
    return QHttpServerResponse("image/jpeg", candidateImages.at(idx));
}

QHttpServerResponse PhoneCameraServerPrivate::handleLastScanImage(const QString &requestToken)
{
    if (!tokenOk(requestToken))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
    if (lastScanImage.isEmpty())
        return QHttpServerResponse("text/plain; charset=utf-8", QByteArray("no image"), QHttpServerResponder::StatusCode::NotFound);
    return QHttpServerResponse("image/jpeg", lastScanImage);
}

QHttpServerResponse PhoneCameraServerPrivate::handleLastScan(const QString &requestToken)
{
    if (!tokenOk(requestToken))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
    if (!lastScan.value(u"preliminary"_qs).toBool()) {
    if (q->thread() == QThread::currentThread()) {
        emit q->documentCountsRequested();
    } else {
        QMetaObject::invokeMethod(q, [server = q]() {
            emit server->documentCountsRequested();
        }, Qt::BlockingQueuedConnection);
    }
    }
    QJsonObject obj = lastScan;
    obj.insert(u"ok"_qs, true);
    obj.insert(u"unitPrice"_qs, phoneLotPrice);
    obj.insert(u"priceCurrency"_qs, phoneLotCurrency);
    obj.insert(u"imageCatalog"_qs, lastScanImageCatalog);
    obj.insert(u"imageVersion"_qs, lastScanImageVersion);
    obj.insert(u"seq"_qs, lastScanSeq);
    obj.insert(u"rev"_qs, revision);
    if (!fullFrameRequests.isEmpty()) {
        QJsonArray requests;
        for (auto it = fullFrameRequests.cbegin(); it != fullFrameRequests.cend(); ++it)
            requests.append(it.value());
        obj.insert(u"fullFrameRequests"_qs, requests);
    }
    if (lastScan.value(u"preliminary"_qs).toBool()) {
        obj.insert(u"unitPrice"_qs, 0);
        obj.insert(u"hasInventory"_qs, false);
        obj.insert(u"activeDrawer"_qs, activeDrawer);
        return jsonObject(obj);
    }
    obj.insert(u"activeDrawer"_qs, activeDrawer);
    obj.insert(u"hasInventory"_qs, phoneInventory.value(u"hasInventory"_qs).toBool(false));
    mergeColorSync(obj, colorSync);
    return jsonObject(obj);
}

QHttpServerResponse PhoneCameraServerPrivate::handleInventory(const QString &requestToken)
{
    if (!tokenOk(requestToken))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
    if (q->thread() == QThread::currentThread()) {
        emit q->documentCountsRequested();
    } else {
        QMetaObject::invokeMethod(q, [server = q]() {
            emit server->documentCountsRequested();
        }, Qt::BlockingQueuedConnection);
    }
    if (inventoryLoader) {
        if (q->thread() == QThread::currentThread())
            inventoryLoader();
        else
            QMetaObject::invokeMethod(q, [this]() { inventoryLoader(); }, Qt::BlockingQueuedConnection);
    }
    QJsonObject obj = phoneInventory;
    obj.insert(u"ok"_qs, true);
    obj.insert(u"seq"_qs, lastScanSeq);
    return jsonObject(obj);
}

QHttpServerResponse PhoneCameraServerPrivate::handleInventoryImage(const QString &requestToken,
                                                                   const QHttpServerRequest &request)
{
    if (!tokenOk(requestToken))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
    bool ok = false;
    if (inventoryLoader && phoneInventory.value(u"hasInventory"_qs).toBool()
        && !phoneInventory.contains(u"parts"_qs)) {
        if (q->thread() == QThread::currentThread())
            inventoryLoader();
        else
            QMetaObject::invokeMethod(q, [this]() { inventoryLoader(); }, Qt::BlockingQueuedConnection);
    }
    const int idx = QUrlQuery(request.query()).queryItemValue(u"i"_qs).toInt(&ok);
    if (!ok || idx < 0 || idx >= inventoryImages.size() || inventoryImages.at(idx).isEmpty())
        return QHttpServerResponse("text/plain; charset=utf-8", QByteArray("no image"), QHttpServerResponder::StatusCode::NotFound);
    return QHttpServerResponse("image/jpeg", inventoryImages.at(idx));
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
    if (act != u"plus1"_qs && act != u"undo"_qs && act != u"nextDrawer"_qs && act != u"set_color"_qs
        && act != u"pick_candidate"_qs)
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "invalid action");
    if ((act == u"set_color"_qs || act == u"pick_candidate"_qs) && (colorId < 0))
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

void PhoneCameraServerPrivate::changed()
{
    ++revision;
    const auto waiters = std::exchange(pollWaiters, {});
    for (const auto &p : waiters)
        complete(p, handleLastScan(token));
}

void PhoneCameraServerPrivate::finishAllWaiters()
{
    const auto polls = std::exchange(pollWaiters, {});
    for (const auto &p : polls)
        complete(p, jsonError(QHttpServerResponder::StatusCode::Forbidden, "phone session stopped"));
    const auto uploads = std::exchange(uploadWaiters, {});
    for (const auto &p : uploads)
        complete(p, jsonObject({ { u"ok"_qs, true } }));
    fullFrameRequests.clear();
}

QHttpServerResponse PhoneCameraServerPrivate::handleFullFrame(const QString &requestToken,
                                                               const QHttpServerRequest &request)
{
    if (!tokenOk(requestToken))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
    const QUrlQuery query = request.query();
    const QString client = query.queryItemValue(u"client"_qs);
    const bool photo = query.queryItemValue(u"photo"_qs) == u"1";
    const bool live = query.queryItemValue(u"live"_qs) == u"1";
    if (!fastScans || (!photo && !live && !fullFrameRequests.contains(client)))
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "no full frame requested");

    QImage image;
    const QByteArray body = request.body();
    if (query.queryItemValue(u"cancel"_qs) != u"1") {
        if (body.isEmpty() || body.size() > MaxUploadBytes)
            return jsonError(QHttpServerResponder::StatusCode::BadRequest, "invalid full frame");
        QBuffer buffer;
        buffer.setData(body);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        reader.setAutoTransform(true);
        const QSize size = reader.size();
        if (size.isValid() && qsizetype(size.width()) * size.height() > MaxImagePixels)
            return jsonError(QHttpServerResponder::StatusCode::BadRequest, "image too large");
        image = reader.read();
        if (image.isNull())
            return jsonError(QHttpServerResponder::StatusCode::BadRequest, "not an image");
    }
    if (live) {
        if (image.isNull())
            return jsonError(QHttpServerResponder::StatusCode::BadRequest, "invalid live frame");
        QMetaObject::invokeMethod(q, [server = q, image]() { emit server->liveFrameReceived(image); }, Qt::QueuedConnection);
        return jsonObject({ { u"ok"_qs, true } });
    }
    if (photo) {
        if (image.isNull())
            return jsonError(QHttpServerResponder::StatusCode::BadRequest, "invalid photo");
        QMetaObject::invokeMethod(q, [server = q, image]() { emit server->stillPhotoReceived(image); }, Qt::QueuedConnection);
        return jsonObject({ { u"ok"_qs, true } });
    }
    fullFrameRequests.remove(client);
    QMetaObject::invokeMethod(q, [server = q, client, image]() {
        emit server->fullFrameReceived(client, image);
    }, Qt::QueuedConnection);
    return jsonObject({ { u"ok"_qs, true } });
}

QFuture<QHttpServerResponse> PhoneCameraServerPrivate::waitUpload(const QHttpServerRequest &request,
                                                                 QHttpServerResponse response)
{
    const QUrlQuery query = request.query();
    const QString client = query.queryItemValue(u"client"_qs);
    auto p = promise();
    auto future = p->future();
    if (!fastScans || q->thread() != QThread::currentThread() || client.isEmpty()
        || query.queryItemValue(u"wait"_qs) != u"1"
        || response.statusCode() != QHttpServerResponder::StatusCode::Ok
        || uploadWaiters.contains(client)) {
        complete(p, std::move(response));
        return future;
    }
    uploadWaiters.insert(client, p);
    QTimer::singleShot(20000, q, [this, client, p]() {
        if (uploadWaiters.value(client) == p) {
            uploadWaiters.remove(client);
            complete(p, jsonObject({ { u"ok"_qs, true } }));
        }
    });
    return future;
}

QFuture<QHttpServerResponse> PhoneCameraServerPrivate::waitPoll(const QHttpServerRequest &request)
{
    bool ok = false;
    const qint64 since = request.query().queryItemValue(u"rev"_qs).toLongLong(&ok);
    auto p = promise();
    auto future = p->future();
    if (!fastScans || q->thread() != QThread::currentThread() || !ok || since != revision
        || pollWaiters.size() >= 8) {
        complete(p, handleLastScan(token));
        return future;
    }
    const quint64 id = ++nextPollWaiter;
    pollWaiters.insert(id, p);
    // Changes wake this immediately. The timeout keeps counters, prices and drawer state current.
    QTimer::singleShot(450, q, [this, id]() {
        auto pending = pollWaiters.take(id);
        if (pending)
            complete(pending, handleLastScan(token));
    });
    return future;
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
        return d->waitUpload(request, d->handleUpload(token, request));
    });
    d->http->route(u"/s/<arg>/api/full-frame"_s, QHttpServerRequest::Method::Post,
                   [this](const QString &token, const QHttpServerRequest &request) {
        return d->waitUpload(request, d->handleFullFrame(token, request));
    });
    d->http->route(u"/s/<arg>/status"_s, QHttpServerRequest::Method::Get,
                   [this](const QString &token, const QHttpServerRequest &request) {
        if (d->tokenOk(token))
            d->touchSession(request);
        auto response = d->handleStatus(token);
        if (!d->tokenOk(token) || !d->sessionHandler)
            return response;
        QJsonObject obj { { u"ok"_qs, true }, { u"drawer"_qs, d->activeDrawer } };
        mergeColorSync(obj, d->colorSync);
        obj.insert(u"session"_qs, d->sessionCall(u"get"_qs));
        return jsonObject(obj);
    });
    d->http->route(u"/s/<arg>/api/session"_s, QHttpServerRequest::Method::Get,
                   [this](const QString &token, const QHttpServerRequest &request) {
        if (!d->tokenOk(token))
            return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
        if (!d->sessionHandler)
            return jsonError(QHttpServerResponder::StatusCode::NotFound, "session memory unavailable");
        d->touchSession(request, request.query().queryItemValue(u"reconnect"_qs) == u"1"_qs);
        return jsonObject({ { u"ok"_qs, true }, { u"session"_qs, d->sessionCall(u"get"_qs) } });
    });
    d->http->route(u"/s/<arg>/api/session"_s, QHttpServerRequest::Method::Post,
                   [this](const QString &token, const QHttpServerRequest &request) {
        if (!d->tokenOk(token))
            return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");
        if (!d->sessionHandler)
            return jsonError(QHttpServerResponder::StatusCode::NotFound, "session memory unavailable");
        if (request.body().size() > 4096)
            return jsonError(QHttpServerResponder::StatusCode::PayloadTooLarge, "too large");
        const QJsonDocument doc = QJsonDocument::fromJson(request.body());
        if (!doc.isObject())
            return jsonError(QHttpServerResponder::StatusCode::BadRequest, "invalid session data");
        d->touchSession(request);
        const QJsonObject result = d->sessionCall(u"set"_qs, doc.object());
        if (result.contains(u"error"_qs))
            return jsonError(QHttpServerResponder::StatusCode::BadRequest, "invalid session data");
        return jsonObject({ { u"ok"_qs, true }, { u"session"_qs, result } });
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
                   [this](const QString &token, const QHttpServerRequest &request) -> QFuture<QHttpServerResponse> {
        if (!d->tokenOk(token)) {
            auto p = PhoneCameraServerPrivate::promise();
            PhoneCameraServerPrivate::complete(p, d->handleLastScan(token));
            return p->future();
        }
        d->touchSession(request);
        return d->waitPoll(request);
    });
    d->http->route(u"/s/<arg>/api/last-scan-image"_s, QHttpServerRequest::Method::Get,
                   [this](const QString &token, const QHttpServerRequest &) {
        return d->handleLastScanImage(token);
    });
    d->http->route(u"/s/<arg>/api/candidate-image"_s, QHttpServerRequest::Method::Get,
                   [this](const QString &token, const QHttpServerRequest &request) {
        return d->handleCandidateImage(token, request);
    });
    d->http->route(u"/s/<arg>/api/inventory"_s, QHttpServerRequest::Method::Get,
                   [this](const QString &token, const QHttpServerRequest &) {
        return d->handleInventory(token);
    });
    d->http->route(u"/s/<arg>/api/inventory-image"_s, QHttpServerRequest::Method::Get,
                   [this](const QString &token, const QHttpServerRequest &request) {
        return d->handleInventoryImage(token, request);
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

void PhoneCameraServer::setSessionHandler(SessionHandler handler)
{
    d->sessionHandler = std::move(handler);
}

void PhoneCameraServer::stop()
{
    if (d->sessionHandler && !d->sessionPhone.isEmpty()) {
        if (thread() == QThread::currentThread())
            d->sessionCall(d->sessionSeen.isValid() && d->sessionSeen.elapsed() <= 15000
                          ? u"disconnect"_qs : u"forget"_qs);
    }
    d->sessionPhone.clear();
    d->sessionSeen.invalidate();
    d->finishAllWaiters();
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
    if (d->sessionHandler && !d->sessionPhone.isEmpty() && thread() == QThread::currentThread())
        d->sessionCall(u"save"_qs);
    d->sessionPhone.clear();
    d->sessionSeen.invalidate();
    d->finishAllWaiters();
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
    if (d->colorSync == sync)
        return;
    d->colorSync = sync;
    d->changed();
}

void PhoneCameraServer::setPhoneLotPrice(double price, const QString &currency)
{
    d->phoneLotPrice = price;
    d->phoneLotCurrency = currency;
}

QJsonObject PhoneCameraServer::colorSync() const
{
    return d->colorSync;
}

void PhoneCameraServer::setLastScanFeedback(const QJsonObject &feedback)
{
    d->lastScan = feedback;
    ++d->lastScanSeq;
    const QString client = feedback.value(u"clientScan"_qs).toString();
    if (!client.isEmpty()) {
        auto p = d->uploadWaiters.take(client);
        if (p) {
            QJsonObject result = feedback;
            result.insert(u"ok"_qs, true);
            result.insert(u"seq"_qs, d->lastScanSeq);
            PhoneCameraServerPrivate::complete(p, jsonObject({
                { u"ok"_qs, true }, { u"result"_qs, result }
            }));
        }
    }
    d->changed();
}

void PhoneCameraServer::enableFastPhoneScans(std::function<void()> inventoryLoader)
{
    d->fastScans = true;
    d->inventoryLoader = std::move(inventoryLoader);
}

void PhoneCameraServer::requestPhoneFullFrame(const QString &clientScan, bool multipart)
{
    const QJsonObject request {
        { u"id"_qs, clientScan }, { u"multipart"_qs, multipart }
    };
    d->fullFrameRequests.insert(clientScan, request);
    auto p = d->uploadWaiters.take(clientScan);
    if (p) {
        PhoneCameraServerPrivate::complete(p, jsonObject({
            { u"ok"_qs, true }, { u"needFullFrame"_qs, request }
        }));
    }
    d->changed();
}

void PhoneCameraServer::finishPhoneClient(const QString &clientScan)
{
    if (clientScan.isEmpty())
        return;
    d->fullFrameRequests.remove(clientScan);
    auto p = d->uploadWaiters.take(clientScan);
    if (p)
        PhoneCameraServerPrivate::complete(p, jsonObject({ { u"ok"_qs, true } }));
}

void PhoneCameraServer::setLastScanImage(const QByteArray &jpeg, bool catalog)
{
    if (d->lastScanImage == jpeg && d->lastScanImageCatalog == catalog)
        return;
    d->lastScanImage = jpeg;
    d->lastScanImageCatalog = catalog;
    ++d->lastScanImageVersion;
    if (!jpeg.isEmpty())
        d->changed();
}

bool PhoneCameraServer::lastScanImageIsCatalog() const
{
    return d->lastScanImageCatalog;
}

void PhoneCameraServer::setDocumentCounts(int lots, int pieces)
{
    d->colorSync.insert(u"docLots"_qs, lots);
    d->colorSync.insert(u"docPcs"_qs, pieces);
}

void PhoneCameraServer::setPhoneInventory(const QJsonObject &inventory, const QVector<QByteArray> &jpegs)
{
    d->phoneInventory = inventory;
    d->inventoryImages = jpegs;
}

void PhoneCameraServer::setCandidateImages(const QVector<QByteArray> &jpegs)
{
    d->candidateImages = jpegs;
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

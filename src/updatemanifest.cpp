#include "updatemanifest.h"

#include <QCryptographicHash>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QVersionNumber>
#include <qt_windows.h>
#include <bcrypt.h>

namespace {
bool validSignature(const QByteArray &modulus, const QByteArray &payload, QByteArray signature)
{
    if (modulus.size() != 384 || signature.size() != 384)
        return false;

    // BCRYPT_RSAPUBLIC_BLOB stores the exponent and modulus in big-endian order.
    const BCRYPT_RSAKEY_BLOB header{BCRYPT_RSAPUBLIC_MAGIC, 3072, 3, 384, 0, 0};
    QByteArray blob(reinterpret_cast<const char *>(&header), sizeof(header));
    blob.append("\x01\x00\x01", 3);
    blob.append(modulus);

    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_RSA_ALGORITHM, nullptr, 0) != 0)
        return false;
    BCRYPT_KEY_HANDLE key = nullptr;
    bool verified = false;
    if (BCryptImportKeyPair(algorithm, nullptr, BCRYPT_RSAPUBLIC_BLOB, &key,
                            reinterpret_cast<PUCHAR>(blob.data()), blob.size(), 0) == 0) {
        auto hash = QCryptographicHash::hash(payload, QCryptographicHash::Sha256);
        BCRYPT_PSS_PADDING_INFO padding{BCRYPT_SHA256_ALGORITHM, 32};
        verified = BCryptVerifySignature(key, &padding, reinterpret_cast<PUCHAR>(hash.data()),
                                         hash.size(), reinterpret_cast<PUCHAR>(signature.data()),
                                         signature.size(), BCRYPT_PAD_PSS) == 0;
        BCryptDestroyKey(key);
    }
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return verified;
}
}

std::optional<UpdateManifest> UpdateManifest::verify(const QByteArray &envelope,
                                                      const QByteArray &modulus,
                                                      const QString &currentVersion)
{
    if (envelope.size() > maxManifestSize)
        return std::nullopt;
    const auto json = QJsonDocument::fromJson(envelope).object();
    const auto decode = [&json](const QString &field) {
        return QByteArray::fromBase64(json.value(field).toString().toLatin1(),
                                      QByteArray::AbortOnBase64DecodingErrors);
    };
    const auto payload = decode("payload");
    if (!validSignature(modulus, payload, decode("signature")))
        return std::nullopt;

    const auto data = QJsonDocument::fromJson(payload).object();
    const QString version = data.value("version").toString();
    const auto size = data.value("size").toInteger();
    const auto hash = data.value("sha256").toString();
    static const QRegularExpression stable(R"(\A[0-9]{1,5}\.[0-9]{1,5}\.[0-9]{1,5}\z)");
    static const QRegularExpression digest(R"(\A[0-9a-f]{64}\z)");
    if (!stable.match(version).hasMatch() || !stable.match(currentVersion).hasMatch()
        || QVersionNumber::fromString(version) <= QVersionNumber::fromString(currentVersion)
        || size <= 0 || size > 100 * 1024 * 1024 || !digest.match(hash).hasMatch())
        return std::nullopt;
    return UpdateManifest{version, size, QByteArray::fromHex(hash.toLatin1())};
}

QUrl UpdateManifest::installerUrl() const
{
    // Derive the release asset from the authenticated version, never a remote command or path.
    return QUrl(QStringLiteral("https://github.com/Murchiz/autoclicker/releases/download/"
                               "v%1/AutoClicker-v%1-Setup.exe").arg(version));
}

bool UpdateManifest::matches(QIODevice &file) const
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    return file.size() == size && file.seek(0) && hash.addData(&file) && hash.result() == sha256;
}

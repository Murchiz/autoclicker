#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>
#include <optional>

class QIODevice;

struct UpdateManifest {
    QString version;
    qint64 size;
    QByteArray sha256;

    static constexpr int maxManifestSize = 8192;
    static std::optional<UpdateManifest> verify(const QByteArray &envelope,
                                                const QByteArray &modulus,
                                                const QString &currentVersion);
    QUrl installerUrl() const;
    bool matches(QIODevice &file) const;
};

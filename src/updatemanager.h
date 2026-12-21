#pragma once

#include "updatemanifest.h"
#include <QLockFile>
#include <QNetworkAccessManager>
#include <QSaveFile>

class UpdateManager final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)

public:
    UpdateManager(const QString &directory, const QByteArray &modulus, QNetworkAccessManager &network);
    static bool installed();
    static bool elevated();
    void start();
    bool ready() const { return m_pending.has_value(); }
    void applyOnExit();

signals:
    void readyChanged();

private:
    void download(const QByteArray &envelope, const UpdateManifest &manifest);
    void loadPending();
    QString m_directory;
    QByteArray m_modulus;
    QLockFile m_lock;
    QNetworkAccessManager &m_network;
    QSaveFile m_download;
    std::optional<UpdateManifest> m_pending;
};

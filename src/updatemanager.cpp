#include "updatemanager.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QNetworkReply>
#include <QProcess>
#include <QSettings>
#include <qt_windows.h>

bool UpdateManager::elevated()
{
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return true;
    TOKEN_ELEVATION elevation{};
    DWORD size = 0;
    const bool success = GetTokenInformation(token, TokenElevation, &elevation,
                                              sizeof(elevation), &size);
    CloseHandle(token);
    return !success || elevation.TokenIsElevated;
}

namespace {
QNetworkReply *fetch(QNetworkAccessManager &network, const QUrl &url)
{
    QNetworkRequest request(url);
    request.setTransferTimeout(30000);
    request.setMaximumRedirectsAllowed(5);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setAttribute(QNetworkRequest::AutoDeleteReplyOnFinishAttribute, true);
    auto *reply = network.get(request);
    reply->setReadBufferSize(256 * 1024);
    return reply;
}

bool successful(QNetworkReply *reply)
{
    return reply->error() == QNetworkReply::NoError
        && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200;
}
}

bool UpdateManager::installed()
{
    // QSettings can create an empty key even when probing a portable copy.
    wchar_t path[32768];
    DWORD size = sizeof(path);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Murchiz\\AutoClicker", L"Executable",
                     RRF_RT_REG_SZ, nullptr, path, &size) != ERROR_SUCCESS)
        return false;
    return QFileInfo(QString::fromWCharArray(path)) == QFileInfo(QCoreApplication::applicationFilePath());
}

UpdateManager::UpdateManager(const QString &directory, const QByteArray &modulus,
                             QNetworkAccessManager &network)
    : m_directory(directory), m_modulus(modulus), m_lock(directory + "/update.lock"), m_network(network),
      m_download(directory + "/setup.exe")
{
}

void UpdateManager::start()
{
    if (m_modulus.size() != 384 || !QDir().mkpath(m_directory)
        || !m_lock.tryLock())
        return;

    loadPending();
    if (ready())
        return;

    // Discard incomplete, superseded or tampered downloads.
    QFile::remove(m_directory + "/update.json");
    QFile::remove(m_download.fileName());
    QSettings settings;
    const auto now = QDateTime::currentSecsSinceEpoch();
    const auto last = settings.value("updates/lastCheck").toLongLong();
    if (last <= now && last > now - 86400)
        return;
    settings.setValue("updates/lastCheck", now);

    auto *reply = fetch(m_network, QUrl(QStringLiteral(
        "https://github.com/Murchiz/autoclicker/releases/latest/download/update.json")));
    connect(reply, &QNetworkReply::readyRead, this, [reply] {
        if (reply->bytesAvailable() > UpdateManifest::maxManifestSize)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        if (!successful(reply))
            return;
        const auto envelope = reply->readAll();
        const auto manifest = UpdateManifest::verify(envelope, m_modulus,
                                                      QCoreApplication::applicationVersion());
        if (manifest)
            download(envelope, *manifest);
    });
}

void UpdateManager::download(const QByteArray &envelope, const UpdateManifest &manifest)
{
    if (!m_download.open(QIODevice::WriteOnly))
        return;
    auto *reply = fetch(m_network, manifest.installerUrl());
    connect(reply, &QNetworkReply::readyRead, this, [this, reply, manifest] {
        const auto bytes = reply->readAll();
        if (m_download.pos() + bytes.size() > manifest.size
            || m_download.write(bytes) != bytes.size())
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, envelope] {
        if (!successful(reply)) {
            m_download.cancelWriting();
            return;
        }
        if (!m_download.commit())
            return;
        QSaveFile metadata(m_directory + "/update.json");
        if (metadata.open(QIODevice::WriteOnly) && metadata.write(envelope) == envelope.size()
            && metadata.commit())
            loadPending();
    });
}

void UpdateManager::loadPending()
{
    QFile metadata(m_directory + "/update.json");
    if (!metadata.open(QIODevice::ReadOnly))
        return;
    const auto manifest = UpdateManifest::verify(metadata.read(UpdateManifest::maxManifestSize + 1),
                                                 m_modulus, QCoreApplication::applicationVersion());
    QFile installer(m_download.fileName());
    if (manifest && installer.open(QIODevice::ReadOnly) && manifest->matches(installer)) {
        m_pending = manifest;
        emit readyChanged();
    }
}

void UpdateManager::applyOnExit()
{
    if (!ready() || !installed() || elevated())
        return;

    // Deny writes and replacement between the final hash and process creation.
    const auto path = QDir::toNativeSeparators(m_download.fileName());
    HANDLE lock = CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ,
                              FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (lock == INVALID_HANDLE_VALUE)
        return;

    QFile installer(path);
    if (installer.open(QIODevice::ReadOnly) && m_pending->matches(installer)) {
        QProcess::startDetached(path, {"/AUTOUPDATE=1", "/VERYSILENT", "/SUPPRESSMSGBOXES",
                                      "/SP-", "/NORESTART", "/NOCLOSEAPPLICATIONS",
                                      "/NORESTARTAPPLICATIONS"}, m_directory);
    }
    CloseHandle(lock);
}

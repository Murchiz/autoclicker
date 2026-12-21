#include "updatemanager.h"
#include <QBuffer>
#include <QNetworkReply>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

class Reply final : public QNetworkReply {
public:
    Reply(const QNetworkRequest &request, const QByteArray &body, QObject *parent)
        : QNetworkReply(parent)
    {
        setRequest(request);
        setUrl(request.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, 200);
        buffer.setData(body);
        buffer.open(ReadOnly);
        open(ReadOnly);
        QTimer::singleShot(0, this, [this] {
            emit readyRead();
            setFinished(true);
            emit finished();
        });
    }
    void abort() override { setError(OperationCanceledError, "aborted"); }
    qint64 bytesAvailable() const override { return buffer.bytesAvailable() + QNetworkReply::bytesAvailable(); }

private:
    qint64 readData(char *data, qint64 size) override { return buffer.read(data, size); }
    QBuffer buffer;
};

class Network final : public QNetworkAccessManager {
public:
    QList<QUrl> requests;
    QByteArray installer = "mock installer";
    QByteArray envelope = qgetenv("TEST_UPDATE");
    QNetworkReply *createRequest(Operation, const QNetworkRequest &request, QIODevice *) override
    {
        requests << request.url();
        return new Reply(request, requests.size() == 1 ? envelope : installer, this);
    }
};

class UpdateTests final : public QObject {
    Q_OBJECT
    QTemporaryDir settings;
    QByteArray modulus = QByteArray::fromBase64(qgetenv("TEST_MODULUS"));

private slots:
    void initTestCase()
    {
        QVERIFY(settings.isValid());
        QCoreApplication::setOrganizationName("UpdateTests");
        QCoreApplication::setApplicationVersion("1.9.9");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        QVERIFY(!UpdateManager::installed());
    }

    void init() { QSettings().clear(); }

    void authenticatedUpdatesOnly()
    {
        auto envelope = qgetenv("TEST_UPDATE");
        QVERIFY(UpdateManifest::verify(envelope, modulus, "1.9.9"));
        QVERIFY(!UpdateManifest::verify(envelope, modulus, "1.10.0"));
        QVERIFY(!UpdateManifest::verify(envelope, modulus, "2.0.0"));
        QVERIFY(!UpdateManifest::verify(qgetenv("TEST_PRERELEASE"), modulus, "1.9.9"));
        QVERIFY(!UpdateManifest::verify("{}", modulus, "1.9.9"));
        auto wrongKey = modulus;
        wrongKey[1] ^= 1;
        QVERIFY(!UpdateManifest::verify(envelope, wrongKey, "1.9.9"));
        envelope[20] ^= 1;
        QVERIFY(!UpdateManifest::verify(envelope, modulus, "1.9.9"));
    }

    void stageAndRecover()
    {
        QTemporaryDir dir;
        Network network;
        {
            UpdateManager manager(dir.path(), modulus, network);
            manager.start();
            QTRY_VERIFY(manager.ready());
            QCOMPARE(network.requests.size(), 2);
            QCOMPARE(network.requests[0], QUrl("https://github.com/Murchiz/autoclicker/releases/latest/download/update.json"));
            QCOMPARE(network.requests[1], QUrl("https://github.com/Murchiz/autoclicker/releases/download/v1.10.0/AutoClicker-v1.10.0-Setup.exe"));
            UpdateManager concurrent(dir.path(), modulus, network);
            concurrent.start();
            QVERIFY(!concurrent.ready());
        }
        {
            UpdateManager recovered(dir.path(), modulus, network);
            recovered.start();
            QVERIFY(recovered.ready());
        }
        QFile file(dir.filePath("setup.exe"));
        QVERIFY(file.open(QIODevice::ReadWrite));
        QCOMPARE(file.write("X"), 1);
        file.close();
        UpdateManager damaged(dir.path(), modulus, network);
        damaged.start();
        QVERIFY(!damaged.ready());
        QVERIFY(!file.exists());
        QCOMPARE(network.requests.size(), 2); // daily check already made
    }

    void invalidDownloads_data()
    {
        QTest::addColumn<QByteArray>("bytes");
        QTest::newRow("interrupted") << QByteArray("mock");
        QTest::newRow("corrupt") << QByteArray("mOck installer");
        QTest::newRow("oversize") << QByteArray("mock installer plus extra bytes");
    }

    void invalidDownloads()
    {
        QFETCH(QByteArray, bytes);
        QTemporaryDir dir;
        Network network;
        network.installer = bytes;
        UpdateManager manager(dir.path(), modulus, network);
        QSignalSpy finished(&network, &QNetworkAccessManager::finished);
        manager.start();
        QTRY_COMPARE(finished.size(), 2);
        QVERIFY(!manager.ready());
    }
};

QTEST_GUILESS_MAIN(UpdateTests)
#include "update_tests.moc"

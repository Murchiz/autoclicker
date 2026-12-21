#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QProcess>
#include <QQuickWindow>
#include <QStandardPaths>
#include <memory>
#include <qt_windows.h>
#include <QDebug>
#include <QFile>
#include <QTextStream>
#include <QtQml/qqml.h>
#include "autoclickercontroller.h"
#include "clicker.h"
#include "models/clickprofile.h"
#include "translationmanager.h"
#include "updatemanager.h"

int main(int argc, char *argv[])
{
    const bool softwareRetry = qEnvironmentVariable("QT_QUICK_BACKEND") == "software";
    QGuiApplication app(argc, argv);
    app.setApplicationName("AutoClicker");
    app.setApplicationVersion(APP_VERSION);
    app.setOrganizationName("AutoClicker");

    std::unique_ptr<QNetworkAccessManager> network;
    std::unique_ptr<UpdateManager> updater;
    if (UpdateManager::installed()) {
        // All installed instances hold this mutex until the OS tears the process down.
        if (CreateMutexW(nullptr, FALSE, L"Murchiz.AutoClicker.Running")
            && !UpdateManager::elevated() && QByteArray(UPDATE_MODULUS).size() == 512) {
            network = std::make_unique<QNetworkAccessManager>();
            updater = std::make_unique<UpdateManager>(
                QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/updates",
                QByteArray::fromBase64(UPDATE_MODULUS), *network);
        }
    }

    // Initialize key map (must be called before any AutoClickerController is created)
    Clicker::initializeKeyMap();

    AutoClickerController autoClickerController;
    TranslationManager translationManager;

    const QString startupLogPath = QGuiApplication::applicationDirPath() + "/autoclicker-startup.log";
    const auto appendStartupLog = [&startupLogPath](const QString &message) {
        QFile logFile(startupLogPath);
        if (!logFile.open(QIODevice::Append | QIODevice::Text)) {
            return;
        }

        QTextStream stream(&logFile);
        stream << message << '\n';
    };

    // Register the module types explicitly so the app does not depend on Qt's
    // generated QML registration glue.
    qmlRegisterSingletonInstance("AutoClicker", 1, 0, "AutoClickerController", &autoClickerController);
    qmlRegisterSingletonInstance("AutoClicker", 1, 0, "TranslationManager", &translationManager);
    qmlRegisterUncreatableType<ClickProfile>("AutoClicker", 1, 0, "ClickProfile",
                                             "Cannot create ClickProfile in QML");

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlEngine::warnings, &app, [](const QList<QQmlError> &warnings) {
        for (const QQmlError &warning : warnings) {
            qWarning().noquote() << warning.toString();
        }
    });
    QObject::connect(&engine, &QQmlEngine::warnings, &app, [&appendStartupLog](const QList<QQmlError> &warnings) {
        for (const QQmlError &warning : warnings) {
            appendStartupLog(warning.toString());
        }
    });

    // Load QML
    const QUrl url(QStringLiteral("qrc:/AutoClicker/qml/main.qml"));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated, &app, [url, &appendStartupLog](QObject *obj, const QUrl &objUrl) {
        if (!obj && url == objUrl) {
            qWarning().noquote() << "Failed to create root QML object from" << url.toString();
            appendStartupLog(QStringLiteral("Failed to create root QML object from %1").arg(url.toString()));
            QCoreApplication::exit(-1);
        }
    }, Qt::QueuedConnection);

    engine.setInitialProperties({{"visible", false},
                                 {"updater", QVariant::fromValue<QObject *>(updater.get())}});
    engine.load(url);
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window)
        return 1;

    bool graphicsFailed = false;
    bool normalClose = false;
    QObject::connect(window, &QQuickWindow::sceneGraphError, &app,
                     [&](QQuickWindow::SceneGraphError, const QString &error) {
        appendStartupLog(error);
        graphicsFailed = true;
        app.exit(1);
    }, Qt::QueuedConnection);
    QObject::connect(&app, &QGuiApplication::lastWindowClosed, &app, [&] {
        normalClose = !app.isSavingSession();
    });
    window->show();
    if (updater)
        updater->start();
    const int result = app.exec();
    if (graphicsFailed && !softwareRetry) {
        qputenv("QT_QUICK_BACKEND", "software");
        qunsetenv("QSG_RHI_BACKEND");
        return QProcess::startDetached(app.applicationFilePath(), {}) ? 0 : 1;
    }
    if (updater && normalClose && result == 0 && !graphicsFailed)
        updater->applyOnExit();
    return result;
}

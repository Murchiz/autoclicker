#pragma once

#include <QObject>
#include <QTimer>
#include <QAbstractListModel>
#include <QRandomGenerator>
#include <QtQml/qqmlregistration.h>
#include "models/clickprofile.h"
#include "clicker.h"
#include "keybinder.h"

class AutoClickerController : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(int profileCount READ profileCount NOTIFY profileCountChanged)
    Q_PROPERTY(int listeningProfileId READ listeningProfileId NOTIFY listeningProfileIdChanged)
    Q_PROPERTY(bool isListeningForTarget READ isListeningForTarget NOTIFY isListeningChanged)
    Q_PROPERTY(bool isListeningForKeybind READ isListeningForKeybind NOTIFY isListeningChanged)
    Q_PROPERTY(bool isPickingWindow READ isPickingWindow NOTIFY isListeningChanged)
    Q_PROPERTY(bool hooksReady READ hooksReady CONSTANT)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        TargetButtonRole,
        TargetButtonCodeRole,
        KeybindRole,
        KeybindCodeRole,
        IntervalSecondsRole,
        RandomIntervalEnabledRole,
        MaxIntervalSecondsRole,
        ModeRole,
        IsActiveRole,
        ClickMethodRole,
        TargetWindowTitleRole,
        DeliveryStatusRole
    };

    explicit AutoClickerController(QObject* parent = nullptr);
    ~AutoClickerController() override;

    // QAbstractListModel interface
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Property getters
    int profileCount() const { return m_profiles.size(); }
    bool hooksReady() const { return m_keyBinder->hooksReady(); }
    int listeningProfileId() const { return m_keyBinder->listeningProfileId(); }
    bool isListeningForTarget() const { return m_keyBinder->listeningMode() == KeyBinder::ListeningMode::TargetButton; }
    bool isListeningForKeybind() const { return m_keyBinder->listeningMode() == KeyBinder::ListeningMode::Keybind; }
    bool isPickingWindow() const { return m_keyBinder->listeningMode() == KeyBinder::ListeningMode::Window; }

    // QML invokable methods
    Q_INVOKABLE void addProfile();
    Q_INVOKABLE void duplicateProfile(int profileId);
    Q_INVOKABLE void stopAll();
    Q_INVOKABLE void removeProfile(int profileId);
    Q_INVOKABLE void startListeningForTarget(int profileId);
    Q_INVOKABLE void startListeningForKeybind(int profileId);
    Q_INVOKABLE void startPickingWindow(int profileId);
    Q_INVOKABLE void stopListening();
    Q_INVOKABLE void setIntervalSeconds(int profileId, double intervalSeconds);
    Q_INVOKABLE void setRandomIntervalEnabled(int profileId, bool enabled);
    Q_INVOKABLE void setMaxIntervalSeconds(int profileId, double intervalSeconds);
    Q_INVOKABLE void setMode(int profileId, int mode);
    Q_INVOKABLE void setClickMethod(int profileId, int method);
    Q_INVOKABLE void toggleProfile(int profileId);

signals:
    void keybindConflict(int rowNumber);
    void windowPickFailed();
    void profileCountChanged();
    void listeningProfileIdChanged();
    void isListeningChanged();

private slots:
    void onTargetButtonDetected(int profileId, int keyCode, const QString& keyName);
    void onKeybindDetected(int profileId, int keyCode, const QString& keyName);
    void onWindowPickRequested(int profileId);
    void onHotkeyPressed(int profileId);
    void onHotkeyReleased(int profileId);

private:
    Clicker* m_clicker;
    KeyBinder* m_keyBinder;
    QList<ClickProfile*> m_profiles;
    QTimer m_saveTimer;
    int m_nextProfileId = 1;

    ClickProfile* findProfile(int profileId);
    void startListening(int profileId, KeyBinder::ListeningMode mode);
    ClickProfile* appendProfile();
    void startProfile(ClickProfile* profile);
    bool prepareStart(ClickProfile* profile);
    void stopProfile(ClickProfile* profile, ClickProfile::DeliveryStatus status = ClickProfile::Ready);
    void runClick(ClickProfile* profile);
    int intervalForProfile(const ClickProfile* profile) const;
    void scheduleNextClick(ClickProfile* profile);
    void saveProfiles();
    void loadProfiles();
};

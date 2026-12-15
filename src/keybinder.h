#pragma once

#include <QObject>
#include <QAbstractNativeEventFilter>
#include <QHash>
#include <QSet>
#include <QTimer>
#include <windows.h>

class KeyBinder : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT

public:
    enum class ListeningMode { None, TargetButton, Keybind, Window };

    explicit KeyBinder(QObject* parent = nullptr);
    ~KeyBinder() override;

    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

    void startListening(int profileId, ListeningMode mode);
    void stopListening();
    ListeningMode listeningMode() const { return m_listeningMode; }
    int listeningProfileId() const { return m_listeningProfileId; }
    bool hooksReady() const { return m_keyboardHook && m_mouseHook; }
    int owner(int keyCode) const { return m_hotkeyIdMap.value(keyCode, -1); }
    void cancelPendingPresses() { ++m_pressGeneration; }

signals:
    void targetButtonDetected(int profileId, int keyCode, const QString& keyName);
    void keybindDetected(int profileId, int keyCode, const QString& keyName);
    void windowPickRequested(int profileId);
    void windowPickCanceled();
    void hotkeyPressed(int profileId);
    void hotkeyReleased(int profileId);

public slots:
    bool registerHotkey(int profileId, int keyCode);
    void unregisterHotkey(int profileId);
    void unregisterAllHotkeys();

private:
    static LRESULT CALLBACK keyboardHookProc(int code, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK mouseHookProc(int code, WPARAM wParam, LPARAM lParam);

    void handleKeyEvent(int keyCode, bool pressed, bool injected);
    void emitDetection(int keyCode);
    void emitHotkeyState(int keyCode, bool pressed);
    void updatePolling();
    void pollHotkeys();
    bool canUseWindowsHotkeyApi(int keyCode) const;
    void registerWindowsHotkey(int profileId, int keyCode);
    void unregisterWindowsHotkey(int profileId);

    ListeningMode m_listeningMode = ListeningMode::None;
    int m_listeningProfileId = -1;
    quint64 m_pressGeneration = 0;
    quint64 m_captureGeneration = 0;
    bool m_capturePending = false;
    QSet<int> m_swallowedWindowPickKeys;
    QHash<int, int> m_hotkeyMap;
    QHash<int, int> m_hotkeyIdMap;
    QHash<int, int> m_windowsHotkeyByProfile;
    QSet<int> m_pressedHotkeys;
    QTimer* m_hotkeyPollTimer = nullptr;
    HHOOK m_keyboardHook = nullptr;
    HHOOK m_mouseHook = nullptr;

    static KeyBinder* s_instance;
};

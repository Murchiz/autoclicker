#pragma once

#include <QObject>
#include <QHash>
#include <QTimer>
#include <optional>
#include <windows.h>

class Clicker : public QObject
{
    Q_OBJECT

public:
    static constexpr ULONG_PTR inputTag = 0x41434C4B;
    enum MouseButton {
        LeftButton = 0,
        RightButton = 1,
        MiddleButton = 2,
        XButton1 = 3,
        XButton2 = 4
    };
    Q_ENUM(MouseButton)

    struct WindowTarget {
        HWND window = nullptr;
        DWORD windowThread = 0;
        DWORD windowProcess = 0;
        HWND receiver = nullptr;
        DWORD receiverThread = 0;
        DWORD receiverProcess = 0;
        POINT clientPoint{};
        std::optional<POINT> windowPoint; // Same spot in the live top-level window.
        QString title;
        QString executable;
        QString windowClass;
        QString receiverClass; // Empty when the top-level window receives messages.
        int controlId = 0;
    };

    enum class ClickResult { Sent, WaitingForWindow, TargetUnavailable, Failed };

    explicit Clicker(QObject* parent = nullptr);
    ~Clicker() override;

    static bool isMouseButton(int keyCode);
    static MouseButton keyCodeToMouseButton(int keyCode);
    static QString keyCodeToString(int keyCode);
    static int stringToKeyCode(const QString& keyName);
    static void initializeKeyMap();

    static WindowTarget windowTargetAtCursor();
    static bool resolveWindow(WindowTarget& target, bool requireReceiver);
    ClickResult performClick(int keyCode, const WindowTarget* target = nullptr);
    bool releaseMouse();
    ClickResult postClick(int keyCode, WindowTarget& target);

signals:
    void releaseFailed();

private:
    QTimer m_releaseTimer;
    INPUT m_pendingRelease{};
    static QHash<int, QString> s_keyNames;
    static QHash<QString, int> s_nameToKey;
    static bool s_initialized;
};
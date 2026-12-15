#pragma once

#include <QObject>
#include <QHash>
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
        QString title;
        QString executable;
        QString windowClass;
        QString receiverClass; // Empty when the top-level window receives messages.
        int controlId = 0;
    };

    enum class ClickResult { Sent, WaitingForWindow, TargetUnavailable, Failed };

    explicit Clicker(QObject* parent = nullptr);
    ~Clicker() override = default;

    static bool isMouseButton(int keyCode);
    static MouseButton keyCodeToMouseButton(int keyCode);
    static QString keyCodeToString(int keyCode);
    static int stringToKeyCode(const QString& keyName);
    static void initializeKeyMap();

    static WindowTarget windowTargetAtCursor();
    static bool resolveWindow(WindowTarget& target, bool requireReceiver);
    ClickResult performClick(int keyCode, const WindowTarget* target = nullptr);
    ClickResult postClick(int keyCode, const WindowTarget& target);

private:
    static QHash<int, QString> s_keyNames;
    static QHash<QString, int> s_nameToKey;
    static bool s_initialized;
};
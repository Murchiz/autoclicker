#include "clicker.h"
#include <climits>
#include <string>

namespace {
HWND rootWindow(HWND window)
{
    return window ? GetAncestor(window, GA_ROOT) : nullptr;
}

bool matchesWindow(HWND window, DWORD thread, DWORD process)
{
    DWORD currentProcess = 0;
    return window && thread && GetWindowThreadProcessId(window, &currentProcess) == thread
        && currentProcess == process;
}

QString classNameOf(HWND window)
{
    wchar_t name[256]{};
    const int length = GetClassNameW(window, name, 256);
    return QString::fromWCharArray(name, length);
}

QString titleOf(HWND window, const QString& windowClass)
{
    std::wstring title(GetWindowTextLengthW(window) + 1, L'\0');
    const int length = GetWindowTextW(window, title.data(), static_cast<int>(title.size()));
    return length ? QString::fromWCharArray(title.data(), length) : windowClass;
}

QString executableOf(DWORD pid)
{
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return {};

    DWORD length = 32768;
    std::wstring path(length, L'\0');
    const bool success = QueryFullProcessImageNameW(process, 0, path.data(), &length);
    CloseHandle(process);
    return success ? QString::fromWCharArray(path.data(), length) : QString();
}

BOOL CALLBACK collectWindow(HWND window, LPARAM context)
{
    reinterpret_cast<QList<HWND>*>(context)->append(window);
    return TRUE;
}

HWND findUniqueWindow(const Clicker::WindowTarget& target, HWND parent, bool allowTitleChange = false)
{
    QList<HWND> windows;
    const auto context = reinterpret_cast<LPARAM>(&windows);
    if (parent) {
        EnumChildWindows(parent, collectWindow, context);
    } else if (!EnumWindows(collectWindow, context)) {
        return nullptr;
    }

    HWND match = nullptr;
    HWND renamed = nullptr;
    bool multipleRenamed = false;
    for (HWND window : windows) {
        if (parent) {
            if (GetDlgCtrlID(window) != target.controlId
                || classNameOf(window) != target.receiverClass) continue;
        } else {
            DWORD pid = 0;
            if (!IsWindowVisible(window) || !GetWindowThreadProcessId(window, &pid)
                || pid == GetCurrentProcessId() || classNameOf(window) != target.windowClass
                || executableOf(pid).compare(target.executable, Qt::CaseInsensitive) != 0) continue;
            if (titleOf(window, target.windowClass) != target.title) {
                if (allowTitleChange) {
                    if (renamed) multipleRenamed = true;
                    renamed = window;
                }
                continue;
            }
        }
        // Never choose between indistinguishable windows based on enumeration order.
        if (match) return nullptr;
        match = window;
    }
    if (match) return match;
    return multipleRenamed ? nullptr : renamed;
}

bool resolveReceiver(Clicker::WindowTarget& target)
{
    if (matchesWindow(target.receiver, target.receiverThread, target.receiverProcess)
        && rootWindow(target.receiver) == target.window) return true;

    target.receiver = target.receiverClass.isEmpty() ? target.window : findUniqueWindow(target, target.window);
    if (!target.receiver || rootWindow(target.receiver) != target.window) return false;
    target.receiverThread = GetWindowThreadProcessId(target.receiver, &target.receiverProcess);
    return target.receiverThread != 0;
}

void rememberWindowPoint(Clicker::WindowTarget& target)
{
    if (target.receiver == target.window) return;
    POINT point = target.clientPoint;
    SetLastError(ERROR_SUCCESS);
    if (!MapWindowPoints(target.receiver, target.window, &point, 1) && GetLastError() != ERROR_SUCCESS)
        return;
    if (point.x >= 0 && point.x <= SHRT_MAX && point.y >= 0 && point.y <= SHRT_MAX)
        target.windowPoint = point;
}

bool containsPoint(HWND window, POINT point)
{
    RECT rect{};
    return GetClientRect(window, &rect) && PtInRect(&rect, point);
}

bool isExtendedKey(int keyCode, UINT scan)
{
    // MapVirtualKey may return the unprefixed numpad scan code for navigation keys.
    return HIBYTE(scan) == 0xE0 || (keyCode >= VK_PRIOR && keyCode <= VK_DOWN)
        || keyCode == VK_INSERT || keyCode == VK_DELETE || keyCode == VK_DIVIDE
        || keyCode == VK_RCONTROL || keyCode == VK_RMENU || keyCode == VK_NUMLOCK
        || keyCode == VK_SNAPSHOT || keyCode == VK_CANCEL;
}

struct MouseAction {
    DWORD inputDown, inputUp;
    UINT messageDown, messageUp;
    WORD state, xButton = 0;
};

constexpr MouseAction mouseActions[] = {
    {MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP, WM_LBUTTONDOWN, WM_LBUTTONUP, MK_LBUTTON},
    {MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP, WM_RBUTTONDOWN, WM_RBUTTONUP, MK_RBUTTON},
    {MOUSEEVENTF_MIDDLEDOWN, MOUSEEVENTF_MIDDLEUP, WM_MBUTTONDOWN, WM_MBUTTONUP, MK_MBUTTON},
    {MOUSEEVENTF_XDOWN, MOUSEEVENTF_XUP, WM_XBUTTONDOWN, WM_XBUTTONUP, MK_XBUTTON1, XBUTTON1},
    {MOUSEEVENTF_XDOWN, MOUSEEVENTF_XUP, WM_XBUTTONDOWN, WM_XBUTTONUP, MK_XBUTTON2, XBUTTON2},
};
}

QHash<int, QString> Clicker::s_keyNames;
QHash<QString, int> Clicker::s_nameToKey;
bool Clicker::s_initialized = false;

Clicker::Clicker(QObject* parent)
    : QObject(parent)
{
    initializeKeyMap();
    m_releaseTimer.setSingleShot(true);
    m_releaseTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_releaseTimer, &QTimer::timeout, this, [this] {
        if (!releaseMouse()) emit releaseFailed();
    });
}

Clicker::~Clicker()
{
    releaseMouse();
}

bool Clicker::releaseMouse()
{
    if (!m_pendingRelease.mi.dwFlags) return true;
    m_releaseTimer.stop();
    if (!SendInput(1, &m_pendingRelease, sizeof(INPUT))) return false;
    m_pendingRelease = {};
    return true;
}

void Clicker::initializeKeyMap()
{
    if (s_initialized) return;
    s_initialized = true;

    // Mouse buttons
    s_keyNames[0x01] = "Left Mouse";
    s_keyNames[0x02] = "Right Mouse";
    s_keyNames[0x04] = "Middle Mouse";
    s_keyNames[0x05] = "X1 Mouse";
    s_keyNames[0x06] = "X2 Mouse";

    // Number keys (top row)
    s_keyNames[0x30] = "0";
    s_keyNames[0x31] = "1";
    s_keyNames[0x32] = "2";
    s_keyNames[0x33] = "3";
    s_keyNames[0x34] = "4";
    s_keyNames[0x35] = "5";
    s_keyNames[0x36] = "6";
    s_keyNames[0x37] = "7";
    s_keyNames[0x38] = "8";
    s_keyNames[0x39] = "9";

    // Letter keys (A-Z)
    s_keyNames[0x41] = "A";
    s_keyNames[0x42] = "B";
    s_keyNames[0x43] = "C";
    s_keyNames[0x44] = "D";
    s_keyNames[0x45] = "E";
    s_keyNames[0x46] = "F";
    s_keyNames[0x47] = "G";
    s_keyNames[0x48] = "H";
    s_keyNames[0x49] = "I";
    s_keyNames[0x4A] = "J";
    s_keyNames[0x4B] = "K";
    s_keyNames[0x4C] = "L";
    s_keyNames[0x4D] = "M";
    s_keyNames[0x4E] = "N";
    s_keyNames[0x4F] = "O";
    s_keyNames[0x50] = "P";
    s_keyNames[0x51] = "Q";
    s_keyNames[0x52] = "R";
    s_keyNames[0x53] = "S";
    s_keyNames[0x54] = "T";
    s_keyNames[0x55] = "U";
    s_keyNames[0x56] = "V";
    s_keyNames[0x57] = "W";
    s_keyNames[0x58] = "X";
    s_keyNames[0x59] = "Y";
    s_keyNames[0x5A] = "Z";

    // Function keys
    s_keyNames[0x70] = "F1";
    s_keyNames[0x71] = "F2";
    s_keyNames[0x72] = "F3";
    s_keyNames[0x73] = "F4";
    s_keyNames[0x74] = "F5";
    s_keyNames[0x75] = "F6";
    s_keyNames[0x76] = "F7";
    s_keyNames[0x77] = "F8";
    s_keyNames[0x78] = "F9";
    s_keyNames[0x79] = "F10";
    s_keyNames[0x7A] = "F11";
    s_keyNames[0x7B] = "F12";
    s_keyNames[0x7C] = "F13";
    s_keyNames[0x7D] = "F14";
    s_keyNames[0x7E] = "F15";
    s_keyNames[0x7F] = "F16";
    s_keyNames[0x80] = "F17";
    s_keyNames[0x81] = "F18";
    s_keyNames[0x82] = "F19";
    s_keyNames[0x83] = "F20";
    s_keyNames[0x84] = "F21";
    s_keyNames[0x85] = "F22";
    s_keyNames[0x86] = "F23";
    s_keyNames[0x87] = "F24";

    // Navigation keys
    s_keyNames[0x21] = "Page Up";
    s_keyNames[0x22] = "Page Down";
    s_keyNames[0x23] = "End";
    s_keyNames[0x24] = "Home";
    s_keyNames[0x25] = "Left";
    s_keyNames[0x26] = "Up";
    s_keyNames[0x27] = "Right";
    s_keyNames[0x28] = "Down";
    s_keyNames[0x2D] = "Insert";
    s_keyNames[0x2E] = "Delete";

    // Special keys
    s_keyNames[0x08] = "Backspace";
    s_keyNames[0x09] = "Tab";
    s_keyNames[0x0C] = "Clear";
    s_keyNames[0x0D] = "Enter";
    s_keyNames[0x10] = "Shift";
    s_keyNames[0x11] = "Ctrl";
    s_keyNames[0x12] = "Alt";
    s_keyNames[0x13] = "Pause";
    s_keyNames[0x14] = "Caps Lock";
    s_keyNames[0x1B] = "Escape";
    s_keyNames[0x20] = "Space";

    // Symbols and punctuation
    s_keyNames[0xBA] = ";";
    s_keyNames[0xBB] = "=";
    s_keyNames[0xBC] = ",";
    s_keyNames[0xBD] = "-";
    s_keyNames[0xBE] = ".";
    s_keyNames[0xBF] = "/";
    s_keyNames[0xC0] = "`";
    s_keyNames[0xDB] = "[";
    s_keyNames[0xDC] = "\\";
    s_keyNames[0xDD] = "]";
    s_keyNames[0xDE] = "'";

    // Numpad keys
    s_keyNames[0x60] = "Num 0";
    s_keyNames[0x61] = "Num 1";
    s_keyNames[0x62] = "Num 2";
    s_keyNames[0x63] = "Num 3";
    s_keyNames[0x64] = "Num 4";
    s_keyNames[0x65] = "Num 5";
    s_keyNames[0x66] = "Num 6";
    s_keyNames[0x67] = "Num 7";
    s_keyNames[0x68] = "Num 8";
    s_keyNames[0x69] = "Num 9";
    s_keyNames[0x6A] = "Num *";
    s_keyNames[0x6B] = "Num +";
    s_keyNames[0x6C] = "Num Enter";
    s_keyNames[0x6D] = "Num -";
    s_keyNames[0x6E] = "Num .";
    s_keyNames[0x6F] = "Num /";

    // Lock keys
    s_keyNames[0x90] = "Num Lock";
    s_keyNames[0x91] = "Scroll Lock";

    // OEM specific
    s_keyNames[0x92] = "OEM 1";
    s_keyNames[0x93] = "OEM 2";
    s_keyNames[0x94] = "OEM 3";
    s_keyNames[0x95] = "OEM 4";
    s_keyNames[0x96] = "OEM 5";

    // Multimedia keys
    s_keyNames[0xA0] = "Left Shift";
    s_keyNames[0xA1] = "Right Shift";
    s_keyNames[0xA2] = "Left Ctrl";
    s_keyNames[0xA3] = "Right Ctrl";
    s_keyNames[0xA4] = "Left Alt";
    s_keyNames[0xA5] = "Right Alt";
    s_keyNames[0xA6] = "Browser Back";
    s_keyNames[0xA7] = "Browser Forward";
    s_keyNames[0xA8] = "Browser Refresh";
    s_keyNames[0xA9] = "Browser Stop";
    s_keyNames[0xAA] = "Browser Search";
    s_keyNames[0xAB] = "Browser Favorites";
    s_keyNames[0xAC] = "Browser Home";
    s_keyNames[0xAD] = "Volume Mute";
    s_keyNames[0xAE] = "Volume Down";
    s_keyNames[0xAF] = "Volume Up";
    s_keyNames[0xB0] = "Media Next";
    s_keyNames[0xB1] = "Media Prev";
    s_keyNames[0xB2] = "Media Stop";
    s_keyNames[0xB3] = "Media Play/Pause";
    s_keyNames[0xB4] = "Launch Mail";
    s_keyNames[0xB5] = "Launch Media";
    s_keyNames[0xB6] = "Launch App1";
    s_keyNames[0xB7] = "Launch App2";

    // Additional OEM keys
    s_keyNames[0xE2] = "OEM \\";

    // Build reverse lookup map
    for (auto it = s_keyNames.begin(); it != s_keyNames.end(); ++it) {
        s_nameToKey[it.value().toLower()] = it.key();
    }
}

bool Clicker::isMouseButton(int keyCode)
{
    return keyCode == 0x01 || keyCode == 0x02 ||
           keyCode == 0x04 || keyCode == 0x05 ||
           keyCode == 0x06;
}

Clicker::MouseButton Clicker::keyCodeToMouseButton(int keyCode)
{
    switch (keyCode) {
    case 0x01: return LeftButton;
    case 0x02: return RightButton;
    case 0x04: return MiddleButton;
    case 0x05: return XButton1;
    case 0x06: return XButton2;
    default: return LeftButton;
    }
}

QString Clicker::keyCodeToString(int keyCode)
{
    if (s_keyNames.contains(keyCode)) {
        return s_keyNames[keyCode];
    }
    return QString("Key 0x%1").arg(keyCode, 2, 16, QChar('0'));
}

int Clicker::stringToKeyCode(const QString& keyName)
{
    QString lower = keyName.toLower().trimmed();
    
    if (s_nameToKey.contains(lower)) {
        return s_nameToKey[lower];
    }
    
    // Try single character
    if (lower.length() == 1) {
        QChar c = lower[0].toUpper();
        if (c.isLetterOrNumber()) {
            return c.unicode();
        }
    }
    
    return 0;
}

Clicker::WindowTarget Clicker::windowTargetAtCursor()
{
    WindowTarget target;
    POINT point{};
    if (!GetCursorPos(&point)) {
        return {};
    }

    target.receiver = WindowFromPoint(point);
    target.window = rootWindow(target.receiver);
    target.windowThread = GetWindowThreadProcessId(target.window, &target.windowProcess);
    if (!target.windowThread || target.windowProcess == GetCurrentProcessId()
        || target.window == GetDesktopWindow() || target.window == GetShellWindow()) {
        return {};
    }
    target.receiverThread = GetWindowThreadProcessId(target.receiver, &target.receiverProcess);

    SetLastError(ERROR_SUCCESS);
    if (!MapWindowPoints(nullptr, target.receiver, &point, 1) && GetLastError() != ERROR_SUCCESS) {
        return {};
    }
    RECT rect{};
    if (!target.receiverThread || !GetClientRect(target.receiver, &rect) || !PtInRect(&rect, point)
        || point.x > SHRT_MAX || point.y > SHRT_MAX) {
        return {};
    }
    target.clientPoint = point;

    target.windowClass = classNameOf(target.window);
    target.title = titleOf(target.window, target.windowClass);
    target.executable = executableOf(target.windowProcess);
    if (target.receiver != target.window) {
        target.receiverClass = classNameOf(target.receiver);
        if (target.receiverClass.isEmpty()) return {};
        target.controlId = GetDlgCtrlID(target.receiver);
        rememberWindowPoint(target);
    }
    return target;
}

bool Clicker::resolveWindow(WindowTarget& target, bool requireReceiver)
{
    if (!matchesWindow(target.window, target.windowThread, target.windowProcess)) {
        target.window = target.receiver = nullptr;
        target.windowPoint.reset();
        if (target.executable.isEmpty() || target.windowClass.isEmpty() || target.title.isEmpty()) {
            return false;
        }
        target.window = findUniqueWindow(target, nullptr, requireReceiver);
        if (!target.window) return false;
        target.windowThread = GetWindowThreadProcessId(target.window, &target.windowProcess);
        if (!target.windowThread) return false;
    }
    if (!requireReceiver) return true;
    if (!resolveReceiver(target)) return false;
    if (containsPoint(target.receiver, target.clientPoint)) rememberWindowPoint(target);
    target.title = titleOf(target.window, target.windowClass);
    return true;
}

Clicker::ClickResult Clicker::performClick(int keyCode, const WindowTarget* target)
{
    // A delayed timer must never leave the previous press down across clicks.
    if (!releaseMouse()) return ClickResult::Failed;
    if (target && !matchesWindow(target->window, target->windowThread, target->windowProcess)) {
        return ClickResult::TargetUnavailable;
    }
    const bool mouse = isMouseButton(keyCode);
    INPUT inputs[2]{};
    if (mouse) {
        const auto& action = mouseActions[keyCodeToMouseButton(keyCode)];
        inputs[0].type = inputs[1].type = INPUT_MOUSE;
        inputs[0].mi.dwFlags = action.inputDown;
        inputs[1].mi.dwFlags = action.inputUp;
        inputs[0].mi.mouseData = inputs[1].mi.mouseData = action.xButton;
        inputs[0].mi.dwExtraInfo = inputs[1].mi.dwExtraInfo = inputTag;
    } else {
        const UINT scan = MapVirtualKeyW(keyCode, MAPVK_VK_TO_VSC_EX);
        inputs[0].type = inputs[1].type = INPUT_KEYBOARD;
        inputs[0].ki.wVk = inputs[1].ki.wVk = static_cast<WORD>(keyCode);
        inputs[0].ki.wScan = inputs[1].ki.wScan = LOBYTE(scan);
        inputs[0].ki.dwFlags = isExtendedKey(keyCode, scan) ? KEYEVENTF_EXTENDEDKEY : 0;
        inputs[1].ki.dwFlags = inputs[0].ki.dwFlags | KEYEVENTF_KEYUP;
        inputs[0].ki.dwExtraInfo = inputs[1].ki.dwExtraInfo = inputTag;
    }

    if (target) {
        GUITHREADINFO gui{sizeof(GUITHREADINFO)};
        POINT point{};
        if (GetForegroundWindow() != target->window || !GetCursorPos(&point)
            || rootWindow(WindowFromPoint(point)) != target->window
            || !GetGUIThreadInfo(0, &gui)
            || (mouse && gui.hwndCapture && rootWindow(gui.hwndCapture) != target->window)
            || (!mouse && gui.hwndFocus && rootWindow(gui.hwndFocus) != target->window)
            || GetForegroundWindow() != target->window) {
            return ClickResult::WaitingForWindow;
        }
    }
    if (mouse) {
        // Give applications that sample button state a distinct pressed phase.
        // The profile's independent click timer still controls down-to-down cadence.
        if (!SendInput(1, inputs, sizeof(INPUT))) return ClickResult::Failed;
        m_pendingRelease = inputs[1];
        m_releaseTimer.start(5);
        return ClickResult::Sent;
    }
    const UINT sent = SendInput(2, inputs, sizeof(INPUT));
    if (sent == 1) SendInput(1, &inputs[1], sizeof(INPUT));
    return sent == 2 ? ClickResult::Sent : ClickResult::Failed;
}

Clicker::ClickResult Clicker::postClick(int keyCode, WindowTarget& target)
{
    if (!matchesWindow(target.window, target.windowThread, target.windowProcess)) {
        return ClickResult::TargetUnavailable;
    }
    const bool resolved = resolveReceiver(target);
    HWND receiver = target.receiver;

    UINT downMessage, upMessage;
    WPARAM downParam, upParam;
    LPARAM downData, upData;
    if (isMouseButton(keyCode)) {
        POINT point = target.clientPoint;
        const bool minimized = IsIconic(target.window);
        if (!resolved || (!minimized && !containsPoint(receiver, point))) {
            // Some renderers collapse or destroy their child HWND when covered.
            // Never hit-test the desktop: another application may cover this spot.
            if (!target.windowPoint || (!minimized && !containsPoint(target.window, *target.windowPoint)))
                return ClickResult::WaitingForWindow;
            receiver = target.window;
            point = *target.windowPoint;
        }
        const auto& action = mouseActions[keyCodeToMouseButton(keyCode)];
        downMessage = action.messageDown;
        upMessage = action.messageUp;
        downParam = MAKEWPARAM(action.state, action.xButton);
        upParam = MAKEWPARAM(0, action.xButton);
        downData = upData = MAKELPARAM(point.x, point.y);
        // Some receivers use their last hover position rather than the button coordinates.
        if (!PostMessageW(receiver, WM_MOUSEMOVE, 0, downData)) return ClickResult::Failed;
    } else {
        if (!resolved) return ClickResult::WaitingForWindow;
        const UINT scan = MapVirtualKeyExW(keyCode, MAPVK_VK_TO_VSC_EX, GetKeyboardLayout(target.receiverThread));
        const UINT vk = MapVirtualKeyW(scan, MAPVK_VSC_TO_VK);
        const bool alt = keyCode == VK_MENU || keyCode == VK_LMENU || keyCode == VK_RMENU;
        const bool systemKey = alt || keyCode == VK_F10;
        downMessage = systemKey ? WM_SYSKEYDOWN : WM_KEYDOWN;
        upMessage = systemKey ? WM_SYSKEYUP : WM_KEYUP;
        // WM_KEY* uses the generic virtual key for left/right modifiers.
        const bool sidedModifier = keyCode >= VK_LSHIFT && keyCode <= VK_RMENU;
        downParam = upParam = sidedModifier && vk ? vk : static_cast<UINT>(keyCode);
        const DWORD keyData = 1u | (LOBYTE(scan) << 16) | (isExtendedKey(keyCode, scan) ? 1u << 24 : 0);
        downData = static_cast<LPARAM>(keyData | (alt ? 1u << 29 : 0));
        upData = static_cast<LPARAM>(keyData | (3u << 30));
    }

    if (!PostMessageW(receiver, downMessage, downParam, downData)) return ClickResult::Failed;
    if (PostMessageW(receiver, upMessage, upParam, upData)) return ClickResult::Sent;
    const bool sameReceiver = receiver == target.window
        ? matchesWindow(receiver, target.windowThread, target.windowProcess)
        : matchesWindow(receiver, target.receiverThread, target.receiverProcess)
            && rootWindow(receiver) == target.window;
    if (sameReceiver) PostMessageW(receiver, upMessage, upParam, upData);
    return ClickResult::Failed;
}

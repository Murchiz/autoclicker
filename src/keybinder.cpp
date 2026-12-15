#include "keybinder.h"
#include "clicker.h"

#include <QCoreApplication>
#include <QDebug>
#include <QMetaObject>

KeyBinder* KeyBinder::s_instance = nullptr;

namespace {
constexpr DWORD kInjectedMouseFlags = LLMHF_INJECTED | LLMHF_LOWER_IL_INJECTED;
constexpr DWORD kInjectedKeyboardFlags = LLKHF_INJECTED | LLKHF_LOWER_IL_INJECTED;

int mouseMessageToKeyCode(WPARAM message, const MSLLHOOKSTRUCT& info)
{
    switch (message) {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
        return VK_LBUTTON;
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
        return VK_RBUTTON;
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP:
        return VK_MBUTTON;
    case WM_XBUTTONDOWN:
    case WM_XBUTTONUP:
        return HIWORD(info.mouseData) == XBUTTON2 ? VK_XBUTTON2 : VK_XBUTTON1;
    default:
        return 0;
    }
}

bool isMousePressMessage(WPARAM message)
{
    return message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN ||
           message == WM_MBUTTONDOWN || message == WM_XBUTTONDOWN;
}

bool isMouseReleaseMessage(WPARAM message)
{
    return message == WM_LBUTTONUP || message == WM_RBUTTONUP ||
           message == WM_MBUTTONUP || message == WM_XBUTTONUP;
}
}

KeyBinder::KeyBinder(QObject* parent)
    : QObject(parent)
{
    s_instance = this;
    QCoreApplication::instance()->installNativeEventFilter(this);
    m_keyboardHook = SetWindowsHookExW(WH_KEYBOARD_LL, keyboardHookProc, nullptr, 0);
    m_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, mouseHookProc, nullptr, 0);

    if (!m_keyboardHook || !m_mouseHook) {
        qWarning() << "Failed to install input hooks:" << GetLastError();
    }

    m_hotkeyPollTimer = new QTimer(this);
    m_hotkeyPollTimer->setInterval(8);
    connect(m_hotkeyPollTimer, &QTimer::timeout, this, &KeyBinder::pollHotkeys);
}

KeyBinder::~KeyBinder()
{
    unregisterAllHotkeys();

    if (m_keyboardHook) {
        UnhookWindowsHookEx(m_keyboardHook);
        m_keyboardHook = nullptr;
    }

    if (m_mouseHook) {
        UnhookWindowsHookEx(m_mouseHook);
        m_mouseHook = nullptr;
    }

    if (QCoreApplication::instance()) {
        QCoreApplication::instance()->removeNativeEventFilter(this);
    }

    if (s_instance == this) {
        s_instance = nullptr;
    }
}

bool KeyBinder::nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result)
{
    Q_UNUSED(eventType)
    Q_UNUSED(result)

    auto* msg = reinterpret_cast<MSG*>(message);
    if (!msg || msg->message != WM_HOTKEY) {
        return false;
    }

    const int profileId = static_cast<int>(msg->wParam);
    if (!m_hotkeyMap.contains(profileId)) {
        return false;
    }

    const int keyCode = m_hotkeyMap.value(profileId);
    // With a hook, WM_HOTKEY duplicates the press and loses the injection tag.
    if (!m_keyboardHook && m_listeningMode == ListeningMode::None
        && HIWORD(msg->lParam) == keyCode) {
        emitHotkeyState(keyCode, true);
    }
    return false;
}

void KeyBinder::startListening(int profileId, ListeningMode mode)
{
    ++m_captureGeneration;
    m_capturePending = false;
    if (mode != ListeningMode::None) cancelPendingPresses();
    m_listeningProfileId = profileId;
    m_listeningMode = mode;
}

void KeyBinder::stopListening()
{
    startListening(-1, ListeningMode::None);
}

bool KeyBinder::registerHotkey(int profileId, int keyCode) {
    if (owner(keyCode) != -1 && owner(keyCode) != profileId) return false;
    unregisterHotkey(profileId);
    if (keyCode == 0) {
        return true;
    }
    m_hotkeyMap[profileId] = keyCode;
    m_hotkeyIdMap[keyCode] = profileId;
    // Mark the key as already pressed so the still-held key
    // doesn't immediately trigger hotkeyPressed after listening ends
    if (m_listeningMode == ListeningMode::Keybind || (GetAsyncKeyState(keyCode) & 0x8000))
        m_pressedHotkeys.insert(keyCode);
    registerWindowsHotkey(profileId, keyCode);
    updatePolling();
    return true;
}

void KeyBinder::unregisterHotkey(int profileId)
{
    if (!m_hotkeyMap.contains(profileId)) {
        return;
    }

    const int keyCode = m_hotkeyMap.take(profileId);
    m_hotkeyIdMap.remove(keyCode);
    m_pressedHotkeys.remove(keyCode);
    unregisterWindowsHotkey(profileId);
    updatePolling();
}

void KeyBinder::unregisterAllHotkeys()
{
    for (auto it = m_windowsHotkeyByProfile.cbegin(); it != m_windowsHotkeyByProfile.cend(); ++it) {
        UnregisterHotKey(nullptr, it.key());
    }
    m_windowsHotkeyByProfile.clear();
    m_hotkeyMap.clear();
    m_hotkeyIdMap.clear();
    m_pressedHotkeys.clear();
    updatePolling();
}

LRESULT CALLBACK KeyBinder::keyboardHookProc(int code, WPARAM wParam, LPARAM lParam)
{
    if (code >= 0 && s_instance) {
        const auto* info = reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);
        if (info->dwExtraInfo == Clicker::inputTag)
            return CallNextHookEx(nullptr, code, wParam, lParam);
        const bool pressed = wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN;
        const bool released = wParam == WM_KEYUP || wParam == WM_SYSKEYUP;
        if (pressed || released) {
            const int keyCode = static_cast<int>(info->vkCode);
            const bool injected = (info->flags & kInjectedKeyboardFlags) != 0;
            auto& swallowedKeys = s_instance->m_swallowedWindowPickKeys;
            if (!injected && swallowedKeys.contains(keyCode)) {
                if (released) {
                    swallowedKeys.remove(keyCode);
                    s_instance->emitHotkeyState(keyCode, false);
                }
                return 1;
            }
            if (!injected && pressed && s_instance->m_listeningMode == ListeningMode::Window
                && (keyCode == VK_F8 || keyCode == VK_ESCAPE)) {
                swallowedKeys.insert(keyCode);
                auto* binder = s_instance;
                QMetaObject::invokeMethod(binder, [binder, keyCode, generation = binder->m_captureGeneration] {
                    if (generation != binder->m_captureGeneration) return;
                    if (keyCode == VK_F8) emit binder->windowPickRequested(binder->m_listeningProfileId);
                    else emit binder->windowPickCanceled();
                }, Qt::QueuedConnection);
                return 1;
            }
            s_instance->handleKeyEvent(keyCode, pressed, injected);
        }
    }

    return CallNextHookEx(nullptr, code, wParam, lParam);
}

LRESULT CALLBACK KeyBinder::mouseHookProc(int code, WPARAM wParam, LPARAM lParam)
{
    if (code >= 0 && s_instance) {
        const auto* info = reinterpret_cast<MSLLHOOKSTRUCT*>(lParam);
        if (info->dwExtraInfo == Clicker::inputTag)
            return CallNextHookEx(nullptr, code, wParam, lParam);
        const int keyCode = mouseMessageToKeyCode(wParam, *info);
        if (keyCode != 0) {
            const bool pressed = isMousePressMessage(wParam);
            const bool released = isMouseReleaseMessage(wParam);
            if (pressed || released) {
                s_instance->handleKeyEvent(keyCode, pressed,
                                           (info->flags & kInjectedMouseFlags) != 0);
            }
        }
    }

    return CallNextHookEx(nullptr, code, wParam, lParam);
}

void KeyBinder::handleKeyEvent(int keyCode, bool pressed, bool injected)
{
    if (injected && m_hotkeyIdMap.contains(keyCode)) {
        return;
    }

    if (m_listeningMode != ListeningMode::None && pressed) {
        if (m_listeningMode != ListeningMode::Window && !m_capturePending) {
            m_capturePending = true;
            QMetaObject::invokeMethod(this, [this, keyCode, generation = m_captureGeneration] {
                if (generation == m_captureGeneration) emitDetection(keyCode);
            }, Qt::QueuedConnection);
        }
        return;
    }

    emitHotkeyState(keyCode, pressed);
}

void KeyBinder::emitDetection(int keyCode)
{
    const int profileId = m_listeningProfileId;
    const QString keyName = Clicker::keyCodeToString(keyCode);

    if (m_listeningMode == ListeningMode::TargetButton) {
        emit targetButtonDetected(profileId, keyCode, keyName);
    } else {
        emit keybindDetected(profileId, keyCode, keyName);
    }
}

void KeyBinder::emitHotkeyState(int keyCode, bool pressed)
{
    if (!m_hotkeyIdMap.contains(keyCode)) {
        return;
    }

    const int profileId = m_hotkeyIdMap.value(keyCode);

    if (pressed) {
        if (m_pressedHotkeys.contains(keyCode)) {
            return;
        }
        m_pressedHotkeys.insert(keyCode);
        updatePolling();
        QMetaObject::invokeMethod(this, [this, profileId, keyCode, generation = m_pressGeneration] {
            if (generation == m_pressGeneration && owner(keyCode) == profileId)
                emit hotkeyPressed(profileId);
        }, Qt::QueuedConnection);
        return;
    }

    if (!m_pressedHotkeys.contains(keyCode)) {
        return;
    }

    m_pressedHotkeys.remove(keyCode);
    updatePolling();
    QMetaObject::invokeMethod(this, [this, profileId, keyCode] {
        if (owner(keyCode) == profileId) emit hotkeyReleased(profileId);
    }, Qt::QueuedConnection);
}

void KeyBinder::updatePolling()
{
    // Hooks handle normal transitions. Recover missed releases while held,
    // or poll for presses too if Windows refused a hook.
    const bool needed = !m_pressedHotkeys.isEmpty() || (!hooksReady() && !m_hotkeyIdMap.isEmpty());
    if (needed && !m_hotkeyPollTimer->isActive()) m_hotkeyPollTimer->start();
    if (!needed) m_hotkeyPollTimer->stop();
}

void KeyBinder::pollHotkeys()
{
    for (auto it = m_hotkeyIdMap.cbegin(); it != m_hotkeyIdMap.cend(); ++it) {
        const int keyCode = it.key();
        const bool hooked = Clicker::isMouseButton(keyCode) ? m_mouseHook != nullptr : m_keyboardHook != nullptr;
        if (!m_pressedHotkeys.contains(keyCode) && (hooked || m_listeningMode != ListeningMode::None))
            continue;
        if (m_swallowedWindowPickKeys.contains(keyCode)) {
            continue;
        }
        const bool pressed = (GetAsyncKeyState(static_cast<int>(keyCode)) & 0x8000) != 0;
        emitHotkeyState(keyCode, pressed);
    }
}

bool KeyBinder::canUseWindowsHotkeyApi(int keyCode) const
{
    if (Clicker::isMouseButton(keyCode)) {
        return false;
    }

    return keyCode != VK_SHIFT && keyCode != VK_CONTROL && keyCode != VK_MENU;
}

void KeyBinder::registerWindowsHotkey(int profileId, int keyCode)
{
    if (!canUseWindowsHotkeyApi(keyCode)) {
        return;
    }

    if (RegisterHotKey(nullptr, profileId, MOD_NOREPEAT, static_cast<UINT>(keyCode)) != 0) {
        m_windowsHotkeyByProfile.insert(profileId, keyCode);
        return;
    }

    qWarning() << "RegisterHotKey failed for profile" << profileId
               << "key" << keyCode << "error:" << GetLastError();
}

void KeyBinder::unregisterWindowsHotkey(int profileId)
{
    if (!m_windowsHotkeyByProfile.contains(profileId)) {
        return;
    }

    UnregisterHotKey(nullptr, profileId);
    m_windowsHotkeyByProfile.remove(profileId);
}

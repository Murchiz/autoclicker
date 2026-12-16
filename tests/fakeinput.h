#pragma once
#include <QtCore/QObject>
#include <windows.h>
#include <chrono>
#include <vector>

namespace fake {
inline DWORD clickerProcess = GetCurrentProcessId();
inline HOOKPROC keyboard = nullptr, mouse = nullptr;
inline HHOOK hook(int kind, HOOKPROC callback, HINSTANCE, DWORD)
{
    (kind == WH_KEYBOARD_LL ? keyboard : mouse) = callback;
    return reinterpret_cast<HHOOK>(1);
}
inline int calls = 0;
inline UINT accepted = 2;
inline INPUT last{};
inline std::vector<std::chrono::steady_clock::time_point> times;
inline UINT send(UINT count, INPUT* inputs, int)
{
    ++calls;
    // Benchmark click starts, not the separate mouse-up calls.
    constexpr DWORD mouseUp = MOUSEEVENTF_LEFTUP | MOUSEEVENTF_RIGHTUP | MOUSEEVENTF_MIDDLEUP | MOUSEEVENTF_XUP;
    if (inputs[0].type != INPUT_MOUSE || !(inputs[0].mi.dwFlags & mouseUp))
        times.push_back(std::chrono::steady_clock::now());
    last = inputs[0];
    return qMin(count, accepted);
}
inline int posts = 0;
inline MSG lastPosts[3]{};
inline BOOL post(HWND window, UINT message, WPARAM param, LPARAM data)
{
    lastPosts[posts % 3] = {window, message, param, data};
    return ++posts != 2;
}
}
#define GetCurrentProcessId() fake::clickerProcess
#define SetWindowsHookExW fake::hook
#define UnhookWindowsHookEx(...) TRUE
#define CallNextHookEx(...) 0
#define RegisterHotKey(...) TRUE
#define UnregisterHotKey(...) TRUE
#define GetAsyncKeyState(...) 0
#define SendInput fake::send
#define PostMessageW fake::post

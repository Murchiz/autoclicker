# AutoClicker

A modern autoclicker application built with C++ and Qt/QML featuring a clean, dark-themed interface.

## Features

- **Flexible Button Selection**: Choose any mouse button or keyboard key for autoclicking by simply pressing it once
- **Customizable Click Frequency**: Set click intervals and enable random frequency variation between min/max values
- **Two Activation Modes**:
  - **Toggle Mode**: Press the keybind once to start, press again to stop
  - **Hold Mode**: Clicks only while the keybind is held down
- **Multiple Profiles**: Create and manage multiple autoclick profiles, each with its own keybind
- **Window Targeting**: Restrict a profile to one window using foreground `SendInput` or background `PostMessageW`
- **Comprehensive Key Support**: Supports all standard keyboard keys including letter keys, numbers, function keys, navigation keys, numpad, mouse buttons, media keys, and modifier keys

## Requirements

- **CMake** 3.25 or higher
- **Ninja**
- **Qt 6** (Core, Gui, Quick, Qml modules)
- **C++23** compatible compiler (MSVC 2022 recommended)
- **Windows** (uses Win32 API for input simulation and global hotkeys)

> **Note:** Some games and applications with anti-cheat or input protection systems (e.g., Genshin Impact) may require running the autoclicker as administrator for the simulated input to register.

## Usage

1. **Launch the application** - The main window displays the autoclicker interface
2. **Add a Profile** - Click the "+ Add Profile" button at the bottom
3. **Configure the Profile**:
   - **Target Button**: Click the "Click to set" button and press any key or mouse button to select what will be autoclicked
   - **Keybind**: Click the "Click to set" button and press any key or mouse button to set the activation keybind
   - **Frequency**: Use the spinbox to set the click interval in seconds
   - **Mode**: Choose between Toggle or Hold mode
   - **Send input to**: Leave it on **Any window** for the original unrestricted behavior, or select `SendInput` or `PostMessageW`. Click **Pick window**, hover over the spot or control inside the desired window, and press **F8**. Press **Esc** to cancel.
4. **Activate**: Press your configured keybind to start/stop (Toggle) or hold (Hold) autoclicking
> For games with anti-cheat or input protection (e.g., Genshin Impact), run the application as administrator.

### Window-targeting methods

| Method | How it works | Pros | Cons |
| --- | --- | --- | --- |
| `SendInput` | Injects Windows mouse or keyboard input only while the selected window is foreground and the cursor is over it. Mouse clicks use the live cursor position. | Works with more apps. Pauses and resumes automatically without replaying missed clicks. | Cannot run in the background. Windows decides where to deliver injected input; the foreground and cursor checks are not atomic with delivery. Some apps block simulated input. |
| `PostMessageW` | Posts mouse or keyboard messages to the window or native control picked with **F8**. Mouse clicks use the saved client-area point. | Can work while another window is foreground, without moving the cursor or explicitly activating the target. | Apps that use raw input or ignore posted messages may not respond. Windows can also block messages to higher-privilege apps. |

AutoClicker saves profile edits, including the selected window, method and click point, as you make them. Profiles start stopped. On activation after a restart, AutoClicker looks for one visible window with the saved executable path, window class and exact title. For `PostMessageW`, it also matches the selected child control by class and ID and restores the click point relative to that control. If the target closes, the profile stops but keeps the selection. Reopen the target and start the profile again. If the title changed or multiple windows or controls match, use **Pick window** again.

## Building

```bash
# Configure release preset
cmake --preset cmake-release

# Build
cmake --build --preset cmake-release

# Deploy self-contained folder to build/install/cmake-release/
cmake --build --preset cmake-release-install
```

## Architecture

- **Clicker**: Handles keyboard and mouse input with `SendInput` and `PostMessageW`, including window matching and client coordinates. Maintains the virtual key map.
- **KeyBinder**: Implements `QAbstractNativeEventFilter` to capture global keyboard and mouse events. Uses `RegisterHotKey` and low-level hooks for all types of input.
- **AutoClickerController**: `QAbstractListModel` exposing profile data to QML. Manages timers for each active profile.
- **ClickProfile**: Data model representing a single autoclick configuration with properties for target button, keybind, frequency, and mode.

## License

This project is provided as-is for educational and personal use.

## Author

[Murchiz](https://github.com/Murchiz)

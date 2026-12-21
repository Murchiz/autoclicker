# AutoClicker

A modern autoclicker application built with C++ and Qt/QML featuring a clean, dark-themed interface.

## Features

- **Flexible Button Selection**: Choose any mouse button or keyboard key for autoclicking by simply pressing it once
- **Customizable Click Interval**: Set a fixed interval or randomize it between minimum and maximum values
- **Two Activation Modes**:
  - **Toggle Mode**: Press the keybind once to start, press again to stop
  - **Hold Mode**: Clicks only while the keybind is held down
- **Multiple Profiles**: Create and manage multiple autoclick profiles, each with its own keybind
- **Window Targeting**: Restrict a profile to one window using foreground `SendInput` or background `PostMessageW`
- **Comprehensive Key Support**: Supports all standard keyboard keys including letter keys, numbers, function keys, navigation keys, numpad, mouse buttons, media keys, and modifier keys

## Windows downloads

Choose a [release](https://github.com/Murchiz/autoclicker/releases/latest) for Windows 10 (1809 or later) or Windows 11 x64. Both downloads include Qt.

- **Setup.exe** installs for the current user, adds a Start menu shortcut and offers Microsoft's Visual C++ download if the runtime is missing or outdated. Run that prerequisite, then retry setup.
- **Portable ZIP** extracts with Windows Explorer. Install the [Microsoft Visual C++ x64 Redistributable](https://aka.ms/vc14/vc_redist.x64.exe) if needed. Extract each new version to a fresh folder and run `bin\autoclicker.exe`. Portable copies make no update checks.

Both versions share the same per-user profiles and language settings. The app defaults to Direct3D 11. Set `QSG_RHI_BACKEND` to `d3d12` or `vulkan` to override it on compatible systems, or set `QT_QUICK_BACKEND=software`. If Qt reports a graphics initialization error, AutoClicker retries once with software rendering.

Installed release builds check GitHub for stable versions on startup at most once per day. They download in the background, display a notice when ready and apply the update on normal exit without reopening the app. Close other instances first. Elevated sessions skip updates. If a newer Visual C++ runtime is needed or Windows blocks installation, run the latest setup manually. The executable has no Authenticode certificate, so Windows may display an unknown publisher warning.

## Build requirements

- **CMake** 3.25 or higher
- **Ninja**
- **Qt 6** (CI uses 6.12.1 with Core, Gui, Quick, Qml, Network and Quick Controls)
- **C++23** compatible compiler (MSVC 2022 recommended)
- **Windows** (uses Win32 API for input simulation and global hotkeys)

> **Note:** Some games and applications with anti-cheat or input protection systems (e.g., Genshin Impact) may require running the autoclicker as administrator for the simulated input to register.

## Usage

1. **Launch the application** - The main window displays the autoclicker interface
2. **Add a Profile** - Click the "+ Add Profile" button at the bottom
3. **Configure the Profile**:
   - **Target Button**: Click the "Click to set" button and press any key or mouse button to select what will be autoclicked
   - **Keybind**: Click the "Click to set" button and press any key or mouse button to set the activation keybind
   - **Interval**: Enter 0.01–100 seconds. Hover over the interval label for the maximum clicks per second.
   - **Mode**: Choose between Toggle or Hold mode
   - **Send input to**: Leave it on **Any window** for the original unrestricted behavior, or select `SendInput` or `PostMessageW`. Click **Pick window**, hover over the spot or control inside the desired window, and press **F8**. Press **Esc** to cancel.
4. **Activate**: Press your configured keybind to start/stop (Toggle) or hold (Hold) autoclicking

Keybinds are unique. **Duplicate** copies the settings without the keybind and starts stopped. For older saved profiles sharing a key, the first keeps it. Recording a new target or keybind stops that profile. **Stop all** stops all running profiles.

> For games with anti-cheat or input protection (e.g., Genshin Impact), run the application as administrator.

### Window-targeting methods

| Method | How it works | Pros | Cons |
| --- | --- | --- | --- |
| `SendInput` | Injects Windows mouse or keyboard input only while the selected window is foreground and the cursor is over it. Mouse clicks use the live cursor position. | Works with more apps. Pauses and resumes automatically without replaying missed clicks. | Cannot run in the background. Windows decides where to deliver injected input; the foreground and cursor checks are not atomic with delivery. Some apps block simulated input. |
| `PostMessageW` | Posts mouse or keyboard messages to the window or native control picked with **F8**. Mouse clicks use the saved client-area point. | Can work while another window is foreground, without moving the cursor or explicitly activating the target. | Apps that use raw input or ignore posted messages may not respond. Windows can also block messages to higher-privilege apps. |

AutoClicker saves profile edits, including the selected window, method and click point, as you make them. Profiles start stopped. If the target closes, the profile stops but keeps the selection. Reopen the target and start the profile again.

On restart, AutoClicker looks for one visible window with the saved executable path, window class and exact title. If no title matches, `PostMessageW` accepts a changed title only when exactly one visible window matches the executable and class. This identifies a window, not a browser tab. `PostMessageW` also matches the selected child control by class and ID and restores the click point relative to that control. If the match is ambiguous on startup, use **Pick window** again.

`PostMessageW` does not require focus. If a background app removes or shrinks the selected control, mouse clicks go to the equivalent position in the same top-level window until the control is usable again. If neither position is available, clicking pauses. Some apps ignore messages sent to the top-level window. Keyboard messages wait for the selected control rather than going to a different receiver.

`SendInput` and **Any window** issue mouse-down and mouse-up separately, aiming for a 5 ms press. The configured interval is measured between presses, not from release to the next press.

## Building

```bash
# Configure release preset
cmake --preset cmake-release

# Build
cmake --build --preset cmake-release

# Deploy the Qt bundle to build/install/cmake-release/
cmake --build --preset cmake-release-install
```

### Packaging and release signing

From an x64 MSVC developer PowerShell with 7-Zip and Inno Setup on PATH, run `./packaging/package.ps1` after building. Pass `-Iscc 'path\to\ISCC.exe'` if needed. Each run creates a clean package directory under the build tree. The script enforces the strict 20,000,000-byte ZIP limit and compares every file after Windows extraction. Run `./tests/packaged-renderers.ps1 -PackageDir <package-directory> -Qt <Qt-prefix>` on a machine with compatible drivers to test all four rendering paths using isolated inputs.

Before the **first** release, generate one RSA-3072 private key outside this checkout with `openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:3072 -out autoclicker-release.pem`. Store the entire PEM as the GitHub Actions secret `UPDATE_PRIVATE_KEY`, restrict release workflows to trusted revisions, and keep an offline backup. Never commit the key. Losing or replacing it requires users of existing builds to upgrade manually.

1. Update the CMake project version to a new numeric `X.Y.Z`. Push a matching `vX.Y.Z` tag or dispatch the release workflow. Use the prerelease option for test releases.
2. CI derives the public key for the executable and signs the installer size, version and SHA-256 digest with RSA-PSS/SHA-256. It publishes the versioned installer, portable ZIP and `update.json`. Release builds fail without the secret. Ordinary developer/PR builds omit the key and never check for updates.
3. Keep the GitHub latest release pointing at the newest stable version. Installed copies verify the signed manifest with Windows CNG and check the installer hash again before launch. The updater only accepts newer versions from the configured repository. It caches the pending update under the app's local data directory until a successful upgrade.

For release validation, install a previous signed build in a clean Windows VM, edit a profile, launch as a standard user after the next stable release, and close when the update notice appears. Confirm the new version is installed without a restart, profiles remain stopped and preferences survive. Repeat with the network disconnected and verify that the portable copy still runs independently.

## Tests and performance comparison

Run in a Developer PowerShell with MSVC, Ninja, Qt 6 (including Qt Test and Quick Controls), and Qt's `bin` directory on `PATH`. The normal build includes tests unless configured with `-DBUILD_TESTING=OFF`. With Node.js available at configure time, CTest also exercises signed updates using an ephemeral key and simulated network replies.

```powershell
ctest --test-dir build/cmake-release --output-on-failure
.\build\cmake-release\tests\performance.exe
```

For a side-by-side Release comparison, compile the same benchmark against the original backend and the current sources. The optional summary script requires Node.js:

```powershell
New-Item -ItemType Directory -Force build | Out-Null
git archive --format=zip -o build/before.zip 99b37c86255a56a73f8a6a7fad8056ea4bd6b8a0 src
Expand-Archive build/before.zip build/before -Force
cmake --preset cmake-release "-DBASELINE_SRC:PATH=$PWD/build/before/src" -DBUILD_TESTING=ON
cmake --build --preset cmake-release --target performance_before performance
node tests/compare.mjs build/cmake-release 3
```

The script alternates execution order, prints medians and percentage changes, and writes raw samples to `build/cmake-release/performance.csv`. Clear the optional baseline with `cmake --preset cmake-release -UBASELINE_SRC` before removing the extracted sources.

GitHub Actions runs this comparison three times per revision on pull requests to `main`, pushes to `main` and manual non-release builds. The **Build and Release** run summary shows medians and changes against the fixed `99b37c8` baseline (not the previous commit). Download the raw `performance.csv` from the **AutoClicker-benchmarks-windows-x64** artifact for 14 days. Timing changes do not fail the build; benchmark execution errors do. Release builds skip the comparison.

The benchmark runs the Qt backend idle for 10 seconds, then schedules one profile at 10 ms for 5 seconds, then measures loading 10 profiles, changing a setting 200 times and closing with a final flush. It uses isolated temporary INI settings and intercepts Windows hooks, hotkey registration and input delivery. No desktop clicks are sent. It measures scheduling and persistence, not GUI rendering, Windows input delivery or registry performance.

`cpu_ms` is process kernel + user time from `GetProcessTimes`; `core_pct` is relative to one logical CPU. Zero can mean below the counter resolution. Compare CPU time and elapsed time for edits, not CPU percentage alone. `polls` counts hotkey timer callbacks, not all OS wakeups. `clicks` and `mean_interval_ms` check that less CPU work didn't come from skipping clicks. Run on a quiet machine; timing and CPU figures are diagnostic rather than CI thresholds.

## Architecture

- **Clicker**: Handles keyboard and mouse input with `SendInput` and `PostMessageW`, including window matching and client coordinates. Maintains the virtual key map.
- **KeyBinder**: Implements `QAbstractNativeEventFilter` to capture global keyboard and mouse events. Uses `RegisterHotKey` and low-level hooks for all types of input.
- **AutoClickerController**: `QAbstractListModel` exposing profiles to QML. Schedules clicks, batches settings writes after 250 ms of inactivity and flushes pending edits on normal shutdown.
- **ClickProfile**: Owns a precise timer (repeating for fixed intervals, single-shot for randomized intervals) and validates click intervals. Saved settings retain the original frequency keys for compatibility.

## License

This project is provided as-is for educational and personal use.

## Author

[Murchiz](https://github.com/Murchiz)

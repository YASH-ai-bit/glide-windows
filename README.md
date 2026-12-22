# Glide

Three-finger app switching for Windows, built in native C++.

[**Download Glide for Windows 11 x64**](https://github.com/YASH-ai-bit/glide-windows/releases/latest/download/Glide-Setup-x64.exe) · [All releases and checksums](https://github.com/YASH-ai-bit/glide-windows/releases)

Glide lets you slide between open application windows with a Precision Touchpad. Live previews follow your fingers, the incoming window prepares its layout during the drag, and releasing completes the switch or returns to the current app.

The project is experimental and currently supports one display on Windows 11. It uses Win32, HID and Desktop Window Manager APIs, with no third-party animation framework, UI toolkit or .NET runtime.

## Features

- Live compositor previews that continue updating during a swipe.
- Incoming windows prepared before commit, with optional fitting to the screen.
- Direct finger tracking, velocity-aware commits and a smooth, speed-limited release.
- Elastic boundaries and optional wrapping between the last and first window.
- A rolling queue: chain rapid swipes or drag across multiple windows without waiting for each switch to finish.
- Optional minimized-window inclusion, with placement restored on cancellation.
- A tray interface, keyboard shortcuts and saved preferences.
- Focus handoff designed to avoid taskbar attention flashes.

Glide switches individual application windows on the current desktop. Its motion is inspired by macOS; it does not implement macOS Spaces or replace the Windows compositor.

## Install Glide

You'll need **Windows 11 x64**, a **Windows Precision Touchpad**, and **one connected display**.

1. Download and run [Glide-Setup-x64.exe](https://github.com/YASH-ai-bit/glide-windows/releases/latest/download/Glide-Setup-x64.exe). The installer is unsigned, so Windows may show an unknown publisher warning.
2. If Glide is already running, choose **Yes** when Setup offers to save your settings and close it.
3. Follow the installer and launch Glide from the final screen or the Start menu. The desktop shortcut is optional.

Setup installs for your account without administrator access. The default location is `%LOCALAPPDATA%\Programs\Glide`. To update, quit Glide and run the latest installer. To uninstall, open **Settings > Apps > Installed apps** and select **Glide > Uninstall**. Your existing settings and logs stay in `%LOCALAPPDATA%\Glide`.

### Configure the gesture

1. Open **Settings > Bluetooth & devices > Touchpad > Three-finger gestures**.
2. Set **Swipes** to **Nothing** so the Windows gesture does not compete with Glide.
3. Open Glide and choose **Enable swipes** if it is not already active.
4. Choose **Hide to tray**, return to an application and swipe horizontally with three fingers.

Glide enables automatically when it detects a Precision Touchpad and the Windows swipe action is already disabled. It reads that Windows setting without changing it.

## Controls

| Action | Control |
| --- | --- |
| Reveal the next or previous window | Three-finger horizontal swipe |
| Complete a switch | Release after dragging far enough, or flick |
| Return to the current window | Reverse direction or release a short, slow drag |
| Catch an ongoing transition | Put three fingers down and continue dragging |
| Advance through several apps quickly | Repeat the flick while the strip is still moving |
| Cancel an active transition | `Esc` |
| Enable or pause swipes | `Ctrl + Alt + G` |
| Pause immediately | `Ctrl + Alt + Esc` |
| Open the controls | Open Glide again from Start or double-click the tray icon |
| Exit Glide | Close the control window or choose **Quit** in the tray menu |

Windows retain a stable order while Glide runs. Newly opened windows join the end.

## Settings

| Setting | Default | Behavior |
| --- | --- | --- |
| Include minimized windows | Off | Adds minimized windows to the swipe order. |
| Wrap from the last window to the first | Off | Makes the order circular. Otherwise, the ends use elastic resistance. |
| Fit incoming windows during the swipe | On | Maximizes eligible incoming windows while the drag is underway. |
| Swipe sensitivity | 1.85 | Adjusts how far previews move relative to your fingers. |

Fitting changes the real incoming window's layout, not just its preview. Committing leaves it maximized, with its previous normal bounds available through Restore. Canceling returns it to its original placement. Non-resizable windows retain their dimensions.

When minimized windows are included, revealed windows and the chosen destination are restored. At the end of a chain, passed-over windows return to their original placement; the final chosen window stays open. Canceling returns all temporarily restored windows to their original minimized state, including their maximize-on-restore preference.

Preferences are stored in `%LOCALAPPDATA%\Glide\settings.ini`. Logs are stored in `%LOCALAPPDATA%\Glide\native.log`.

## How the motion works

Glide registers neighboring live views on three-finger touch-down. The first horizontal movement starts preparing the incoming window, independently of the commit decision. Source geometry is refreshed every frame so the preview stays aligned with the application's layout.

Position follows the fingers directly. Recent velocity predicts intent, and separate commit and cancellation thresholds prevent small fluctuations from changing the decision. Previews translate without a scale or zoom effect. Glide also disables the Windows show/hide transition on its own cover.

The strip keeps its window order throughout a chain and loads neighboring live surfaces as needed. Catching an unfinished switch keeps the displayed position; another flick advances from the pending destination, so rapid swipes can reach the third, fourth or later app without settling at each one. A long drag can cross multiple pages too.

The outgoing window keeps its size and slides alongside the incoming window, with each preview clipped to its own page. Release starts from the last submitted frame, ramps briefly into steady travel, then brakes near the edge. A committed window carries through even if you hold partway and lift with no remaining finger velocity. Focus transfers near the end, and the final frame gets a compositor-paced tick before the cover disappears. Actual completion time also depends on display scheduling and the target application's response.

See [MATH.md](MATH.md) for the formulas and [RESEARCH.md](RESEARCH.md) for implementation references.

## Build from source

Install Visual Studio or Visual Studio Build Tools with the **Desktop development with C++** workload, including an x64 MSVC compiler and a Windows SDK. The PowerShell build locates MSVC through `vswhere`.

```powershell
git clone https://github.com/YASH-ai-bit/glide-windows.git
cd glide-windows
.\build.ps1
.\Glide.exe
```

The build writes the application and test executable to `artifacts/native/`. It also copies the application to the project root if that copy is not running. Use `.\Glide.exe --tray` to start directly in the tray.

### Build and publish the installer

With [Inno Setup 6.3 or later](https://jrsoftware.org/isinfo.php) installed, run `.\build-installer.ps1` to rebuild Glide, run the native tests and create `Glide-Setup-x64.exe` and `SHA256SUMS.txt` in `artifacts/release/`. For a custom compiler location, pass `-Iscc 'C:\path\to\ISCC.exe'`.

The [Windows installer workflow](https://github.com/YASH-ai-bit/glide-windows/actions/workflows/windows.yml) tests installation, launch, shortcuts, reinstallation, removal and settings retention on a clean Windows runner. Pushes to `main` produce a downloadable test build. To publish a GitHub Release, set the version in `native/app.manifest` to `X.Y.Z.0`, commit it, and push a matching `vX.Y.Z` tag. Only a matching tag with passing tests publishes a release.

## Verification

```powershell
# Deterministic motion and input checks
.\artifacts\native\Glide.Tests.exe

# Touchpad detection and window discovery
.\artifacts\native\Glide.Tests.exe --diagnose

# Interactive compositor, layout and focus checks
.\artifacts\native\Glide.Tests.exe --integration
```

The integration suite creates temporary test applications and visibly switches between them. It checks live rendering, layout preparation before release, cancellation, minimized-window state, focus, interruption and taskbar flash events. One deliberate fixture flash calibrates the observer before measured transitions. Run this suite in an interactive desktop session; its fixtures close afterward.

The recorded native 0.8 run passed **5,070 deterministic assertions** and the integration checks, including a held halfway commit, four-app rapid chaining, multi-page dragging, reverse flicks, full-queue wrapping, fixed preview geometry, no resize after release and no observed taskbar attention flashes during measured fixture transitions. These tests do not measure physical finger-to-display latency or guarantee the same behavior in every application. See [VERIFICATION.md](VERIFICATION.md) for methods and results.

## Development

```powershell
# Rebuild the application and diagnostics
.\build.ps1

# Rebuild only the test executable
.\build.ps1 -TestsOnly

# Build into artifacts/native without copying the app to the project root
.\build-native.ps1

# Gracefully stop this checkout's running app, including a tray instance
.\artifacts\native\Glide.Tests.exe --stop-running
```

Run the stop command from the project directory. It verifies the running executable's path before requesting shutdown.

If the root executable is running, the build leaves it open and keeps the new binary in `artifacts/native/`. Close Glide, copy that binary to the root and reopen it to use the new build.

| File | Responsibility |
| --- | --- |
| `native/glide.cpp` | Lifecycle, native controls, tray and input routing |
| `native/touchpad.hpp` | Raw HID input and hybrid contact reports |
| `native/motion.hpp` | Recognition, velocity, commit intent and release curves |
| `native/platform.hpp` | Window discovery, DWM views, focus transfer and frame pacing |
| `native/transition.hpp` | Preparation, presentation, fitting and rollback |
| `native/settings.hpp` | Saved preferences |
| `native/tests.cpp` | Deterministic tests, compositor fixtures and diagnostics |

## Current limitations

- Only one connected display is supported.
- Precision Touchpad detection and report formats may vary between devices.
- Hidden-to-tray, cloaked, disabled and tool windows are excluded.
- Suspended or unresponsive applications may need time to resume rendering.
- Protected content and exclusive full-screen applications may not appear correctly.
- Non-resizable windows and windows with fitting disabled leave unused space around their previews.
- Normal Windows taskbar indicators and application-generated notifications remain active.

The application makes no network requests and does not record window images. An optional test helper can capture Glide's own controls for visual verification. Glide does not install itself at startup. If you stop using it, restore your preferred Windows three-finger action in Touchpad settings.

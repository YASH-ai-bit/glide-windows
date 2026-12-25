# Glide

Three-finger app switching for Windows, built in native C++.

[**Download Glide for Windows 11 x64**](https://github.com/YASH-ai-bit/glide-windows/releases/latest/download/Glide-Setup-x64.exe) · [All releases and checksums](https://github.com/YASH-ai-bit/glide-windows/releases)

Glide lets you slide between open application windows with a Precision Touchpad. Live previews follow your fingers, the incoming window prepares its layout during the drag, and releasing completes the switch or returns to the current app.

The project is experimental and currently supports one display on Windows 11. It uses Win32, HID and Desktop Window Manager APIs, with no third-party animation framework, UI toolkit or .NET runtime.

## Features

- Live compositor previews that continue updating during a swipe.
- Incoming windows prepared before commit, with optional fitting to the screen.
- Direct finger tracking, touchpad scan timing and a release calibrated against two recorded macOS Spaces switches.
- Elastic boundaries and optional wrapping between the last and first window.
- A rolling queue that lets you chain rapid swipes across multiple windows.
- Optional minimized-window inclusion, with placement restored on cancellation.
- A tray interface, keyboard shortcuts and saved preferences.
- Focus handoff designed to avoid taskbar attention flashes.

Glide switches individual application windows on the current desktop. The motion is modeled on macOS Spaces. [See the recorded comparison and its limits](RESEARCH.md#measuring-the-spaces-slide).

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

When minimized windows are included, revealed windows and the chosen destination are restored. Once the destination has focus, passed-over windows return to their original placement as they move fully offscreen. The final chosen window stays open. Canceling returns all temporarily restored windows to their original minimized state, including their maximize-on-restore preference.

Preferences are stored in `%LOCALAPPDATA%\Glide\settings.ini`. Logs are stored in `%LOCALAPPDATA%\Glide\native.log`.

## How the motion works

Glide registers live views when three fingers touch down. The first horizontal movement prepares the incoming window. Position follows your fingers directly. Touchpad scan timing helps estimate velocity when Windows delivers multiple samples together.

The windows share a single sliding strip with a narrow black gap. Both previews keep their size as they move. Release starts at the last displayed position, carries your velocity into the slide and slows down progressively. A held gesture past the commit point completes even if you lift with no remaining velocity.

Keyboard focus transfers before the visual motion ends. Moving the pointer shortens the remaining movement once the destination is ready. You can catch the strip throughout the slide and flick again to advance another app or reverse direction. A long drag can cross multiple pages too.

See [MATH.md](MATH.md) for the formulas and [RESEARCH.md](RESEARCH.md) for the frame-by-frame comparison.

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

# Print reference and modeled positions as CSV
.\artifacts\native\Glide.Tests.exe --motion-samples

# Touchpad detection and window discovery
.\artifacts\native\Glide.Tests.exe --diagnose

# Interactive compositor, layout and focus checks
.\artifacts\native\Glide.Tests.exe --integration
```

The integration suite creates temporary test applications and visibly switches between them. It checks live rendering, layout preparation before release, cancellation, minimized-window state, focus, interruption and taskbar flash events. One deliberate fixture flash calibrates the observer before measured transitions. Run this suite in an interactive desktop session; its fixtures close afterward.

The recorded 0.9.0 run passed **5,093 deterministic assertions** and the interactive checks. In the six repeated switches, median keyboard handoff took 132 ms and the slide finished in 640 ms. Moving the pointer at 200 ms in a separate trial shortened the slide to 269 ms. These timings start at simulated finger lift. See [VERIFICATION.md](VERIFICATION.md) for methods and limitations.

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
- Clicks on moving previews are absorbed until the slide finishes. Moving the pointer speeds up the finish.
- Suspended or unresponsive applications may need time to resume rendering.
- Protected content and exclusive full-screen applications may not appear correctly.
- Non-resizable windows and windows with fitting disabled leave unused space around their previews.
- Normal Windows taskbar indicators and application-generated notifications remain active.

The application makes no network requests and does not record window images. An optional test helper can capture Glide's own controls for visual verification. Glide does not install itself at startup. If you stop using it, restore your preferred Windows three-finger action in Touchpad settings.

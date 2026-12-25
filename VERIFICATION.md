# Native build verification

## Native 0.9.0 on Windows 11

Tested on 2026-12-25 on one 1,920 × 1,080 display at 60 Hz with one Precision Touchpad detected. The MSVC x64 build completed without warnings. The test executable passed 5,093 deterministic assertions, including the [two reference traces](RESEARCH.md), grouped input reports across a scan-counter wrap, interruption and exact endpoints.

### Cross-process fixture results

| Scenario | Keyboard focus after release | Cover removed after release |
| --- | ---: | ---: |
| Selected minimized app | 148.9 ms | 650.8 ms |
| Six alternating swipes, median | 132.1 ms | 639.8 ms |
| Six alternating swipes, worst | 133.9 ms | 649.5 ms |
| Hold at 40%, then lift at zero speed | 143.7 ms | 650.8 ms |
| Simulated pointer movement at 200 ms | Before 200 ms | 269.3 ms |

Each alternating swipe started at 40% displayed progress with a release speed of 2.5 pages per second. These times start at a synthetic release in the harness. The focus measurement observes the foreground window. Visual completion measures the compositor-paced tick when Glide removes its cover. The pointer test called the movement handler with an offset position and left the system cursor alone.

Incoming layout was ready 13.4 ms after the request in the fitting fixture, with zero further resizes after release. All 30 focus requests succeeded. A deliberate fixture flash calibrated the shell observer, which then recorded zero attention flashes during the measured switches.

The four-app checks exercised a rapid chain, a long drag, a reversal and a complete wrap. The suite verified that a skipped app returned to its minimized state behind the cover once fully offscreen. A scanline through the third and fourth test windows confirmed that both live views and the black divider were present in a single frame. The 2.4-page jump submitted the replacement preview within 0.51 ms. The test confirmed the pair after 147 ms, including a native restore, compositor synchronization and screen readback. Submitting a frame does not guarantee instant presentation. These checks do not establish uninterrupted rendering in every app.

### Visible edge comparison

Each build replayed three leftward and three rightward releases between two maximized, solid-color test windows after warming up in both directions. Both harnesses woke on incoming Windows messages. The baseline used the application sources at [0.8.1](https://github.com/YASH-ai-bit/glide-windows/commit/118ce61aec00b38709d3a893382f882ec7082fdf). The starting positions and velocities were the same as in the [model replay](RESEARCH.md#recording-and-method).

| Absolute edge error in recording pixels | Glide 0.8.1 | Glide 0.9.0 |
| --- | ---: | ---: |
| Leftward mean, 30 matched positions | 86.88 | 12.39 |
| Rightward mean, 57 matched positions | 60.74 | 7.42 |
| Overall mean, 87 matched positions | 69.75 | 9.13 |
| Largest individual error | 225.04 | 59.78 |

A separate test thread used a one-row GDI readback through the middle of the work area to find the incoming fixture color. It scanned from the left for a leftward switch and from the right for a rightward switch. The [338 raw readings](docs/windows-edges.csv) give time relative to the scripted release, including a few pre-release observations, and the remaining distance in Windows pixels. The release is aligned with the first tracked video frame. It is an assumed comparison point because the recording does not show finger lift.

To reproduce the scores, use the midpoint of each read interval and multiply the distance by `1154 / pitch_px`. For each trial and direction, interpolate linearly between adjacent readings at `1000 * i / 30` ms for zero-based trace indexes from 2 to the end. Compare with `observed_px` from `Glide.Tests.exe --motion-samples`. No additional timing offset was fitted.

The median read took about 13–14 ms. Display sampling is approximate and can itself affect frame scheduling. This comparison uses the same two recorded transitions used to tune the curve. It measures the response to scripted releases on one Windows computer. Physical touch latency, finger motion and other apps' drawing times remain unmeasured.

## Native 0.8 — committed release without prolonged easing

Checked on 2026-11-15 on the same single-display Windows 11 setup. The application and tests compiled without warnings.

```text
PASS: 5070 native assertions
Minimized restore release: 173.79 ms
Release-to-focused-app median=175.02 ms; worst=192.069 ms
Held halfway commit release=174.427 ms
Incoming layout ready after request=28.8786 ms; prepared before release=1; post-release resizes=0
PASS: four-app chaining, long drags, fixed geometry, reverse flicks, bounded surfaces and full-queue wrapping
Focus requests=27; denied=0; flash observer calibrated=1; fixture flashes=0
PASS: live rendering, early fitting, cancellation, minimized policies, edges, regrab, focus and latency
```

The new fixture holds at 40% travel for 90 ms, then releases with zero velocity. It confirms that the pending switch commits automatically and reaches the chosen foreground app. Deterministic checks verify prompt travel after a stationary committed release, steady speed in the middle of that slide, short completion when already near the edge, initial velocity preservation for fast near-end releases, and continuity into the exact endpoint. The existing peak-speed, reverse-momentum, chaining and state-restoration checks also pass.

The animation now integrates short acceleration and braking phases around steady travel. It preserves the rolling strip and endpoint presentation checks from 0.7. Recorded timings include display scheduling and focus confirmation; these fixtures do not establish subjective smoothness in other applications.

Tested application: 267,776 bytes, SHA-256 `31E5E15637AEEF0E30933DB7149F1D5F61FFEB3FB42157496159D7BF2685F721`.

## Native 0.7 — rolling window strip

Checked on 2026-11-15 on the same single-display Windows 11 setup. MSVC compiled the application and tests without warnings.

```text
PASS: 5042 native assertions
Minimized restore release: 207.005 ms
Release-to-focused-app median=191.428 ms; worst=191.593 ms
Incoming layout ready after request=27.4072 ms; prepared before release=1; post-release resizes=0
PASS: four-app chaining, long drags, fixed geometry, reverse flicks, bounded surfaces and full-queue wrapping
Focus requests=28; denied=0; flash observer calibrated=1; fixture flashes=0
PASS: live rendering, early fitting, cancellation, minimized policies, edges, regrab, focus and latency
```

The new integration fixtures perform three short flicks before previous releases finish and confirm that each selects the next app, ending at the fourth window. Each catch preserves the last submitted position. A 2.4-page drag checks the third and fourth applications' pixels on opposite sides of the strip and confirms that the rendered surface count stays at four or fewer. Another check withholds presentation after that input and confirms the old visible surface remains registered. Reverse flicks, wrapping through an entire four-window queue, multi-page cancellation and restoration of passed-over minimized windows also pass.

Early and later incoming preview rectangles match exactly after layout is ready: the former scale effect is gone. The cover now has its own DWM show/hide transitions disabled. No global animation preference or foreign window attribute is modified. One obsolete scale-function assertion was removed, accounting for the deterministic assertion count changing from 5,043 to 5,042; the new behavior is exercised by live integration checks.

The timing figures above cover adjacent-window releases, not the duration of a multi-window chain. A chain accepts input before its intermediate destinations settle; final travel time still depends on the remaining distance. Automated fixture results establish ordering, continuity and state handling, but do not measure subjective smoothness or physical touch-to-display latency in third-party apps.

Tested application: 268,800 bytes, SHA-256 `E364098D443363F9ED7D4814DF4390AA32EB4DD540DB36B6F858D33570889950`.

## Native 0.6 — outgoing transition

Checked on 2026-11-15 with the same Windows 11, single-display setup and MSVC configuration described below. The application and test executable compiled without warnings.

```text
PASS: 5043 native assertions
Minimized restore release: 222.672 ms
Release-to-focused-app median=191.362 ms; worst=206.75 ms
Incoming layout ready after request=28.1645 ms; prepared before release=1; post-release resizes=0
Focus requests=18; denied=0; flash observer calibrated=1; fixture flashes=0
PASS: live rendering, early fitting, cancellation, minimized policies, edges, regrab, focus and latency
```

New regression checks cover the release speed bound, clipping oversized previews to separate pages, unchanged outgoing bounds during both dragging and release, and starting release at the last submitted frame when newer input has not been rendered. The live fixture also verifies that the outgoing app retains focus early in the release, the endpoint remains active for another compositor-paced tick, and a temporarily restored neighbor stays live while sliding away on cancellation. Existing fitting, focus, minimized-state, interruption and taskbar-flash checks passed.

The longer release compared with 0.5 is intentional: the previous short curve could accelerate abruptly across the remaining screen. The new curve distributes that travel over more frames and waits one further presentation tick before uncovering the real app. Preparation still starts during the drag, with no new resize at release. Timings measure release until foreground confirmation and completion; they do not measure physical input latency or establish subjective smoothness.

Tested application: 264,192 bytes, SHA-256 `67326F88F2DB49EA8983AB91831DE1077B5B73D4F909D8CE593DF5B02689A58F`.

## Native 0.5 — historical reference

Reference build checked on 2026-11-13 on a Windows 11 laptop, build 26300, with a built-in Precision Touchpad and one display. Compiler configuration: MSVC x64, C++17, optimization `/O2`, static runtime `/MT`, warning level `/W4`.

## Results

`./build-native.ps1` compiled the application and tests without warnings. The resulting executable launched successfully with `--tray`. The following outputs record that test run; build artifacts and screenshots are not included in this repository. Run the commands after building to collect results on another machine.

`./artifacts/native/Glide.Tests.exe`:

```text
PASS: 3962 native assertions
```

`./artifacts/native/Glide.Tests.exe --integration`:

```text
Minimized restore release: 111.633 ms
Release-to-focused-app median=111.37 ms; worst=111.563 ms
Incoming layout ready after request=26.5502 ms; prepared before release=1; post-release resizes=0
Focus requests=20; denied=0; flash observer calibrated=1; fixture flashes=0
PASS: live rendering, early fitting, cancellation, minimized policies, edges, regrab, focus and latency
```

The median and worst values cover six repeated transitions between separate native test applications. The test measures elapsed time from release until the chosen application is confirmed as foreground and the transition is finished. It is a software measurement, not a physical finger-to-display latency measurement. These figures are observations, not guarantees for every application or system load.

The integration checks verified both minimized-window policies. With minimized windows excluded, swipes left them untouched. With inclusion enabled, the incoming neighbor was restored and its changed colors appeared live; the opposite minimized neighbor stayed minimized. Cancellation retained normal bounds and the maximize-on-restore flag and kept the original app focused. Committing restored and focused the chosen app.

Additional checks covered a one-window elastic boundary, no wrapping by default, optional wrapping into a minimized normal window, preserved taskbar work area, catching the last submitted frame, reverse cancellation, and cancellation when an unrelated fixture gained focus. The latter retained the external application's focus. Motion checks verified continuous recognition pickup, sub-threshold movement after catching a release, bounded elastic resistance, bounded reverse momentum and immediate release when animation is disabled.

Version 0.5 added a normal-window layout fixture. Touch-down priming remained hidden and did not resize it. After the first directional input, the test deliberately withheld all animation-message dispatch and confirmed the actual window was already maximizing. At 8% drag distance it was fitted while fingers were still logically down, before commit intent. At 31% travel the preview rectangle exactly matched the real window. Its last `WM_SIZE` timestamp was unchanged through release and after focus handoff. Canceling a prepared preview restored the original normal bounds; disabling fitting retained them throughout. A minimized normal window also retained its original maximize-on-restore preference after cancellation.

The shell observer was calibrated by deliberately flashing one fixture, stopping that flash, then clearing the collected events before measurements. During the measured integration transitions it observed zero fixture `HSHELL_FLASH` notifications, and the activation helper recorded zero rejected foreground requests. The observer is test-only. These checks establish the result for these fixtures; they do not suppress a real application's own new-message notifications or remove the normal active-taskbar indicator.

The native controls confirmed the Precision Touchpad was connected. Windows' built-in three-finger swipe action was set to Nothing before testing; Glide did not change that setting. Saved options survived restart. These automated results do not establish subjective smoothness or physical touch-to-display latency across different touchpads.

The running application's controls were visually inspected. Labels, the three options, status, buttons and shortcuts were legible and fit the window. The C++ capture helper briefly showed the controls without activation, then restored their hidden state. Captured images are local diagnostics and are not part of the published source.

## Tested executable

- Filename: `Glide.exe`.
- Size: 264,192 bytes.
- SHA-256: `C446BE948786AB11A83A4F1D34133E3C7DEFC68CFD89C43CDC17E4E5F0678893`.
- The launched copy matched the compiler output.
- Launched successfully; the process was responding with its controls hidden in the tray.

`dumpbin /dependents` listed only Windows system DLLs:

```text
USER32.dll
GDI32.dll
SHELL32.dll
dwmapi.dll
HID.DLL
ADVAPI32.dll
COMCTL32.dll
KERNEL32.dll
```

The native executable has no .NET or third-party animation/UI runtime dependency. The checksum identifies the reference artifact; it is not a guarantee of byte-for-byte reproducible builds. The repository contains the native source and build scripts, not the reference executable.

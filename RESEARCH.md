# Swipe implementation research

The first review took place on 2026-11-13. The frame study below was added on 2026-12-25. Glide uses an original C++ implementation and Windows system APIs.

## Measuring the Spaces slide

Apple's [Spaces guide](https://support.apple.com/guide/mac-help/work-in-multiple-spaces-mh14112/mac) describes horizontal movement between desktops with three or four fingers. This is the reference for Glide's app switcher. Two-finger scrolling inside a document has different behavior. Apple's [animation session](https://developer.apple.com/videos/play/wwdc2023/10158/) explains why release velocity and the distinction between perceptual completion and final settling matter. It does not publish the Spaces constants.

![Two recorded Spaces switches compared with the old and new Glide release models](docs/spaces-motion.png)

### Recording and method

The [Space Rabbit demo description](https://github.com/Tahul/space-rabbit/tree/854ccd22808d2a75ff16bc5fbcf90a2ed45bcc8f#demo-video) identifies the start of [this silent recording](https://github.com/user-attachments/assets/ba73cabe-2443-4cf2-87aa-f1f7841e6c21) as default macOS switching. Only those first two switches were measured. The video is 1,114 by 720 pixels at 30 frames per second. It shows the screen, with no synchronized finger positions or release timestamps. The input device and display refresh rate are unknown.

1. Decode the first 175 frames at full width. Crop to rows 80 through 655, average vertically into 24 grayscale rows, then find runs of at least three columns whose mean luma is below 6 on a 0–255 scale.
2. Track the moving black divider, excluding the fixed Dock. Its median unobstructed width is 40 pixels. One page plus the divider travels 1,154 pixels. Use the divider's right edge for leftward travel and the distance from its left edge to the right screen boundary for rightward travel.
3. Read zero-based frames 77–88 and 113–133. End each trace once the moving edge can no longer be reliably separated from the Dock or screen boundary. The first position and the finite difference to the second position initialize both models. Score only the remaining 10 and 19 positions at their original timestamps.
4. Normalize both curves to the same 1,154-pixel page spacing to compare timing independently of geometry. Compute the absolute difference between observed and predicted remaining travel. The baseline uses the [0.8.1 release code](https://github.com/YASH-ai-bit/glide-windows/blob/118ce61aec00b38709d3a893382f882ec7082fdf/native/motion.hpp). The test executable prints all samples with `--motion-samples`.

| Mean absolute error in recording pixels | Glide 0.8.1 | Glide 0.9.0 |
| --- | ---: | ---: |
| Leftward, 10 points | 108.29 | 11.25 |
| Rightward, 19 points | 74.63 | 7.34 |
| Both directions, 29 points | 86.23 | 8.69 |
| Largest single error | 240.00 | 57.91 |

The [Space Switch Speed analysis of macOS 26.6.2](https://github.com/bisak/SpaceSwitchSpeed/blob/24586c8f6df368a1d4f22e7508137f9ca36a0a16/docs/REVERSE-ENGINEERING.md#there-is-no-duration) reports velocity retention of 0.695 and a position gain of 2 per step. We evaluated that recurrence at 60, 90 and 120 steps per second. The 120-step response was closest to the two switches in this clip. Glide uses that virtual clock independently of the physical Windows display, with interpolation between steps. [MATH.md](MATH.md) describes the small-distance handling and final alignment.

These are calibration results from two transitions in one recording. They measure modeled trajectories. They cannot establish the exact gesture threshold, identify finger lift, measure input latency or guarantee a match on other Macs. Glide retains its own gesture thresholds, focus rules, short corrections and multi-window chaining.

### What appeared on Windows

We also [measured the visible edges](VERIFICATION.md#visible-edge-comparison) on a 60 Hz Windows display. For each build we replayed each of the two switches three times in real test windows, including compositor scheduling. The mean absolute difference at 87 matched timestamps per build was 69.75 recording pixels for 0.8.1 and 9.13 for 0.9.0. [The underlying readings](docs/windows-edges.csv) contain only elapsed times, directions, page spacing and edge distances.

## Apple

[Apple's open-source index](https://opensource.apple.com/) and [release index](https://opensource.apple.com/releases/) were reviewed. No public Mission Control or macOS compositor source implementing the swipe transition was located in that review. This project does not contain Apple's implementation.

Apple's [Multi-Touch gesture guide](https://support.apple.com/en-gb/102482), [open windows guide](https://support.apple.com/en-hk/guide/mac-help/mchlb7beb9af/mac) and [Desktop & Dock settings](https://support.apple.com/en-gb/guide/mac-help/mchlp1119/mac) document horizontal swipes between desktops/full-screen apps, minimized windows in the Dock, and reopening them through the Dock. Glide leaves minimized windows alone by default and offers an option to include them in horizontal swipes.

Glide switches individual Windows application windows. Its design draws on the Spaces gesture. It does not implement Spaces, Mission Control, App Exposé or the Dock.

## GNOME Shell

Source: [swipeTracker.js](https://github.com/GNOME/gnome-shell/blob/main/js/ui/swipeTracker.js).

The tracker separates continuous gesture progress from release handling, uses recent motion history to estimate velocity, projects a destination and bounds its release duration. It also carries progress into an interrupted gesture. These principles informed Glide's direct finger tracking, velocity-based destination selection and regrab behavior. Glide uses its own 60 ms weighted regression history and a finite release curve with an exact endpoint.

## KDE KWin

Source: [slide.cpp](https://github.com/KDE/kwin/blob/master/src/plugins/slide/slide.cpp).

KWin distinguishes active gestures from subsequent animation, updates gesture position directly and advances animation with the render clock. Its slide effect transforms and clips window views. Glide similarly separates input sampling from display-paced presentation, using Windows DWM live surfaces and a native frame worker. The Linux effect operates on virtual desktops; Glide applies the transition to individual existing application windows.

## Smooth Swipe modification for KWin

Sources: [project](https://github.com/cesp99/smooth-swipe), [smoothswipe.cpp](https://github.com/cesp99/smooth-swipe/blob/main/src/smoothswipe.cpp), [springmotion.cpp](https://github.com/cesp99/smooth-swipe/blob/main/src/springmotion.cpp).

The modification filters finger tracking with a stiff spring, preserves velocity into release and keeps the rendered position when a transition is interrupted. Its spring implementation stops according to position and velocity tolerances. Glide carries over the interruption and momentum concepts while using direct finger position and a finite release profile. Glide catches the last submitted position and permits a small bounded continuation when momentum opposes the destination. No KWin or Smooth Swipe source is bundled with Glide.

## Windows integration

- [DWM thumbnail overview](https://learn.microsoft.com/en-us/windows/win32/dwm/thumbnail-ovw): live window representations supplied by Windows.
- [DwmFlush](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmflush): pacing updates against compositor presentation.
- [DWMWA_TRANSITIONS_FORCEDISABLED](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwmwindowattribute): reviewed on 2026-11-15 for disabling show/hide transitions on Glide's own overlay, avoiding a second animation on top of the strip. Other applications' DWM attributes are left untouched.
- [ShowWindowAsync](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-showwindowasync) queues the incoming window's restore or maximize request after the preview is submitted.
- [SetWindowPlacement](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowplacement) and [WINDOWPLACEMENT](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-windowplacement): preserving normal bounds and minimized/maximized state.
- [SetForegroundWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setforegroundwindow) and [AttachThreadInput](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-attachthreadinput): constrained focus handoff between processes.
- [Precision Touchpad collection](https://learn.microsoft.com/en-us/windows-hardware/design/component-guidelines/touchpad-windows-precision-touchpad-collection): parsing touch contacts, hybrid reports and the scan clock.
- [DwmQueryThumbnailSourceSize](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmquerythumbnailsourcesize): refreshing the live source dimensions as an application lays out.
- [FLASHWINFO](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-flashwinfo): stopping attention flashing on the selected foreground window.
- [RegisterShellHookWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registershellhookwindow): observing `HSHELL_FLASH` in the test harness. This observer is calibrated before assertions and is not used by the production app.

See [MATH.md](MATH.md) for the implemented formulas and [VERIFICATION.md](VERIFICATION.md) for the measured fixture results and their limitations.

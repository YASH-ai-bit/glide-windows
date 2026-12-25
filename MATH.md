# Swipe and commit math for Glide 0.9

## Direct tracking

One page is the distance between the same edge of two neighboring windows, including the divider. Negative displacement reveals the next window. Positive displacement reveals the previous one. Glide averages the three contacts' horizontal coordinates, subtracts the 1% touchpad recognition zone and multiplies by the saved sensitivity. The first submitted frame includes the motion beyond that zone.

Position follows input directly. For velocity, the last 60 ms of positions are fitted to a line with weights `exp((sampleTime - now) / 0.025)`. Recent motion therefore matters more during a reversal. The input clock uses 100-microsecond [touchpad scan intervals](https://learn.microsoft.com/en-us/windows-hardware/design/component-guidelines/touchpad-windows-precision-touchpad-collection), counting each complete contact frame once and accounting for 16-bit wrap. Missing, repeated or implausible counters fall back to host time. The host clock also handles inactivity and animation. A group of reports delivered together can still preserve the physical timing between samples.

At an unavailable edge, outward displacement `d` becomes `0.12*d/(0.12+d)`. Resistance starts continuously and remains below 12% of a page. Catching a release uses the last submitted position and the inverse resistance mapping, so the next input starts at the same place.

## Prepare before deciding

Three-finger touch-down registers neighboring DWM views while the transition stays hidden. If an incoming window needs a layout change, Glide submits the preview before requesting the asynchronous restore or maximize. This lets Windows start drawing at the requested position before a native restore can block another compositor call. Merely touching down leaves all window placements unchanged.

With fitting enabled, the preview uses the work area immediately. The application lays out behind the cover. Glide refreshes visible source geometry every frame and adopts the actual maximized bounds when available.

## Rolling strip

For viewport width `W`, displacement `p` in pages and integer page number `k`, the horizontal offset in pixels is

```text
stride = W + round(W * 40 / 1114)
x(k) = round(p * stride) + k * stride
```

The [reference recording](RESEARCH.md) shows a 40-pixel black gap across a 1,114-pixel viewport. This gives a 69-pixel gap on a 1,920-pixel display. Rounding the shared shift before adding whole strides keeps the gap constant even on half-pixel boundaries. Each preview translates at a fixed size, clipped to its own page.

The strip retains the session's window order and registers the visible pages plus one neighbor on either side. At most four surfaces remain after a rendered frame. Old visible views stay registered until Glide submits their replacements. Wrapping maps page numbers modulo the number of windows.

Glide disables DWM show and hide transitions on its own overlay. This leaves system preferences and other applications' DWM attributes untouched.

## Commit intent

The projected displacement `q` uses the current finger displacement `p` and velocity `v` in pages per second. The projection looks 85 ms ahead with a limit of 35% of a page.

```text
q = p + clamp(0.085*v, -0.35, 0.35)
```

A next-window commit becomes eligible at `q < -0.30` with `p < -0.025`. Previous-window selection is symmetric. A short fast flick can therefore commit without a long drag. Once selected, the next-window intent persists until `p > -0.14` or `q > -0.10`. These separate return thresholds prevent small velocity fluctuations from toggling the decision. A deliberate reversal cancels it. Release reevaluates the same state.

For multi-page gestures, the intent rule operates on fractional travel. Let `d` be this gesture's displacement, `j = trunc(-d)` the whole pages traversed, and `a` its logical starting page. Apply the rule to `d+j`, then choose `a+j+intent`, bounded by the queue ends when wrapping is off. Crossing a whole-page boundary resets the fractional intent.

When another gesture catches an unfinished release, its visual base is the last submitted position while its logical starting page becomes the pending destination. A further same-direction flick advances one more app immediately. A reverse flick returns toward the previous destination. No intermediate focus handoff or endpoint is required. A short caught gesture can still complete the already pending switch. Explicit cancellation returns to the session's original app.

## Release and alignment

The [frame comparison](RESEARCH.md) explains the reference points and the choice of 120 simulation steps per second. The display clock samples this trajectory by elapsed time. A missed display callback skips ahead to the current position without stretching the animation.

Start at the last submitted position `x`, with destination `b` and input velocity `v0`. Let `D = abs(b - x)`. Skip the curve for disabled animations or a distance below 0.00025 pages. Limit initial opposing velocity to 0.65 pages per second. For each step use

```text
rate = max(1, 0.24 / D)
dt = 1 / (120 * rate)
limit = max(6.5, abs(v0))
vNext = clamp(0.695 * v + 2 * rate * (b - x), -limit, limit)
xNext = x + dt * vNext
```

The 0.695 retention and 2 gain follow the [published independent analysis](https://github.com/bisak/SpaceSwitchSpeed/blob/24586c8f6df368a1d4f22e7508137f9ca36a0a16/docs/REVERSE-ENGINEERING.md#there-is-no-duration). The rate adjustment for short corrections and the speed bounds are Glide choices. Starting with zero finger velocity still produces movement on the very first step after a held commit.

The frame clock wakes after composition. For an ordinary release, Glide looks ahead by up to one refresh interval using [compositor timing](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmgetcompositiontiminginfo). The lead `L` is bounded by 1/60 second and 1/12 of the release duration. With elapsed time `t`, `u = min(1, t / (4 * L))`, the sample time is `t + L * u² * (3 - 2u)`. The correction starts with zero slope so position and release velocity stay continuous. Travel over one page, unavailable timing and direct finger tracking use zero lead and skip this calculation.

A cubic interpolates at fraction `u` of each step. Its derivatives at the two ends equal the two sample velocities.

```text
position(u) = x + u * dt * (vNext + (v - vNext) * (1 - u)^2)
```

At 1/64 of a page remaining, or before a step would overshoot, Glide switches to a finite cubic ending at zero velocity. With remaining distance `r = b - x` and duration `T`, the final segment is

```text
T = 0.16 / rate
if v * r > 0, T = min(T, 2 * r / v)
position(u) = x + r * u^2 * (3 - 2*u) + T * v * u * (1 - u)^2
```

## Focus and interruption

When the destination is within 0.24 pages, Glide requests keyboard focus. If Windows momentarily reports no foreground window, Glide can wait up to 75 ms. A different, unrelated foreground window still cancels the switch immediately.

After focus transfer, skipped windows return to their saved placements as soon as all their previews are fully offscreen. The cover stays up until the exact endpoint has had a compositor tick and the destination is ready. A new swipe can catch the strip throughout.

If the pointer moves at least three pixels on either axis after lift and the destination has focus and layout, Glide can shorten the remaining slide. It starts the same final cubic from the current position and velocity with `T = clamp(0.4 * abs(r), 0.034, 0.096)` seconds, subject to the same overshoot bound. This never extends an existing release. The moving cover absorbs clicks to avoid selecting a control at a different location underneath.

## Taskbar attention

The old handoff tried `SetForegroundWindow` before establishing the input-thread relationship. That rejected attempt could request taskbar attention. The new path checks responsiveness, attaches input queues, requests activation, then detaches. It clears flashing only on the selected window after that window is foreground. No global flashing or notification setting is changed.

The integration test calibrates a shell flash observer, then checks fixture events during actual cross-process switches. It also verifies layout starts with animation callbacks withheld, is ready before release, and does not resize again at handoff. See [the recorded results](VERIFICATION.md).

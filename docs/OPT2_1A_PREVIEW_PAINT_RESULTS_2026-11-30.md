# OPT-2.1a - Preview paint optimization Windows results (2026-11-30)

Runtime tested: 2584cc13a3f755a89718da323a982545233d61d5
Previous working Loading-fix runtime: b9c75a14595197f7838e37a3520f05f6dde4edbb
Status: measured improvement and route checks pass for the reported Bars runs.
Full OPT-2.1a closure still depends on the user's remaining visual/smoothness
feedback. No new runtime changes in this review.

## User diagnostics

| Metric | Previous Hybrid GPU | New Hybrid GPU | New CPU fallback |
|---|---:|---:|---:|
| Rolling paint FPS | 18.9 | 23.5 | 30.2 |
| Paint mean (ms) | 12.262 | 9.537 | 6.706 |
| Paint max (ms) | 16.925 | 14.781 | 9.572 |
| GPU scene prep mean (ms) | 7.101 | 7.076 | 0 (0 samples) |
| GPU background build mean (ms) | 7.044 | 7.094 | 0 (0 builds) |
| QVideoFrame::toImage mean (ms) | 16.202 | 16.712 | 16.309 |
| Callback processing mean (ms) | 17.954 | 18.448 | 18.067 |
| Scale mean (ms) | 1.478 | 1.463 | 1.475 |
| Received / accepted / throttled | 823/823/0 | 392/392/0 | 1112/1112/0 |
| Coalesced video updates | 262 | 92 | 203 |
| Direct Qt background paints (new counter) | n/a | 0 | 591 |
| Native backing blits (new counter) | n/a | 304 | 0 |
| GPU scene samples / builds (new run) | 565/562 | 305/300 | 0/0 |

Reported Hybrid GPU rolling paint rate increased 24.3% and mean paint time
decreased 22.2%. Coalesced update fraction decreased from 262/823 (31.8%)
to 92/392 (23.5%). These are separate snapshots, not controlled repeated
benchmarks; do not claim exact sustained/displayed frame throughput.
CPU fallback has no numerical prior baseline because its HUD was obscured.
The new CPU snapshot includes earlier Hybrid GPU cumulative counters.
Renderer-specific paint/scene/background counters reset on selection change,
but decoder, GPU renderer, update/paint gap and other profiling counters
may accumulate across modes. Do not ascribe earlier GPU calls (441 total)
or cumulative callback timings exclusively to the selected CPU mode.
Elapsed windows 57.7s before, 17.7s Hybrid, and 66.8s CPU contain idle/pause
gaps. Do not compare cumulative FPS as steady-state. Source PTS interval
33.333ms indicates ~30fps; no throttle drops, PTS gaps >50ms, duplicate PTS,
non-monotonic PTS or conversion failures in the new reports.

## Native presentation evidence

Hybrid GPU report: Intel UHD Graphics 730, hardware device READY, feature
level 11.1, Spectrum renderer READY, native ACTIVE, 304 native presents of
305 GPU frames, fallback/errors 0. One Qt GPU composite blit. Async Spectrum
ring queued/completed/pending all zero; last readback and copy/map wait zero.
D3D11 render call CPU wall mean 0.680ms. DXGI Present avg/P95/P99
0.3036/0.6530/0.9159ms, 304 samples. Native combined CPU path avg 0.335ms.
This confirms native playback is active in the measured scenario, not
continuous blocking readback or CPU Spectrum fallback. It does not measure
total GPU execution or hardware display refresh. CPU report shows native
fallback/off, zero GPU scene prep/builds and 591 direct Qt paints/Qt Spectrum
samples, confirming the bypass. D3D11 diagnostics section is now visible.

## User constraint: do not repeat NV12 conversion experiments

The user explicitly said "còn chuyển đổi NV12 tôi nghĩ là không, vì trước
đã thử rồi, tệ hơn rất nhiều" (do not change NV12 conversion, previous
attempt was much worse). Preserve QVideoFrame::toImage, existing 960x540
downscale, conversion/pacing and frame ownership/lifetime. Do not retry
NV12 fast paths, custom conversion or conversion pipeline/worker-thread
rework without new evidence and explicit user approval. This constraint
supersedes older suggested conversion optimization in the cadence review.

## Optional narrow follow-up: lightweight live HUD summary

Source review at 2584cc1 shows SpectrumDisplay::paintEvent uses
GpuRenderer::instance().runtimeStats().section('\n', 0, 0) for Hybrid GPU
HUD (both idle and normal paths). runtimeStats constructs the entire
multi-line report, includes 14 gpuTimingPercentile calls across profiling
windows (up to 4096 samples each), and computes averages. Each nonempty
percentile call copies/sorts a window. Only the first line is retained for
HUD; this is unnecessary work in a hot paint path and grows as profiling
samples accumulate. Exact cost is not yet measured. The CPU HUD already
uses a short static label. The remaining GPU background build average is
~7.1ms; do not count it twice with scene prep or total paint.

Propose a small follow-up, pending user agreement: introduce a lightweight
GpuRenderer summary that uses the same first-line counters without
constructing full diagnostics or sorting percentiles. Use it in both HUD
call sites; retain full runtimeStats/diagnostics for explicit report
requests, existing counters and presentation/seek behavior. If useful,
instrument HUD cost without logging every frame. Do not promise FPS gain.
Do not alter shaders, rendering quality, NV12, source/Timeline transport,
FFT, native HWND policy, current-frame paused readback or export. If
further optimization is unnecessary, close OPT-2.1a once user confirms
visual behavior and acceptable smoothness, then proceed to OPT-2.1b
Spectrum Preview/Export consistency. No additional benchmark or user test
requested solely for this review; no runtime source modified.

## Implementation follow-up

User approved the lightweight HUD follow-up. See OPT2_1A_HUD_SUMMARY.md
for the scoped implementation and test instructions. The 2584cc1 results
above remain the before-HUD baseline; no new Windows performance result yet.

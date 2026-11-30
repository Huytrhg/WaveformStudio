# OPT-2 - Shared Overlay Timing & Response acceptance

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Development branch: feature/b4.3.3-gaussian-glow-filled
Accepted runtime: 6b067bfaa75b0dc977781bfbc95cfaf63c485e5b
Earlier accepted Spectrum runtime: 2854e7753bf4aeac17a8f9c96f52b40b90d5bc4e
Earlier accepted Preview runtime: dc0d8b00ca25cd06aaa8a6a5e5ddeed74faab35d
Status: ACCEPTED by user for the six reported checklist items.

## Explicit user confirmation

"Tôi đã kiểm tra thành công tất cả các mục Shared Overlay Timing & Response. Hãy ghi nhận kết quả và cập nhật tài liệu bàn giao trên GitHub."

The user reports successful completion of the six-item checklist supplied
with runtime 6b067bf:

| Checklist item | Result (user report) |
|---|---|
| Audio Zoom, Audio Shake, Exposure Pulse and Glow respond to audio | Pass |
| Bokeh, Rain Glass and Particles move correctly; Audio Reactive on/off | Pass |
| Pause for seconds freezes effects; seek and Resume behave normally | Pass |
| Multiple effect clips, clip boundaries and some Animation Keyframes | Pass |
| Fresh QSV 1080p30 export compared with Preview response and motion | Pass |
| Spectrum Sensitivity, smooth Preview and no Loading regression | Pass |

This is an aggregate qualitative user confirmation on Windows. No separate
numeric FPS, export duration, A/V offset, seek latency, pixel-difference
measurements or per-renderer diagnostics were supplied. Do not infer
exhaustive test coverage of all media, settings, effects, GPUs or codecs.

## Accepted implementation and preserved constraints

- Common 30Hz Timeline sample grid and existing shared raw FFT cache;
  scalar energy state per selected reactive overlay clip. All seven types
  use shared response logic; no independent Timeline wall-clock ambient
  timer or repeated-position smoothing.
- AudioZoom/AudioShake retain adaptive onset/baseline coefficients at
  nominal 20Hz, scaled by elapsed time; Pulse and Glow own smoothing.
  Bokeh, Rain Glass and Particles have independent broad-energy inputs,
  not dependent on Exposure Pulse smoothing. Movement uses clip-local
  seconds. Source Preview and legacy source export retain their legacy
  response and clock behavior.
- Existing effect precedence, property schema, FFT/audio mixing,
  Spectrum Sensitivity, Peak Hold and accepted Spectrum state unchanged.
  Preserve frame gate, native D3D11 presentation, NV12 conversion/downscale,
  Paint/HUD optimization and OPT-1 bounded TCP export transport.
- Bounded cold-seek warm-up remains approximate (151 grid samples,
  about 5 seconds, especially the slow adaptive motion baseline).
  Paused Timeline circular Bokeh uses current Qt sprite to avoid stale
  async GPU overlay; GPU playback still uses existing async readback,
  and its raster appearance and timing can differ. Acceptance covers
  tested behavior, not a guarantee of exact CPU/GPU pixel parity.
- See OPT2_SHARED_OVERLAY_TIMING.md for the source audit, algorithm,
  explicit design decisions and exact runtime/test identities.

## Verification history

Previously executed pure C++ test_overlay_state.cpp, exact Git blob
f5b25caed141f812237067ac01ba1949874e8536, with overlay core blob
e7261c0c3722e5ffec3573d56fb02befa90f99c5 and accepted Spectrum core blob
1823cce0e438555b73addafadfcf3447eab66337:
26,812 checks passed in optimized C++17 with warnings-as-errors and
ASan/UBSan. These are pure-state checks, not independent Windows
integration or visual cases. Qt FrameComposer parity tests for all
seven types were added, not run by assistant because Qt/Windows SDK
is unavailable. No fresh assistant-run tests, Windows build, QSV
benchmark or measured visual result in this acceptance-only update.
The Windows checklist is confirmed by the user.

## Continuation

Freeze 6b067bf as the latest accepted runtime rollback boundary.
Earlier OPT-1, OPT-2.1a and OPT-2.1b acceptance remain valid. This commit
changes documentation only; no new ZIP, rebuild or repeated tests
needed to close this checkpoint.

Full OPT-2 remains in progress. The next scoped source audit should
address geometry/placement, opacity, gradient/glow/color, remaining
keyframe/animation behavior and A/V consistency, following the existing
exit criteria in OPT2_PREVIEW_EXPORT_CONSISTENCY.md. Reopen exact HEAD
when the user authorizes further implementation. Distinguish visual
raster differences from accepted timing/response, measure/document
remaining deviations when needed, and preserve accepted paths.
Do not advance to OPT-3 until full OPT-2 is accepted. Follow the
user's runtime-only overlay and no-recording workflow.

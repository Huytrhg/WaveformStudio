# OPT-2.1a - accepted Preview seek and presentation baseline

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Development branch: feature/b4.3.3-gaussian-glow-filled
Accepted runtime: dc0d8b00ca25cd06aaa8a6a5e5ddeed74faab35d
Documentation base: e2257b6a64569132368ed4ccda0efa8c4532b039
Status: ACCEPTED by user for the tested OPT-2.1a scenario.

## Explicit acceptance

User: "Mình đã thấy mượt mà hơn rồi, lỗi Loading không còn. Chúng ta có thể nghiệm thu OPT-2.1a"

The user confirms smoother Preview playback, no remaining Loading symptom,
and agrees to close OPT-2.1a. Earlier Windows feedback on b9c75a1 also
reported the four functional checklist items largely OK (correct paused
seek, Play/Pause/Resume and Playhead, renderer/Source Preview switching,
and Intel QSV H.264 export), with mild stutter as the remaining concern.
The latest acceptance resolves that concern for the user's tested scenario.

## Runtime milestones

| Milestone | Commit | Observed result |
|---|---|---|
| Actual committed-image seek readiness | 716c46e | Correct image commits; CPU fallback succeeds, Hybrid presentation still faulty |
| GPU still-frame presentation | b9c75a1 | Persistent Loading fixed per user; Hybrid rolling paint 18.9 FPS |
| Preview paint optimization | 2584cc1 | Hybrid rolling paint 23.5 FPS; CPU fallback 30.2 FPS; GPU prep bypass verified |
| Lightweight HUD summary | dc0d8b0 | Hybrid rolling paint 27.8 FPS; user accepts smoothness and Loading fix |

See OPT2_1A_HUD_RESULTS_2026-11-30.md for the latest detailed measurements
and OPT2_1A_PREVIEW_PAINT_RESULTS_2026-11-30.md for the CPU/GPU comparison.
Hybrid mean paint time was 12.262, 9.537 and 8.376ms across the three
snapshots. The observed rolling paint-rate improvement is 47.1% and mean
paint-time reduction 31.7% from the Loading-fix baseline. Final report:
2359 native presents / 2391 GPU frames, zero GPU errors; 3477/3477 accepted
video callbacks, zero conversion failures. CPU fallback 30.2 FPS is from
2584cc1, not a separate post-HUD measurement.

These measurements are user-supplied Windows snapshots, not controlled
repeat benchmarks, isolated causal measurements or sustained displayed
video FPS. Long idle/pause gaps and different counter reset scopes mean
cumulative FPS is not a reliable continuous playback measure. The assistant
did not build/run the Qt application on Windows or run a new QSV test.
The earlier OPT-1 and functional-checklist export evidence remains historical.
This acceptance is not exhaustive release qualification or acceptance of
all OPT-2 Preview/Export consistency work.

## Frozen working baseline and scope constraints

- Preserve the actual image-commit seek gate, paused current-frame GPU
  readback, native presentation during playback, visibility/occlusion
  handling and repaint recovery.
- Preserve the Preview Paint optimization and lightweight live HUD.
  Full Diagnostics remain available on request.
- User explicitly rejected further NV12 conversion experiments because
  previous attempts performed much worse. Keep QVideoFrame::toImage,
  current 960x540 downscale, frame ownership and pacing unchanged unless
  new evidence and explicit approval warrant a change.
- Preserve OPT-1 bounded TCP export transport and accepted CPU/QSV export
  behavior. Do not repeat export benchmarks solely to close this phase.
- Do not chase 30 paint FPS by further unrelated modifications.
- This acceptance commit changes documentation only. No overlay, new
  build, additional recording or validation request is required.

## Next authorized roadmap stage

OPT-2.1b - Spectrum Preview/Export Consistency is next, not yet implemented.
Start with a read-only audit on current HEAD; use dc0d8b0 as the accepted
runtime rollback boundary. Review exact Preview and Export FFT/sample
timing, smoothing, per-clip state, seek/reset behavior and Peak Hold.
Known source-level discrepancy to investigate: Timeline preview samples
Spectrum at a minimum 50ms interval with a separate 16ms motion timer;
export applies smoothing per rendered frame. Confirm actual implementations
before designing a shared temporal model. Use the earlier OPT-2 baseline
review (Bars with 64 columns/gradient; Peak Hold, Glow and gradient speed
off) as a starting test case. Compare identical timeline times/settings
and separate numeric band response from rendering/color differences.
Do not incidentally change the accepted decoder, D3D11 presentation or
export transport. Keep subsequent changes narrow and deliver only changed
runtime files; update GitHub handoff, test evidence and roadmap as usual.

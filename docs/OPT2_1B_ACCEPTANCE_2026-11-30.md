# OPT-2.1b - acceptance of shared Spectrum timing/state and Sensitivity

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Development branch: feature/b4.3.3-gaussian-glow-filled
Accepted runtime: 2854e7753bf4aeac17a8f9c96f52b40b90d5bc4e
Earlier basic Bars checkpoint: a506d35e565ca23e78e78924b2b5fc63abe69eb7
Earlier OPT-2.1a accepted runtime: dc0d8b00ca25cd06aaa8a6a5e5ddeed74faab35d
Status: ACCEPTED by user for the tested OPT-2.1b scenarios.

## User confirmation

Earlier the user reported Preview and Export appeared consistent after the
shared-state patch a506d35. After testing the Sensitivity follow-up 2854e77:

"Tôi đã kiểm tra thành công tất cả các mục Spectrum Sensitivity. Hãy nghiệm thu OPT-2.1b và cập nhật tài liệu bàn giao trên GitHub."

This confirms the six-item checklist supplied with that runtime:

| Checklist item | Result (user report) |
|---|---|
| Open old OPT-2 project, default Sensitivity 50% | Pass |
| Try 0%, 50%, 100%, observe response speed | Pass |
| Save As test project, reopen and verify value | Pass |
| QSV export with Sensitivity about 80%, compare Preview | Pass |
| Peak Hold, Lines, Dancing Particles, two Spectrum clips with different sensitivity | Pass |
| Smooth Preview and no recurring Loading | Pass |

The report is an aggregate qualitative confirmation, not independently
measured item-by-item data. No new FPS, export duration, A/V offset or
pixel-difference measurements were supplied. Do not infer every media type,
mode or combination has passed exhaustive release qualification.

## Accepted implementation

- Shared 30Hz project-time FFT sample grid and per-clip attack/release
  state for Timeline Preview and Export, independent of output FPS.
- Peak Hold deadline 264ms, decay 0.24 normalized units/s (smoothed floor).
- Repeated paused time does not advance state. Cold seek reconstruction
  remains bounded to 151 samples (about five seconds) per clip, approximate
  for long histories and particularly slow Lines response. Raw cache 256.
- Per-clip SpectrumSensitivity 0..100, default 50. Speed multiplier
  0.5..2.0 changes elapsed response time, not FFT target, render height
  or volume. At 50 the tested state is exactly equivalent to a506d35.
  Transient heights may differ with response speed.
- Old snapshots missing this key load as 50; neutral omitted on save.
  Non-neutral settings or new sensitivity animation require updated
  software. No project schema version bump; all other validation remains
  strict. Source Preview and legacy source export unchanged.
- Preserve native GPU presentation, seek Loading fix, Paint/HUD
  optimizations, existing NV12 conversion/downscale, audio mix/FFT and
  OPT-1 bounded TCP export transport.

## Verification history

The exact standalone C++ state and sensitivity tests previously passed
25,441 and 47,855 checks respectively in Release and ASan/UBSan
(73,296 checks per configuration). These are assertion checks, not
73,296 independent integration tests. Tests of neutral equivalence,
response direction/convergence, sampling count, repeated time, per-clip
state, multiple output schedules and bounded seek are recorded in
OPT2_1B_SPECTRUM_SENSITIVITY.md. Qt persistence and FrameComposer tests
were added/extended but not run by assistant (no Qt/Windows SDK).
User performed the Windows checklist and reports success. No new
assistant-run Windows build, QSV benchmark or integration test in this
acceptance update.

## Continuation

Freeze 2854e77 as the accepted runtime rollback boundary. This commit
updates documentation only; no new ZIP, rebuild or repeated tests
needed for acceptance. Earlier OPT-1 and OPT-2.1a acceptance unchanged.

Remaining OPT-2 work: audit the non-Spectrum audio-reactive overlay
envelopes and clocks, geometry/placement, opacity, gradients, glow/color,
keyframe/animation and A/V consistency. Reopen exact source before
selecting the next scoped implementation, with user authorization.
Do not change accepted decoder/presentation, FFT/state/Sensitivity
or export transport incidentally. Keep the user's explicit NV12
constraint and no-recording workflow. OPT-2 overall is still in
progress; OPT-3 GPU Export Acceleration is a later phase.

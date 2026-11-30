# OPT-2.1b - Spectrum Sensitivity (response speed, not amplitude)

Date: 2026-11-30
Branch: feature/b4.3.3-gaussian-glow-filled
Base runtime: a506d35e565ca23e78e78924b2b5fc63abe69eb7
Accepted OPT-2.1a rollback: dc0d8b00ca25cd06aaa8a6a5e5ddeed74faab35d
Accepted runtime: 2854e7753bf4aeac17a8f9c96f52b40b90d5bc4e
Status: OPT-2.1b ACCEPTED by user on 2026-11-30 after all six checklist
items passed. See OPT2_1B_ACCEPTANCE_2026-11-30.md.

## User evidence and scope

User says Preview and Export now appear consistent, following the simple
Bars test instructions for a506d35. This is a qualitative observation
and supports passing the initial Bars comparison. Do not infer tests of
every mode, Peak Hold, overlapping layers, numerical parity or measured
export speed. User asks for an additional adjustable sensitivity property:
change reaction speed, not height. Preserve the already accepted OPT-2.1a
and earlier OPT-1 transport. No new NV12 experiment.

## Implementation decisions

- Add SpectrumSensitivity, integer 0..100 default 50, in the Spectrum
  Properties panel immediately after Bar Height. Tooltip explains speed
  and unchanged amplitude. Uses existing bindSlider with tracking disabled
  (commits after drag), historyChanged, undo/redo and per-clip property
  system. The generic effect dialog exposes the same property, and
  existing animation framework permits the numeric key. This first
  implementation applies to scheduled Timeline Spectrum clips only;
  Source Preview and legacy source export retain their old behavior.
- Shared Response adds sensitivity=50. responseSpeed clamps 0..100,
  maps 0=>0.5, 50=>1, 100=>2, piecewise linear. Scale elapsed response
  steps by that factor before the existing attack/release exponential.
  50 multiplies by exactly 1. No extra pow calls per band, no FFT gain,
  volume, height, number of samples, time grid, cache capacity or
  renderer change. Both Timeline consumers use the same layerAt
  adapter and sampled animated properties (toInt(50) if missing).
  Faster attack/release follows transients more closely, slower
  smooths. Same steady target; instantaneous transient heights may
  differ. Lines release=100 remains instantaneous. Peak Hold deadline
  and decay rule stay 264ms / 0.24 units/s (floor still follows smoothed
  bands). The existing 5s bounded cold-seek approximation may be
  less exact with very slow Lines release; not a full history replay.
- Backwards loading: WfsEffects validates the full original schema or
  the full schema with the new field. Only absent SpectrumSensitivity
  gets default 50. Explicit invalid values and other missing/unknown
  fields still fail. Normalize both global and clip snapshots when
  decoding, direct Timeline restoration, bindings and effect dialog.
  Default 50 is omitted on encode so old strict readers can still
  open otherwise unchanged neutral files, and content fingerprint is
  unchanged for neutral settings. Non-neutral values or Sensitivity
  animation need the new build. No project version bump; advise
  Save As a separate test project so rollback does not lose settings.
  Source global configuration merely stores the optional field; no
  Source Preview reaction change is introduced.

## Changed runtime files only

effectprojectstate.h, timelinespectrumstate.h, timelinespectrumframes.h,
mainwindow.cpp, projectdocument.cpp, timelineproject.cpp, effectclipeditor.h.
No changes to CMake runtime, timelineexport.cpp, timelineexportframes.h,
timelineplayback.cpp, FFT/audio mixer, gpurenderer, native presentation,
QVideoFrame/NV12, seek Gate, HUD, render geometry, or export transport.
The mainwindow.cpp changes are only the slider/tooltip and config default
normalization. Bank cache and evaluation loop unchanged. The new
coefficient multiplier does not increase FFT scheduling or history limit.
Actual Windows timing and integration are not measured.

## Verification

Pure C++ source verified by exact Git blob:
timelinespectrumstate.h 1823cce0e438555b73addafadfcf3447eab66337.
Existing test_spectrum_state.cpp 1a8516734f05bb838cdd8d02da0e1962b5d0e058:
25,441 checks PASS. New test_spectrum_sensitivity.cpp
1aa68b6dba0bcde007158eceacbe858055f0945c: 47,855 checks PASS.
Both compiled with g++ C++17 -O2 -Wall -Wextra -Werror -pedantic and
also ASan/UBSan (-O1 -g -fsanitize=address,undefined).
Total 73,296 checks per configuration, not separate integration tests.
New tests compare neutral bands, peaks, deadlines and time exactly
against prior algorithm for five modes and three release values; slow/
fast rise/fall, steady-state convergence, fixed hold deadline, pause,
24/25/30/50/60fps and irregular preview schedules, shared raw sample
counts including time-varying sensitivity, independent layers,
bounded cold seek. The instant Lines release test uses float tolerance
because identical intended target may differ by roundoff.
Added test target to tests/project/CMakeLists.txt. Added Qt persistence
test for legacy default, invalid values, distinct per-clip values,
undo/redo and round trip; extended Qt export parity test for 0/50/100.
Qt tests NOT run (Qt SDK unavailable); no Windows build or performance
test. Static scope checks compare unchanged mainwindow source except
new UI/default, unchanged Bank, existing FFT sampling and neutral behavior.

## Windows validation and acceptance

Use prior OPT-2 project; overlay seven files, rebuild Release. First open
old file, select Spectrum clip, confirm 50 and normal playback. Try
0, 50 and 100 without changing Height; compare perceived speed. Save As
copy with e.g. 80; reopen and confirm persisted setting. Export one
1080p30 QSV at that setting and compare matching Timeline moments.
Check paused seek and no persistent Loading, Peak Hold and brief
Lines/Particles, two overlapping layers at different sensitivity
settings. No screen recording or repeated encoder benchmark.
If these are satisfactory, record OPT-2.1b acceptance. Remaining
geometry/raster and overlay consistency remain later OPT-2 work.
No guarantee of no regression before user validation. Roll back seven
runtime files to a506d35 if needed; use original/neutral project copy.
Docs/tests only on GitHub, not runtime overlay.

## Final user acceptance (2026-11-30)

The user confirmed all six Spectrum Sensitivity checklist items passed
and explicitly requested acceptance. See OPT2_1B_ACCEPTANCE_2026-11-30.md for
checklist scope and measurement limitations. The original Windows validation
instructions above are historical; do not require the same tests again to
close OPT-2.1b. Preserve 2854e77 as the accepted runtime. No new source
changes or ZIP needed. Remaining OPT-2 overlay/effect and visual consistency
work is not accepted by this milestone.

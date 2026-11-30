# OPT-2.1a - GPU still-frame presentation and native visibility

Base: 716c46ee0cd4026d8dab214774ceb0fc829b7b84
Branch: feature/b4.3.3-gaussian-glow-filled
Runtime checkpoint: b9c75a14595197f7838e37a3520f05f6dde4edbb
Status (2026-11-30): persistent Loading fixed per user's Windows feedback;
four final functional checks largely OK per user; apparent low FPS and slight
stutter still require investigation before OPT-2.1a closure.

## Evidence and hypothesis

On the preceding image-commit build, the user reported Hybrid GPU still
showing Loading after entering Timeline Preview and sometimes during
paused seeks. Latest WFS-SEEK/WFS-PREVIEW trace showed eight image commits
accepted, with blank=false and paint loading=false (first 0ms seek 20ms).
The user switched the same executable to CPU fallback and confirmed
Loading was brief, self-clearing and the correct image appeared without Play.
This localizes investigation to the GPU presentation path rather than changing
seek timestamp thresholds again. It does not prove a driver fault or which
of the two source risks caused every symptom.

Source findings:
- SpectrumDisplay hides its native child on a blank transition. Previously
  it configured the native surface, rendered/Present'ed while the child was
  hidden, then showed it on a success-class HRESULT. Present can return
  DXGI_STATUS_OCCLUDED (non-failing status, no visible content).
- Phase 6D async staging-ring readback returns cachedPhase3Image, which may
  describe a previous frame. A paused seek needs the current composite now,
  not a future paint that may never occur.
- Hiding a native child after Qt painting has started can leave the
  newly exposed parent region without a fresh Qt paint.

References:
https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgiswapchain-present
https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/dxgi-status
https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_map

## Scoped implementation

- timelineplayback.cpp: explicitly select Timeline still presentation on
  entry, seek, pause and Waiting; use transport intent, not backend's muted
  decoder priming/temporary StalledMedia. Return to normal presentation on
  active Media/Gap playback and on leaving Timeline mode.
- mainwindow.cpp/.h: forward still presentation state to SpectrumDisplay.
  Before a paused/blank Qt paint, hide native child/HUD, release native
  presentation resources and invalidate the background. Schedule a further
  Qt paint if a visible native child exposed a region. Preserve normal
  CPU selection and Qt-only Spectrum modes. For GPU Bars/Particles while
  paused, request current-frame GPU readback. For running playback,
  configure and show native child before Present. Only retain native child
  after successful presentation; otherwise hide it and paint the fallback.
  WFS-PREVIEW presentation= logs path changes and the first presentation after
  blank/still transitions with image PTS and errors; no frame contents/paths.
- gpurenderer.cpp/.h: add optional requireFreshReadback parameter to
  renderColoredRects, default false for existing callers. Native Present
  requires S_OK (DXGI_STATUS_OCCLUDED is not presentation success).
  For a still frame or an attempted native Present failure, render the
  existing GPU composite, CopyResource into the existing staging texture,
  use blocking D3D11_MAP_READ, then copy into QImage. After success retire
  preceding pending async readbacks and replace cachedPhase3Image with the
  current composite, preventing an older pending result from replacing it.
  If readback/render fails use the established Qt CPU fallback. Keep the
  original native no-readback path on successful continuous playback and the
  original async path when native is not attempted and a fresh readback
  is not required.

The paused path changes **presentation**, not the user's Renderer selection:
Hybrid GPU retains D3D11 compositing. It deliberately spends a synchronous
GPU-to-CPU transfer on still-frame paints. Ambient effects/repeated still
paints may cost more; measure before accepting. For non-GPU-capable effects,
multiple layers or absent spectrum, the existing Qt paths remain valid.
No export/encoder, GPU export, TCP transport, audio mixing, media decoder,
project schema, or CMakeLists.txt changes. No changes to the existing
SpectrumDisplay committed-image/PTS Gate policy.

## Files delivered

Only the following 5 changed runtime files in the overlay:
gpurenderer.cpp, gpurenderer.h, mainwindow.cpp, mainwindow.h, timelineplayback.cpp.
timelineplayback.h and timelinepreviewseek.h remain as in 716c46e; all docs
and tests stay in GitHub. For rollback, restore those five runtime files
from 716c46e without reverting any OPT-1 work.

## Verification performed and limits

- Fetched current branch before editing. Reviewed native and readback call
  ordering and existing committed-image handshake; static source checks.
- Standalone C++17 Gate test and header matched Git blobs
  20bd4d7debb011ae14935083e088b922b4af5bc9 and
  7498119d6cc6dc9219432d506afce827ce6dee73 respectively.
  Built and executed on Linux with -Wall -Wextra -Werror -pedantic -O2:
  2056 checks PASS. Built and executed with AddressSanitizer/UBSan:
  2056 checks PASS. They cover unchanged seek metadata logic, NOT this
  native renderer implementation.
- No Windows SDK, D3D11 execution, Qt6 application build or QSV test
  available here. GPU runtime behavior/performance was not verified by the assistant.

## Windows user feedback — 2026-11-30

The user reported: "Đã khắc phục được lỗi Loading..." (Loading issue fixed)
after receiving b9c75a1. Accept this as positive validation of the reported
Loading symptom on the user's machine. Do not infer measured GPU performance,
confirmed native-dxgi resume, or successful export from this short report.
No code changes are necessary solely for this result. Confirm the remaining
regression items below before closing OPT-2.1a; no repeated Loading test
or screen recording is required unless the issue returns.

## Follow-up Windows result and performance triage

User subsequently reported all four checklist items largely OK, with apparent
low FPS and slight visual stutter. The checklist included correct paused seek,
Play/Pause/Resume and Playhead, switching renderer/Source Preview, and QSV
H.264 export. This is a qualitative report; do not claim a measured FPS loss,
verified native playback or specific export timing. Keep the b9c75a1 runtime
unchanged. The newly added blocking readback is used for still presentation
or a failed native Present; repeated fallback during Play could affect frame
cadence. Other possible causes include decoder callback pacing, paint gaps or
uneven Present timings. None is established by the report alone.

Next, on the same project and viewport/effect settings, play the same 10-15s
interval once with Hybrid GPU and once with CPU fallback. Note approximate
HUD Preview FPS during Play (paint rate, not unique video/display FPS),
whether stutter occurs continuously or just after Resume, and copy the
existing Diagnostics report for Hybrid GPU after the run. Include recent
WFS-PREVIEW presentation= lines, especially native-dxgi still=false or
fallback paths and detail=. No new runtime files, build, screen recording,
or repeat export benchmark needed. Use actual diagnostic evidence to decide
whether a narrow playback-performance change is needed. Do not change
seek timestamp policy or revert the working Loading fix simply to chase FPS.

## Renderer A/B follow-up

User observed Hybrid GPU Preview FPS approximately 20 and slight stutter;
CPU fallback Preview FPS was not visible or obscured, with slight stutter
as well. The A/B comparison has now been done. HUD FPS is paint frequency,
not necessarily unique decoded or displayed frame cadence. This result
makes shared preview processing a priority: video frame delivery, PTS
throttle, QVideoFrame::toImage, image scaling, coalesced update/paint and
Timeline audio/Spectrum processing. updateUi samples Spectrum at intervals
of at least 50ms during playback (~20 samples/s maximum), but video frame
updates are independent; matching numbers do not establish causation.
Native Present/readback may still contribute in Hybrid GPU. No source code
change in response to this report alone.

Next collect the existing Renderer Diagnostics report for Hybrid GPU:
prefer a fresh app session, play for 10-15s, click Diagnostics while
playing, then Copy all diagnostics (the report is captured before the
dialog appears). No screen recording, rebuild or repeated export required.
Compare source frame rate/PTS, callback FPS, accepted preview FPS, measured
paint rate, conversion/scale timing, paint gaps, native presentation status
and GPU render/readback/Present timings. A second CPU fallback report or
presentation trace is needed only if the first report leaves ambiguity.

## Diagnostics received (2026-11-30)

See OPT2_1A_PREVIEW_CADENCE_REVIEW_2026-11-30.md for the actual user report,
interpretation and next scoped optimization. The A/B and Diagnostics steps
are complete. Keep the Loading fix. No further runtime change in this review.

## Windows acceptance test

Use existing OPT-2.wfsproject with Hybrid GPU selected. Replace 5 files,
Clean/Rebuild Release, Run. No screen recording.

1. Open Project -> enable Timeline Preview; leave paused. At 0ms, Loading
   may briefly appear but must disappear automatically with the correct scene.
2. Play ~15s -> Pause -> seek 0 -> 8 -> 15 -> 0s, plus arbitrary clicks
   and repeated same-position clicks. Confirm correct image without Play
   and no persistent Loading/flicker. Check paused responsiveness.
3. Resume Play; Playhead and video move normally, without noticeable
   regression, and native D3D11 presentation resumes where supported.
   Pause again; resize and minimize/restore if relevant to the issue.
4. Compare Hybrid GPU and CPU fallback, switch between them while paused,
   and return to Source Preview.
5. If still faulty, send a short relevant Application Output excerpt with
   WFS-SEEK committed-preview-image-ready and WFS-PREVIEW blank=,
   paint loading=, timeline-still=, presentation=, detail=.
   Expected GPU-capable paused path: gpu-current-readback still=true.
   Expected playing native path: native-dxgi still=false.
   qt-video-only, qt-special-spectrum and qt-spectrum are valid for their
   existing modes. cpu-render-fallback means the GPU failed; gpu-async-readback
   indicates non-native asynchronous rendering, not successful native playback.
   Inspect Diagnostics if native resume fails. Do not hide a regression behind
   CPU fallback or mark it accepted prematurely.
6. Only after Preview works in both renderers, one Intel QSV export smoke test
   and user confirmation. OPT-2.1b remains pending.

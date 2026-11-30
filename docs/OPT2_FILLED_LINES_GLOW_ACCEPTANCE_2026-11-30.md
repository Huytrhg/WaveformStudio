# OPT-2 - Filled & Lines Glow Optimization acceptance

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Development branch: feature/b4.3.3-gaussian-glow-filled
Accepted runtime: 69c4a3f09f1718b5e5daa5bb9c1f4c5081613e45
Earlier accepted rollback runtime: bd6a76047a235079d04295774db9224122640ec7
Acceptance update base: 3c44134bab053cc155bf918a87e808c06ccdd1df
Status: ACCEPTED by user for all seven final checklist items.

## Explicit user confirmation

"Tôi đã kiểm tra thành công cả 7 mục Filled & Lines Glow Optimization. Hãy nghiệm thu và cập nhật tài liệu bàn giao trên GitHub."

| Final checklist item | Result (user report) |
|---|---|
| Filled with Glow = 0% runs smoothly. | Pass |
| Filled with Glow = 3% no longer shakes/stutters strongly. | Pass |
| Glow at 10%, 50%, 100% increases brightness appropriately. | Pass |
| Glow Radius and Glow Intensity work correctly. | Pass |
| Waveform Lines runs smoothly with Glow enabled. | Pass |
| QSV 1080p30 Export is visually comparable to Preview. | Pass |
| Pause, Seek, Resume work normally without Loading. | Pass |

This is aggregate qualitative Windows validation. No new numeric Preview FPS,
paint latency, CPU/GPU usage, export duration, pixel-difference or A/V offset
measurements were supplied. Do not infer every extra diagnostic suggestion in
the implementation note was separately tested, exhaustive setting coverage,
or bit-exact Preview/Export equality.

## Accepted implementation

- Shared Qt Spectrum renderer for Filled and Lines: exact sliding-window
  two-pass box blur with the prior integer rounding, in-bounds edge
  normalisation and blur radius. Thread-local layer/scratch buffers are reused,
  cleared and redrawn each frame. Full canvas remains intentional; two images
  retain about 15.8 MiB at 1080p per active thread, plus column sums.
- Correct combined Spectrum opacity * Glow * Glow Intensity at halo composite
  exactly once, with unchanged crisp foreground geometry. Zero strength
  bypasses blur. Previously ineffective Lines audio-peak modulation removed;
  no new modulation introduced. Other Spectrum modes and Edge Glow/Bokeh,
  FFT, shared timing/state, NV12, native presentation, seek/loading and
  bounded TCP export transport remain unchanged by this patch.
- Three changed/new runtime/build files: CMakeLists.txt, spectrumrenderer.h,
  spectrumglowblur.h. See OPT2_FILLED_LINES_GLOW.md for implementation,
  delivery archive and prior standalone test details.

## Verification history and repository identity

The implementation record reports 6,069,910 standalone C++ checks passing
optimized and ASan/UBSan with verified test/core blob identities. The earlier
Linux blur-only measurements were 11.2763 -> 2.19416 ms (640x360, radius 8)
and 150.623 -> 19.4249 ms (1920x1080, radius 11); not user-machine FPS or
end-to-end timings. Qt spectrumSoftGlowStrength test was added but not run
by assistant; no assistant-run Windows build or GPU validation. This
acceptance adds the user's seven reported Windows outcomes, not new
assistant-run tests.

Before acceptance, compared complete non-tree path/blob identities at
69c4a3f09f1718b5e5daa5bb9c1f4c5081613e45 and 3c44134bab053cc155bf918a87e808c06ccdd1df:
only documentation differs, including the newly uploaded root
Waveform Lines Doc.md. Preserve that file unchanged; its presence does not
constitute authorization to implement a new waveform algorithm.
All three runtime/build blobs are unchanged:
- CMakeLists.txt: c0023bc94d2b2665532e14f6e2d1e3b5439f9157
- spectrumrenderer.h: 16b01185984043aebde79b162678bbac25d4c71c
- spectrumglowblur.h: 54691e123bb758e516a6ddb4c309db9ac87b3252

## Continuation

Freeze 69c4a3f09f1718b5e5daa5bb9c1f4c5081613e45 as latest accepted runtime and rollback
boundary; bd6a76047a235079d04295774db9224122640ec7 remains the earlier Edge Glow/Bokeh
checkpoint. This update is documentation only. No new ZIP, rebuild or
repeat seven-item checklist needed. Full OPT-2 remains open. When the user
authorizes next work, review remaining fixed-pixel geometry/raster/color
details as warranted, keyframes/animation/A/V and end-to-end CPU
medium/veryfast/QSV, bounded transport, Cancel, output validation and
safe-saving exit criteria against previously accepted evidence. Read
Waveform Lines Doc.md if Lines design is relevant; confirm scope before
changing accepted behavior. Target gaps, not redundant benchmarks.
Do not advance to OPT-3 or change runtime merely to close documentation.

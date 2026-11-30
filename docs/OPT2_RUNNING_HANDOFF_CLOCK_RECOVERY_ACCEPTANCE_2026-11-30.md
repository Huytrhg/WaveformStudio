# OPT-2 - Running Handoff Clock Recovery acceptance

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Development branch: feature/b4.3.3-gaussian-glow-filled
Accepted runtime: fc7ebe863180fb0f2db87015a3598084a8870456
Earlier accepted rollback runtime: 0ff628ea3a7c865ef4063f949b25094d57429615
Rejected intermediate transition candidate: 3d4f391205ed57ee88667bfd57af673f285db6d0
Acceptance update base: 0e6958ce4c9105b76992a4dc848efb804e23b96c
Status: ACCEPTED by user for all six final checklist items.

## Explicit user confirmation

"Tôi đã kiểm tra thành công cả 6 mục Running Handoff Clock Recovery. Hãy nghiệm thu và cập nhật tài liệu bàn giao trên GitHub."

| Final checklist item | Result (user report) |
|---|---|
| Cold Playback: close/reopen the project and play through the clip boundary without first seeking into the lower clip. | Pass |
| Repeat Cold Playback a second time. | Pass |
| Scrub into the lower clip, return to the first clip and play through the boundary (Warm Playback). | Pass |
| No persistent Loading or need to move the Playhead manually. | Pass |
| Pause, Seek, Resume at the boundary work normally. | Pass |
| Snap always on, toolbar button absent and Shift bypass works. | Pass |

This is aggregate qualitative Windows validation of the exact six-item final
checklist. It establishes successful reported cold/warm transitions without
persistent Loading or manual playhead intervention and confirms always-on Snap
(including hidden button and Shift bypass) in this runtime. No separate
measurement of transition latency, freeze/black-flash duration, A/V offset,
FPS, GPU utilization, or pixel parity was supplied. Do not infer entirely
gapless/frame-exact transitions, that every optional diagnostic test was
separately performed, or that all renderer/media combinations were tested.
No new assistant-run Qt or Windows tests.

## Accepted implementation and history

- Earlier accepted 0ff628e fixed the persistent overlap handoff in the
  reported cases and delivered thin 1px clip borders. Brief Loading was
  reported afterward. 3d4f391 added a bounded outgoing-image bridge and
  always-on Snap, but failed reported cold/warm transition tests. Preserve
  that failure record; it is not retroactively accepted.
- The prior failure trace had Timeline 28467ms, incoming target 1614ms,
  running prime at wait 155ms without a committed image, two retries,
  201 committed images after 7167ms, and player at 7383ms while the Timeline
  stayed frozen. The subsequent manual paused seek accepted the 1600000us
  frame at wait 253ms. These are historical observations, not measurements
  of the newly accepted runtime.
- fc7ebe8 allows up to 350ms from seek issue for the exact committed frame
  before running prime; successful seeks release immediately. The strict
  paused gate and its existing fallback remain unchanged. Fresh known-PTS
  running frames may lag player position by up to 100ms from frame end,
  subject to the existing 250ms forward window and half-open segment end,
  source and generation checks. Retry grace measured from actual prime;
  two original-target retries, then pause and re-seek at boundary if
  exhausted. Exhausted fallback is not an automatic transition pass.
  No unconditional unlock, decoder prefetch or new GPU readback.
- Independent outgoing Qt composite snapshot capped at 960x540, visible
  for at most 400ms during eligible automatic Media-to-Media handoff;
  not incoming frame evidence. Clear on release/pause/seek/gap/end/error;
  no renewal on retry. A brief freeze or Loading on a slow source can
  still occur. Snap always on for Move/Trim, hidden button, existing
  Shift temporary bypass and exact numeric edits retained. The final
  user checklist confirms Snap on fc7ebe8, not on the rejected candidate.
- Preserve prior thin borders and trim hit areas, VideoPlan, committed
  image gate, native D3D11 presentation, NV12, accepted Spectrum/Glow/Bokeh,
  timing/state, project schema and exporter.

## Repository and verification

All 131 non-tree paths at the accepted runtime were compared with the
pre-acceptance HEAD; differences are only five documentation files.
The three recovery runtime files and standalone test have unchanged blobs:
- timelineplayback.cpp: bb65728c88fe9abef3162b2b8f66b731ba1003ad
- timelineplayback.h: c9b3d181affff9f8572d32e9a38e05215979a6b1
- timelinepreviewseek.h: ea5a7286fec10a030414247aead441f2d9828d40
- tests/previewseek/test_previewseek.cpp: 8a7cb7286b3107efc570540728f7039d873c533e

Historical implementation verification: 342,938 standalone C++ policy
checks PASS optimized and ASan/UBSan; previous boundary-hold policy
4,064 checks PASS in both configurations. Qt integration/Snap mouse
test not run by assistant. See OPT2_RUNNING_HANDOFF_CLOCK_RECOVERY.md
and OPT2_BOUNDARY_HOLD_ALWAYS_SNAP.md for exact scope and limitations.
Acceptance adds the six user-reported outcomes, not new benchmarks or
independent execution.

## Continuation

Freeze fc7ebe863180fb0f2db87015a3598084a8870456 as latest accepted runtime and rollback boundary.
Keep 0ff628ea3a7c865ef4063f949b25094d57429615 as the earlier overlap/thin-border checkpoint.
This update is documentation only; no new ZIP, rebuild or repeat checklist
needed. Full OPT-2 remains open. When user authorizes further work, review
remaining visual details as warranted, keyframes/animation/A/V alignment
and final CPU H.264 medium/veryfast/QSV, bounded transport, Cancel, output
validation and safe-saving criteria against existing evidence. Target only
remaining gaps; do not reopen accepted transition/Snap work without new
evidence. Keep prefetch or further transition-latency work separate from
this acceptance, with explicit scope and evidence. Do not advance to
OPT-3 before final OPT-2 acceptance.

# OPT-2.3d — Final Validation

Date: 2026-12-02 (Asia/Ho_Chi_Minh)
Status: ACCEPTED 6/6 by user on 2026-12-02, see OPT2_3D_FINAL_VALIDATION_ACCEPTANCE_2026-12-02.md.
Baseline and latest accepted rollback: 0dfcfb18f33de3f8c9486b19854c01c9a17a938f
Previous accepted continuous-clock checkpoint: 47f8466bce01e963e3ed8b9729582a4067692ddb
Acceptance: OPT2_3_AUTOMATIC_PROXY_PREPARATION_ACCEPTANCE_2026-12-02.md

## Purpose and constraints

Close OPT-2.3 on the integrated accepted runtime, not by adding another
optimization without evidence. Retain the prior accepted indexed Proxy,
dual-decoder and continuous-clock results. Reuse all earlier user
confirmations and detailed logs. See OPT2_3_INSTANT_SEEK_SEAMLESS_PLAYBACK.md
for the staged goals and OPT2_PREVIEW_EXPORT_CONSISTENCY.md for the
remaining full OPT-2 exit criteria. No cache clearing, code change or
repeat build is required solely for this docs-only checkpoint.

Targeted Windows Release integration test using one existing mixed
project (prefer the previously tested ~88s project if available);
include visible upper/lower overlap, adjoining different-source and
trimmed contiguous same-source cuts, a gap/project end, and existing
audio/effects/keyframes. If a scenario is absent, use a small copy of
the project, not a destructive edit of original media/project. Existing
valid proxies remain; cold decoder state is distinct from an absent
disk proxy. Use an already unavailable or still-preparing source only
if convenient for a real fallback case; do not deliberately corrupt
or delete valid cache. One or two representative playback runs plus
targeted interaction checks; no repeat of all historical tuning runs.

## OPT-2.3d Windows integration checklist

| ID | Exercise | Pass condition / report |
|---|---|---|
| D1 | Reopen project, random Seek at start/middle/end, before/at/after a cut, including a trimmed offset. Test first access and repeated access. | Correct visible clip/source time and final frame; no stale scene or persistent Loading; ready proxy used as applicable. |
| D2 | Rapid forward/back scrub across multiple sources and overlap, release at a chosen point; Pause/Seek/Resume, then seek to zero. | Latest request wins, no stale frame or effect state, paused image stable; resume from requested timeline position. |
| D3 | Play one complete mixed sequence with prepared cuts, same-source contiguous cuts, lower-track reveal, and gap/end if present. | Correct clip order and timing; smooth reported video/audio, no persistent Loading; verified promotion or truthful bounded fallback. Do not require every arbitrary unprepared cut to promote or a zero-latency guarantee. |
| D4 | Observe A/V and animated/effect state across Play/Pause, cut, gap and replay; exercise CPU fallback and normal Hybrid/GPU mode where available on a representative clip. | No obvious accumulating A/V drift, audio reset at a successful promotion, unexpected stale overlay or visual regression. Intentional Pause/gap/end behavior is not a failure. Inspect clock traces if anomalous; software clock measurements are not acoustic/display latency. |
| D5 | While a fresh proxy is preparing (if available), interact, Play/Pause, change project; reopen and recheck Ready. Observe Windows Task Manager on repeated Seek/Play and project switches. | Existing accepted foreground cancellation/requeue and reuse preserved; no stale old-job result, unbounded RAM growth, runaway worker or persistent UI freeze. Not full OPT-4 long-project stress qualification. Record approximate working set trend, not a hard process-memory cap. |
| D6 | If a source is not Ready, try normal Seek/Play and then after it becomes ready if applicable. | Original-source fallback works; no incorrect cached frame or deadlock; meaningful error for genuinely unavailable original media. May reuse actual earlier evidence if no convenient source; record N/A or prior evidence explicitly, do not manufacture a failure. |

For normal cached cases, aim for responsiveness near one preview/display
cycle (16-33ms under suitable load) as originally proposed; measure
WFS-PROXY hit readMs and requestAgeMs and WFS-SEEK/WFS-PREVIEW timings
only where available. Do not treat one slow read or an exact fallback
as automatic failure without UX/context; no fabricated numerical
thresholds or actual display-latency claim. Earlier accepted 15/15
noncontiguous promotions, 18/18 interior cuts, five compensation pulses
at 47f8466 remain prior evidence, not rerun on 0dfcfb1.

## Evidence to send

Report D1-D6 as OK/problem/N/A with concise description and timestamp
for anomalies. Send relevant WFS-PROXY, WFS-SEEK, WFS-PRELOAD,
WFS-HANDOFF, WFS-AV lines for one representative full Play and any
failed case; only the relevant lines are needed for other checks.
No need for screen recording during playback. If RAM growth suspected,
report Task Manager working set before/after repeated operations and
whether it settles after closing/reopening project. Existing caps are
for specific cache resources, not a process RSS bound. If first
project-switch issue recurs, capture displayed state and logs around
Save/Open/return. Record pass/fail with scope, do not tune an accepted
subsystem without new evidence. No new Windows results claimed here.

## Separate full OPT-2 exit criteria

After D1-D6 and user acceptance, review open visual/temporal and
end-to-end export criteria in OPT2_PREVIEW_EXPORT_CONSISTENCY.md.
Earlier OPT-1 record confirms CPU libx264 medium/veryfast and QSV
855-frame baseline after hotfix, and prior OPT-2 scoped QSV/visual and
keyframe/A/V acceptance records remain valid. They are not a fresh
0dfcfb1 export retest. Use one short representative existing project:
verify CPU medium/veryfast and QSV outputs are playable, expected
duration/frame counts/A/V, visual consistency at same timeline time,
bounded transport, Cancel and safe saving (never risk original media;
cancel a separate test output and ensure an existing destination is
not damaged). Reuse prior evidence, target gaps rather than repeat
all encoder benchmark matrices; compare Lines/Circular/Filled fixed
pixel details only if material; document residual raster/codec
differences, no bit-identical claim. Complete full OPT-2 only after
remaining exit evidence and explicit user acceptance. OPT-3 remains
planned; no performance-acceleration patch in this validation stage.

## OPT-2.3d D3 gap-aware candidate (2026-12-02)

User reports D1/D2/D4/D5/D6 PASS at accepted 0dfcfb1; D3 not accepted.
New observed Video -> Gap -> Video transition stalls, and user reports
stutter can remain after subsequently moving previously separated clips
into adjoining/overlap layout. Clips initially adjoining/overlapping
work well. User directs scope to genuine gaps, not a general retune.
Actual run19 starts at59365, cut60022 at elapsed716, gap-enter at765
with audio epoch41->42, gap length683 to60705, gap cut elapsed1424.
Boundary image target38109/PTS38104733 paint-start10ms; actual decoder
commit wait416ms, media-ready at1880 (456ms after gap cut), audio
epoch42->43. Correct AV1 incoming frame [38104733,38138100) at38109.
Pause at61601 elapsed2764. This excerpt establishes real gap fallback
and audio resets, not the cause of later edited adjoining/overlap
stutter or actual acoustic/display latency. No preload of the next
decoder across the gap in the old phase-specific scheduler.
Candidate d1e8163577b8be8acd895c2cd413196ba757cfe3, overlay four runtime/build files on 0dfcfb18f33de3f8c9486b19854c01c9a17a938f,
delivery cd893b01c676e3ace166c6862d3a7000df23005a; see OPT2_3D_GAP_AWARE_PROMOTION.md. Look through a genuine gap (clipId0,
empty path) only; same 3s lookahead to incoming video, existing media
or elapsed gap clock for recovery budget. Natural stable-plan Media
-> Gap avoids suspend and retains only matching standby request.
Gap -> Media can promote through unchanged exact decoder gate; otherwise
existing bounded fallback. No changes to cache, audio engine, decoder
stabilization, compensation policy or exporter. Existing directly
adjoining/overlap transition paths retained. Added gap-target,
gap-enter-continuous and fromGap trace fields. Pure C++ policy tests
200023 PASS optimized and ASan/UBSan, stand-in half-open Plan/Segment
types; exact tested header/test hashes verified. No Qt/Windows build.
Retest D3: short/long gap, playback begun inside gap, then edit same
gap closed and overlap, verify previous direct-cut behavior. Preserve
all five reported PASS items; target affected regressions only.
Latest accepted rollback remains 0dfcfb1; candidate not accepted.
Final OPT-2.3d and full OPT-2 remain open.

## Final Validation acceptance / remaining Lines scope (2026-12-02)

OPT-2.3d and integrated OPT-2.3 accepted at d1e8163577b8be8acd895c2cd413196ba757cfe3 by user confirmation, including five successful gap/direct retests (5/5 promotions, no fallback, audio epochs17..21 each continuous). See OPT2_3D_FINAL_VALIDATION_ACCEPTANCE_2026-12-02.md. P1-P6 Preview/Export Consistency user reports PASS but explicitly reserves Waveform Lines design and requests root Waveform Lines Doc.md bump algorithm. All other accepted results preserved; final OPT-2 closure and OPT-3 pending this scoped Lines change. Latest accepted rollback d1e8163. No new encoder metrics claimed. Root specification preserved unchanged (blob bdb0ca97fd6137918d55ec37f75ece69cbf10de0). See OPT2_WAVEFORM_LINES_BUMP.md.

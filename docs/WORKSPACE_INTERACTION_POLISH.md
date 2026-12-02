# Workspace Interaction Polish

Date: 2026-12-02
Accepted base: d43190b8389e768dd99eed1d5662ede487f7cfb0 (OPT-2, R1-R5 PASS by user)
Candidate runtime: 85ef2c5ab48565e03b54e99e765daa3fe5f0609f
Delivery: https://github.com/Huytrhg/WaveformStudio/archive/77f7510217844662d37209fc84e9a0c5287d8263.zip
Status: ACCEPTED by user, U1-U5 PASS on 2026-12-02. The two subsequent Timeline refinements are also accepted at 21fdc73 (T1-T4 PASS); see TIMELINE_SELECTION_RIPPLE_DELETE.md.

## User scope and decisions

1. Show actual Lines Color A / Color B as button swatches, not hex strings.
   Main properties and modal effect editor use the same alpha-aware
   checkerboard icon. The ARGB values, picker, property keys, undo and
   project serialization are unchanged. Hex remains in tooltip.
2. Custom two-headed horizontal arrow with two central vertical strokes
   in the existing start/end trim hit areas. Hover and drag use the
   same classifier. Locked clips / locked linked partner are not
   advertised as editable on hover. Ordinary cursor outside trim zones.
3. S toggles persistent pointer cut mode; Esc also exits. No autorepeat
   toggle, no override in text editors or modal dialogs, no switching
   mid-gesture. Cross cursor and cosmetic 1px dashed vertical guide;
   repaint just old/new guide strips. Click within the hit clip cuts at
   mouse timeline time, rounded to milliseconds, without moving
   Playhead or invoking seek. Empty space/ruler/clip endpoints do not
   create cuts. Reuse existing split transaction, source ranges,
   animation/fade semantics, linked pair rules, locked-track checks,
   clip limit and Undo/Redo. Right-click Split at Playhead remains.
   No new snapping or frame-quantization rule: pointer time uses the
   existing coordinate-to-time conversion. Reset cut mode on successful
   project replacement; clear visual guide on leave/hide/deactivation.
4. Audio clip paint only: remove inward outline and horizontal/bottom
   padding, retain title/header region, use lighter fill for selected
   audio and error tint for invalid ghost. Waveform sample data,
   timing and fade/linked decorations unchanged. Other track outlines
   retained. Selection indication intentionally changes from border
   to fill.
5. Left double click in ProjectMediaList opens the same multi-select
   Import dialog as Ctrl+I. Existing filters and extension/probe
   classification retained. Deduplicate exact selected paths; existing
   ready entries reused, old missing metadata may still be probed.
   New mediaimportbatch.h holds one current item, tracks completions and
   generation. Queue remains busy between files. Start next through
   context-bound deferred callback (safe for synchronous cache hits).
   Preserve per-video probe timeout and audio decoder/cache limits.
   Failed items advance; summary reports totals including already
   imported media, first 12 error descriptions and WFS-IMPORT log for
   each failure. No automatic placement on Timeline. No new decoding
   threads; existing audio preparation can run according to its
   previous scheduling. Import again while a batch is active offers
   cancel of current and remaining jobs, keeps completed media; pause
   queue advancement during confirmation. Cancellation abandons audio
   import intent but may allow the existing cache job to finish, same
   as earlier cancelImport behavior. Save/New/Open/Close, export, remove
   media and old-media metadata probe guarded for batch lifecycle.
   Proxy service treats full batch as busy, retaining idle-only policy.
   No change to original media, file formats or project schema.

## Verification and limitations

Standalone C++17 media batch test, -O2 -Wall -Wextra -Werror -pedantic
and separate ASan/UBSan build: 103786 assertions PASS in each.
Tests cover one in-flight item, matching/wrong completion, order,
continue after failure, active inter-job state, drained state, nested
begin rejection, generation changes and cancellation; 5000 randomized
batches. Exact verified blobs:
mediaimportbatch.h ad1be42db9e1b8ebf3021806f89a7bd7a8b6015c
tests/project/test_media_import_batch.cpp 12c1fc5383bac4406e2d181db4b0cd5ca656529e
Qt regression test added to tst_project_persistence for S toggle,
mouse cut at 4000 ms while Playhead 1234, exact source in-point,
linked pairs, boundary rejection, undo/redo, locked partner, Esc
and reset on restore. Qt SDK / Windows build unavailable in assistant
environment. These Qt tests were not executed; actual cursor,
swatches, waveform painting, native file dialog and asynchronous
backend integration require user validation.

Verified tree changes: exactly ten runtime/build files and three
developer test files. All accepted Lines shape, RMS, FFT, halo,
painter, spectrum renderer, audio engine, timeline and source
exporter, proxy store, preloader, effect schema, project rules,
clip timing rules and original Lines specification blobs unchanged.
timelineplayback.cpp changes only the import-busy guard for proxy
preparation. mainwindow.cpp changes the requested UI, batch dispatch,
shortcut and export guards, not rendering algorithms.

Ten exact delivery files:
CMakeLists.txt, effectclipeditor.h, mainwindow.cpp, mainwindow.h,
mediaimportbatch.h (new), projectcontroller.cpp, timelineplayback.cpp,
timelineproject.cpp, timelinewidget.cpp, timelinewidget.h.
Developer-only test files excluded from archive. Delivery tree/blob
contents verified, ZIP binary not downloaded. Delivery branch
delivery/workspace-polish-85ef2c5: download only, never merge.

## Windows targeted validation

Overlay on d43190b; Run CMake -> Clean Project -> Rebuild Project
(Release). Keep valid proxy caches and use a test project copy.
U1: Lines A/B swatches show chosen color/alpha and restore after
save/reopen, switch to Gradient and back.
U2: hover/trim both ends of Video/Audio/Effect clips, check cursor
returns outside the edge; locked tracks stay protected.
U3: S toggles guide, cut at mouse not Playhead, linked video/audio,
empty/boundary/locked rejection, Undo/Redo, Esc, repeated cuts and
project reopen clears mode. Check normal move/trim/scrub after exit.
U4: Audio waveform no clipping outline or extra side/bottom padding,
selected clip still recognizable, other tracks unchanged.
U5: double click empty/filled media list, select mixed files, confirm
correct Video/Audio entries and durations, duplicate suppression,
continue after invalid file, cancel remainder (completed items stay),
save/open after import, proxy creation resumes after idle. Keep existing
PCM cache budget in mind; do not claim unlimited batch size or
instant decoding.

Only smoke-test the accepted Lines playback/export and transport
if needed. Do not rerun the full OPT-2 checklist solely for these UI
changes. User has already accepted OPT-2 at d43190b. Do not mark
new workspace runtime accepted until targeted retest; OPT-3 not started.

## Workspace acceptance and Timeline Selection / Ripple Delete follow-up (2026-12-02)

User confirms U1-U5 PASS on 85ef2c5ab48565e03b54e99e765daa3fe5f0609f. Accepted workspace rollback now 85ef2c5; OPT-2 remains accepted at d43190b. New requests: thin white Audio selection outline like Video without inward waveform border; gap Ripple Delete like Premiere. Candidate 21fdc737949b5858b50c8af249cdece405c18217: exterior selected-only Audio outline, bounded gap selection/context Ripple Delete/Shift+Delete, selected-clip Ripple Delete extended to reciprocal linked partners. Same-track suffix plus linked partners only, no all-track ripple; locked/conflicting destinations reject atomically. Four-file overlay https://github.com/Huytrhg/WaveformStudio/archive/a6772a6583adca8c38d6dd20c4a5098e96f2c4bc.zip on 85ef2c5 (delivery-only, never merge). 35026 standalone checks PASS each optimized and ASan/UBSan. Qt integration tests added but not run; Windows validation pending. See TIMELINE_SELECTION_RIPPLE_DELETE.md. OPT-3 not started.

## Timeline Selection & Ripple Delete acceptance (2026-12-02)

User confirms T1-T4 PASS on 21fdc737949b5858b50c8af249cdece405c18217, with no additional issue in the report: synchronized Video/Audio selection outline without shrinking the waveform, gap Ripple Delete via context menu and Shift+Delete, linked clip Ripple Delete/Undo/Redo/locked-track protection, and Save/Open plus playback through the edited cut without observed A/V mismatch. Accept this runtime as the latest rollback and starting baseline for the next phase. Workspace U1-U5 remain accepted at 85ef2c5; OPT-2 remains accepted at d43190b. The scope remains same-track ripple plus linked partners, not all-sequence sync-lock ripple. This is user-reported Windows validation, not independent Qt execution, pixel measurement or a new export performance benchmark. No runtime changes or new build package for this acceptance. OPT-3 GPU Export Acceleration is the next planned phase, ready to begin when requested; implementation has not started.

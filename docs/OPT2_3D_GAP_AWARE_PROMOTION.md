# OPT-2.3d — Gap-aware Decoder Promotion & Continuous Audio

Date: 2026-12-02 (Asia/Ho_Chi_Minh)
Branch: feature/b4.3.3-gaussian-glow-filled
Accepted rollback: 0dfcfb18f33de3f8c9486b19854c01c9a17a938f
Base docs HEAD: 306e2c6e508d61678e17730b73790b9e24a072a5
Candidate: d1e8163577b8be8acd895c2cd413196ba757cfe3
Delivery: https://github.com/Huytrhg/WaveformStudio/archive/cd893b01c676e3ace166c6862d3a7000df23005a.zip
Status: ACCEPTED by user, all five targeted retests passed; see OPT2_3D_FINAL_VALIDATION_ACCEPTANCE_2026-12-02.md.

## Evidence and scope

User reports D1, D2, D4, D5, D6 PASS; D3 exposes Video -> Gap -> Video
stutter. User clarifies initially adjoining/overlapping clips do not
exhibit it; after playing with a gap, subsequent dragging of those
clips together or into overlap may still stutter. User expects gap
fix to help and chooses this narrow scope. No independent evidence
yet identifies a cause for that subsequent edit history; retest it
rather than assume the fix covers it. Do not retune already accepted
direct transition behavior.

Actual supplied run19 (milliseconds):

| Event | Timeline | Elapsed | Audio epoch |
|---|---:|---:|---:|
| play-request | 59365 | 0 | sink absent |
| audio-start | 59365 | not timestamped | 41 |
| cut-before Media | 60022 | 716 | 41 |
| gap-enter | 60022 | 765 | 42 |
| cut-before Gap | 60705 | 1424 | 42 |
| media-ready | 60705 | 1880 | 43 |
| pause-request | 61601 | 2764 | 43 |

Gap scheduled length 683ms. Audio stop reason transport at both
boundaries; independent audio timeline regions present and sink errors0
in snapshots. At gap exit, boundary-image-used target38109 pts38104733,
cache-paint-start10ms, issuing-set-position wait13ms,
prime-running-decoder wait366ms, committed-preview-image-ready
wait416ms/seekAge403ms. Incoming original AV1 source 1080p29.97,
frame [38104733,38138100) covers target38109. Gap-cut to media-ready
456ms, timeline frozen at60705; no promotion in this excerpt.
400ms cached image lifetime can explain a brief Loading flash,
but actual screen visibility and acoustic interruption not measured.
The boundary image may originate from RAM or disk; excerpt alone
does not establish which. Old servicePreload only Media and
immediate next segment; genuine gap prevents requesting next video.
beginAt suspends audio/cancels standby, beginGap cancels again,
promoteBoundary requires Media. No independent-clock rewrite needed.

## Implementation

- timelinegappolicy.h distinguishes genuine empty plan segment
  (clipId0, empty path, valid interval) from missing/unreadable clip.
  nextVideo looks through at most one merged genuine gap. A direct
  contiguous same-source cut still requires no standby; same file
  after a gap does. Never skip an unresolved clip.
- servicePreload selects target video boundary within existing 3000ms
  horizon; supports Media across gap and running genuine Gap.
  Recovery distance uses matching requested target and existing live
  outgoing mapped player clock or existing gap elapsed clock, never
  another independent project clock. Stable plan required for new
  gap-specific starts and recovery. Existing exact request, single
  standby, timeouts and retry caps retained. Scrub path unchanged.
- Natural running Media->genuine Gap with stable plan uses beginGap
  without suspending mixer. Retain matching valid standby request
  (full source fingerprint, timeline boundary, source target) only;
  otherwise cancel. Existing gap clock/blank rendering/effects;
  clear active player source as before. No cached video displayed
  during a gap. User seek, missing/error gap, pause and end keep
  normal lifecycle. Do not retain old job after plan changes.
- Gap->Media eligible for the existing takePromotable strict gate
  only if genuine gap, running, adjacent scheduled boundary, stable
  plan, no pending seek/export/gesture. After successful verified
  swap enter Media, invalidate gap clock, existing startup grace and
  bounded clock compensation/audio policy apply. Recycle/delete
  empty outgoing player through existing preloader. No reopen/seek
  or suspend on success. Failure keeps old bounded beginAt fallback
  (including possible short hold/Loading/audio reset). Direct media
  cuts retain existing eligibility and exact gates.
- WFS-PRELOAD gap-target phase/timelineMs/targetMs/remainingMs,
  WFS-HANDOFF gap-enter-continuous timelineMs/endMs/standbyRetained,
  promoted/fallback fromGap=true or false. A retention log indicates
  request matched, not proof decoder is already promotion-ready.
  Existing audio epoch, exact frame, first-live-frame traces remain.
  Unchanged original renderer, audio mixer, proxy/cache, project
  schema, export, preloader stabilization/recovery implementations.

## Executed verification

Pure C++17 standalone helper and test with half-open Plan/Segment
stand-ins (matching VideoPlan API). Include reported 683ms case,
missing-source/error gap rejection, trailing gap, direct same-source
contiguity, same-file after gap, entry conditions, recovery remaining,
50000 randomized four-check cases.
g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic PASS200023.
g++ -std=c++17 -O1 -g same warnings -fsanitize=address,undefined
-fno-omit-frame-pointer -no-pie PASS200023.
Exact tested blobs:
timelinegappolicy.h a2ba22dd5676f7b68223c8390c5013b956337d92
tests/previewseek/test_gap_policy.cpp 585194efa815731bab54c174d2fb4d91e652c1b6.
Reviewed candidate integration diff, all CMake runtime file paths and
verified delivery tree of four exact files:
CMakeLists.txt, timelineplayback.cpp, timelineplayback.h,
timelinegappolicy.h. Development tests on main branch only.
No Qt SDK, Windows playback or real audio/device test here. Pure
tests do not prove the integrated backend is smooth. ZIP binary
not independently downloaded; never merge delivery-only branch.

## Targeted Windows retest

Overlay four files on accepted 0dfcfb1; Run CMake, Clean Project,
Rebuild Release. Keep valid cache. Use affected project copy:
1. Same ~683ms gap. Start >=3s before first cut where practical;
   also repeat original near-cut start ~657ms before gap.
   Expect gap-target before gap (time permitting), matching standby
   retained, real promotion-ready, promoted fromGap=true and
   cut-promoted. Check same audio epoch across cut-before/gap-enter
   and successful promotion if audio sink healthy; no stale video
   in gap. No persistent Loading, correct target, smooth perceived
   audio/video. Not a guarantee for very short notice.
2. Gap longer than 3s (e.g. 5s), and Play starting inside it.
   Preparation only when incoming boundary within horizon. Check
   black/effects and exact target. Test Pause/Seek inside gap then
   Resume; intentional pause resets are fine.
3. Move previously separated clips together and overlap in same
   project, without restarting app. Play from at least 5s before
   relevant cut; check same-source and distinct-source direct
   transitions as available. If stutter remains, capture exact
   post-edit logs, not assume cause identical to gap.
4. If convenient, Play across genuine gap when standby is not
   ready. Existing safe fallback should reach correct source
   frame, not wrong frame or unbounded wait. Do not delete cache
   solely to create failure. D1/D2/D4/D5/D6 prior PASS retained;
   targeted Pause/Seek/Resume/effects/audio regressions only.

Send WFS-PRELOAD, WFS-HANDOFF and WFS-AV around gap entry/exit
and any post-edit issue. If fallback, include WFS-SEEK around it.
D3 remains pending. Accepted rollback 0dfcfb1. Full OPT-2 remains
open, OPT-3 not started.

## Final Validation acceptance / remaining Lines scope (2026-12-02)

OPT-2.3d and integrated OPT-2.3 accepted at d1e8163577b8be8acd895c2cd413196ba757cfe3 by user confirmation, including five successful gap/direct retests (5/5 promotions, no fallback, audio epochs17..21 each continuous). See OPT2_3D_FINAL_VALIDATION_ACCEPTANCE_2026-12-02.md. P1-P6 Preview/Export Consistency user reports PASS but explicitly reserves Waveform Lines design and requests root Waveform Lines Doc.md bump algorithm. All other accepted results preserved; final OPT-2 closure and OPT-3 pending this scoped Lines change. Latest accepted rollback d1e8163. No new encoder metrics claimed. Root specification preserved unchanged (blob bdb0ca97fd6137918d55ec37f75ece69cbf10de0). See OPT2_WAVEFORM_LINES_BUMP.md.

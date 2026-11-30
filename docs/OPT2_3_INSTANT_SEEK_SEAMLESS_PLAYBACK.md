# OPT-2.3 - Instant Seek & Seamless Timeline Playback

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Accepted baseline: fc7ebe863180fb0f2db87015a3598084a8870456
Scope approved by user: "Đồng ý triển khai OPT-2.3".
Keyframes/Animation/A/V user acceptance: OPT2_KEYFRAMES_AV_ACCEPTANCE_2026-11-30.md.

## Goal and constraints

User requests correct image immediately at a clicked Timeline time, smooth
scrubbing and seamless transitions across overlapping/adjoining clips,
without normal Loading/Seeking flashes. Aim for the perceived responsiveness
of a professional editor; do not claim every arbitrary cold compressed-video
seek has zero latency. GOP structure, decoder/backend, storage, preview
compositing and audio clocks impose real limits. Missing/invalid media and
long waits must retain meaningful status/error handling. Do not fake
responsiveness with a wrong or out-of-time frame or unbounded retries.

Current baseline uses a single QMediaPlayer, 45ms trailing Seek debounce,
source stop/open/seek on natural transitions, committed-image gate and
bounded running recovery. Audio suspends during Waiting. Boundary hold
(max 400ms) masks a short black flash but is not prefetch or gapless.
WfsVideoPlan already selects topmost visible clip and exact source offset
using half-open intervals. Preview images already downscale to 960x540.
Retain Source Preview, accepted Effects/Spectrum/NV12/native renderer,
export transport and project schema. Keep the existing paused Seek gate,
running recovery and rollback boundary until replacement is independently
validated. Do not conflate cache presentation with decoder readiness.

## Staged implementation

| Stage | Scope | Status |
|---|---|---|
| OPT-2.3a | Immediate click/release dispatch; bounded exact source image cache; newest drag request wins; measure latency | First runtime candidate c8c42dd603f55c567658b37ef1a89ad2725f327b; Windows validation pending |
| OPT-2.3b | Lookahead from visible VideoPlan; separate standby decoder/source and verified prepared frame(s); atomic promotion at adjoining/overlap boundaries | Planned; after 2.3a user validation |
| OPT-2.3c | Continuous project/audio clock across prepared transitions, bounded buffering/recovery; avoid unnecessary audio reset; keep seek/animation state consistent | Planned; after validated preload |
| OPT-2.3d | Cold/warm random Seek, rapid scrub, prepared and unprepared boundaries, A/V, RAM and rendering regressions; final OPT-2 exit criteria | Planned |

2.3a is deliberately passive caching of already committed Preview frames,
not an independent FFmpeg decoder or active neighborhood prefetch. The
existing Qt asynchronous decoder handles misses. Active lookahead/prefetch
belongs to 2.3b, with resource caps and independent source/generation
identity. If decoder readiness is inadequate for continuous audio, use a
correct bounded fallback rather than pretending the frame was ready.
Proxy media/long-GOP indexing can be evaluated only if measurements show
cold random Seek remains a bottleneck. No FFmpeg/Qt SDK dependency changes
in 2.3a.

## Proposed measurements and acceptance

- Cache hit: aim to schedule correct source image within one Preview/display
  cycle (roughly 16-33ms under suitable load). Measure request-to-paint-start
  and actual paint/presentation separately. No measured Windows baseline or
  new result yet.
- Cache miss: immediate request dispatch, then backend latency as measured;
  correctness and no persistent Loading. Rapid scrubs prioritize final time.
- Prepared transitions: aim to switch at the scheduled boundary within
  one frame; no visible Loading/Seeking or obvious audio break. Unprepared,
  invalid media and slow storage require truthful bounded fallback.
- Cache RAM bounded; avoid additional GPU readbacks/decoder-buffer retention.
  Verify steady playback and release on project/source changes.
- Verify trimmed/same-source clips, different files, upper/lower reveals,
  gaps/end, repeated seek to 0/boundaries, track visibility/edits, rapid
  request cancellation, existing effects, CPU fallback/Hybrid GPU and A/V.
  Reuse prior accepted evidence; test affected regressions only.

No absolute zero-delay, universal frame-accurate or gapless claim. Full
OPT-2 still requires remaining visual checks as warranted and end-to-end
CPU medium/veryfast/QSV, bounded transport, Cancel, validation and safe
saving criteria. OPT-3 stays planned after OPT-2 acceptance.

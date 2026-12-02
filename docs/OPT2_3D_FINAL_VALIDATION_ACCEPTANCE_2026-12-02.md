# OPT-2.3d Final Validation and scoped Preview/Export acceptance

Date: 2026-12-02 (Asia/Ho_Chi_Minh)
Accepted runtime: d1e8163577b8be8acd895c2cd413196ba757cfe3
Previous accepted runtime: 0dfcfb18f33de3f8c9486b19854c01c9a17a938f
Status: OPT-2.3 accepted; P1-P6 accepted with explicit Waveform Lines design reservation. Full OPT-2 closure pending Lines Bump follow-up.

## User acceptance

User reports D1/D2/D4/D5/D6 PASS on 0dfcfb1, then D3 gap-aware retests OK on d1e8163. User subsequently reports P1 through P6 PASS on d1e8163 and explicitly accepts the checks, except the Waveform Lines form ("Tôi nghiệm thu hết các mục nhé, nhưng dạng waveform Lines chưa chưa đồng ý"). User requests applying the bump algorithm from repository-root Waveform Lines Doc.md. Treat this as a narrowly scoped Lines appearance/algorithm change, not a failure of all accepted visual/transport/export paths. Do not mark OPT-2 fully closed or start OPT-3 until the remaining Lines design is accepted.

## D3 verified trace (341 lines, user-uploaded)

| Run | Scenario | Prepare ready ms | Switch ms | First live ms | Audio epoch |
|---:|---|---:|---:|---:|---:|
| 15 | 504ms gap, retained standby | 184 | 1 | 58 | 17 |
| 16 | 10322ms gap, started standby inside gap | 134 | 0 | 40 | 18 |
| 17 | Play starting inside gap | 159 | 1 | 41 | 19 |
| 18 | Gap closed by dragging clips adjoining | 230 | 1 | 43 | 20 |
| 19 | Clips dragged into overlap (user confirms) | 245 | 1 | 44 | 21 |

Three gap exits and two direct cuts promoted; all five fresh standby requests, zero corrections/recovery/detour, no rejected/fallback in excerpt. All promoted target/player/sourceMs38753, frame [38738700,38772067) covers target. Gap lookahead remaining 2974/2996/2984ms; run15 matched retention true, long gap run16 false at entry and prepared later. Gap exits cut-before -> cut-promoted 2/3/3ms (prior observed 456ms wait, different layouts, not physical presentation latency). 56 AV clock records, 51 sink-present, error0/deviceFailed=false. One epoch per run, no transport stop/drift reset, five intentional Pause stops. Three applied compensation pulses (runs15/16/18) returned to rate1, offsets 161000->75000us,136000->48000us,85000->84000us; conservative lead60033->-25134,35033->14133,51033->-17000us. Run16 pulse stopped by Pause. Runs17/19 armed without actual rate increase. Two paused post-edit seek Loading paint events resolved in71/90ms, not running-cut stalls. Scope is targeted partial runs ending in Pause, not five complete-project plays. User reports visual/audio smooth and approves final checklist; previous broader accepted evidence retained. No universal gapless or acoustic/physical display measurement claim.

## Final Preview/Export checklist

P1 Spectrum Shape & Geometry: PASS by user report, except explicit Lines design not accepted.
P2 Color/Glow/Visual Effects: PASS.
P3 Audio Response & Animation: PASS.
P4 Timeline Timing & A/V Synchronization: PASS.
P5 Export Encoder Compatibility: PASS (aggregate user confirmation CPU medium/veryfast/QSV checklist).
P6 Cancel, Validation & Safe Saving: PASS.

No new per-encoder profile logs, actual file measurements or pixel comparisons supplied; do not invent benchmark values. Earlier accepted OPT-1 and OPT-2 evidence remains. Windows user report, not assistant-run Qt build. Freeze d1e8163 as rollback before any Lines change. Preserve all non-Lines accepted behavior. See OPT2_WAVEFORM_LINES_BUMP.md and exact root specification. Only affected regressions require retesting; no repeated D1-D6 or all export benchmarks solely to record this acceptance.

# OPT-2.1a - lightweight HUD Windows results (2026-11-30)

Runtime: dc0d8b00ca25cd06aaa8a6a5e5ddeed74faab35d
Previous runtime: 2584cc13a3f755a89718da323a982545233d61d5
User-supplied Hybrid GPU Diagnostics after HUD optimization.
Status: favorable diagnostics; explicit visual/smoothness acceptance pending.

## Comparison (user snapshots)

| Metric | Loading fix b9c75a1 | Paint 2584cc1 | HUD dc0d8b0 |
|---|---:|---:|---:|
| Rolling paint FPS | 18.9 | 23.5 | 27.8 |
| Paint average (ms) | 12.262 | 9.537 | 8.376 |
| Paint maximum (ms) | 16.925 | 14.781 | 14.062 |
| GPU call CPU wall average (ms) | 0.607 | 0.680 | 0.655 |
| GPU scene prep average (ms) | 7.101 | 7.076 | 7.108 |
| Background rebuild average (ms) | 7.044 | 7.094 | 7.183 |
| QVideoFrame::toImage average (ms) | 16.202 | 16.712 | 18.005 |
| Callback processing average (ms) | 17.954 | 18.448 | 20.075 |

Rolling paint rate is +18.3% vs paint optimization and +47.1% vs the
Loading-fix baseline; average paint time is -12.2% and -31.7% respectively.
These are comparisons of separate user snapshots, not a controlled
benchmark, sustained unique/displayed video FPS, or isolated HUD timing.
Do not attribute the entire difference causally to the patches.
Previous CPU fallback observation on 2584cc1: 30.2 rolling paint FPS,
6.706ms mean paint. No new CPU-only report for dc0d8b0.

## Native and conversion evidence

Intel UHD Graphics 730 hardware D3D11, feature level 11.1, READY.
2391 successful GPU frames, 2359 native presents, errors 0.
Native DXGI Present average/P95/P99 0.2965/0.4566/0.7480ms.
Native combined CPU path average 0.325ms.
32 Qt GPU composite blit samples. Spectrum async queued/completed/pending
and queue-full counts zero. Last GPU path 2.19ms, readback 1.39ms,
copy+map wait 1.302ms. Current native status fallback/off with no error.
This may correspond to a paused/seek/transition paint; actual transport
state at snapshot is unknown. The large number of successful native
presents supports continued native operation, not a new failure.
3477 received and accepted, pacing skips 0, conversion failures 0.
NV12 1920x1080, NoHandle, two planes; source PTS interval 33.333ms,
no gaps >50ms, duplicates or non-monotonic intervals in measured samples.
Full on-demand Diagnostics (including D3D11 percentile sections) present.

## Measurement caveats

241.8s cumulative window contains callback/paint intervals above 54s;
14.38 accepted and 9.93 paint cumulative FPS include non-playing periods.
1233 current paint samples, 1203 background builds, 1202 native backing
blits, zero direct Qt paints; GPU calls 2391 and paintEvent lifetime
count 2401 have different reset scope. Coalesced updates 1140/3477
must not be directly compared with a short single-mode playback run as
a unique-frame drop rate. Source PTS suggests 30fps, but rolling paint
27.8 does not establish sustained unique video presentation at that rate.
No new user statement on perceived smoothness or correct paused frame
after this patch; the earlier Loading fix and largely successful
four-item functional checklist remain valid historical evidence.

## Next step

Do not make further performance changes solely to chase 30 paint FPS.
Preserve dc0d8b0 runtime and user's explicit instruction not to retry
NV12 conversion/downscale experiments. Ask only whether playback is now
satisfactorily smooth and the paused seek/Loading fix remains effective.
If user confirms, document OPT-2.1a acceptance and continue OPT-2.1b:
shared Spectrum Preview/Export timing, sampling, smoothing, per-clip
state and related consistency work. Do not alter accepted renderer,
decoder or export transport incidentally. No new ZIP/build or repeat
export/recording is needed for this documentation-only update.

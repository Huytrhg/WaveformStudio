# OPT-2 - Timeline overlap handoff and thin clip borders acceptance

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Accepted runtime: 0ff628ea3a7c865ef4063f949b25094d57429615
Earlier accepted runtime: 69c4a3f09f1718b5e5daa5bb9c1f4c5081613e45
Status: ACCEPTED by user for all seven final checklist items, with an explicitly
reported residual transient Loading at clip boundaries. Not gapless acceptance.

## User confirmation

"Tôi xác nhận nghiệm thu toàn bộ 7 bước, nhưng có thông tin bổ sung thêm, khi playhead chạy đến ranh giới giữa 2 clip thì bị hiện Loading... trong thoáng qua, tuy rất nhanh nhưng làm cho trải nghiệm không được mượt mà. Điều nữa tôi nghĩ là chức năng Snap mặc định luôn bật và ẩn nút Snap đi."

| Final checklist item | Result (user report) |
|---|---|
| Playhead automatically switches from upper clip end to lower clip, no persistent Loading | Pass; brief Loading remains |
| Correct video when the next upper clip starts | Pass |
| No obvious A/V offset during clip switch | Pass |
| Pause, Seek, Resume at boundaries work | Pass |
| Hybrid GPU and CPU fallback work | Pass |
| Thin left/right borders match top/bottom | Pass |
| Move, Trim and Snapping continue working | Pass |

Aggregate qualitative Windows user report. No measured transition latency,
frame-perfect switching, A/V offset, FPS, GPU counters or pixel differences.
Prior standalone gate/test evidence (40,158 checks optimized and ASan/UBSan)
remains historical; Qt/Windows runtime was not independently tested by assistant.
All runtime path/blob identities at HEAD 7accea1ab103403ff88f6f65e80cee9f28414ed6 match 0ff628ea3a7c865ef4063f949b25094d57429615;
the intervening commit changes only documentation.

## Accepted implementation and follow-up

Preserve half-open VideoPlan, strict paused image gate, bounded running
catch-up (250ms) and original-target retry (up to twice), 15s total timeout,
uniform 1px clip outline and unchanged trim hit areas. User confirms no
persistent Loading/manual intervention for tested transitions. Single
decoder source switches may still briefly load; this is the reported
remaining UX gap, not proof of gapless playback. No change to accepted
Spectrum/Glow, native presentation, NV12, exporter or project schema.

Freeze 0ff628e as latest accepted runtime; 69c4a3f remains the prior Filled
& Lines Glow checkpoint. No repeat of accepted seven-item checklist required
just to record acceptance. User requests smoother automatic clip transition
and Snap always on with the toolbar button hidden. Treat these as a separate
scoped follow-up, not acceptance of new runtime. Keep Shift temporary bypass
and exact numeric edits unless explicitly changed. Full OPT-2 remains open.

# WaveformStudio — Hồ sơ bàn giao dự án

Cập nhật: 02/12/2026. Đây là hồ sơ tiếp nối chính thức trên nhánh tài liệu cố định `docs/project-handover`. Khi mở chat mới, đọc hồ sơ này trước, đối chiếu commit runtime và nhánh được ghi nhận; không dùng nhánh tài liệu làm nền build hoặc thay thế nhánh runtime.

## 1. Quy trình làm việc bắt buộc
- Tiếp tục trên đúng commit/nhánh GitHub đã được kiểm chứng. Không dùng file nguồn cũ trong Project làm nền thay thế.
- Giữ nguyên các tính năng đã nghiệm thu; tránh thay đổi ngoài phạm vi; giữ reference/fallback khi cần.
- Triển khai trên nhánh riêng, ghi commit, cung cấp đúng commit runtime và hướng dẫn kiểm thử. Không tự merge main khi chưa nghiệm thu.
- Chỉ bàn giao các file nguồn thay đổi cần thiết để chạy chương trình, giữ tên và đường dẫn tương đối, để người dùng cập nhật và build trên máy. Không gửi toàn bộ repository; file test và tài liệu phát triển vẫn quản lý trên GitHub.
- Sau mỗi lượt triển khai, nhận kết quả hoặc nghiệm thu, cập nhật hồ sơ này trên GitHub: commit, nhánh, file runtime, thay đổi, test, số đo, blocker, trạng thái, bước tiếp theo. Giữ các quy trình đã thống nhất khác.
- Phân biệt đã viết test với đã chạy test PASS; không coi dự báo là kết quả đo thực tế.

## 2. Mốc mã nguồn và trạng thái
- Repository: https://github.com/Huytrhg/WaveformStudio
- OPT-2: đã nghiệm thu; playback/proxy/timeline giữ nguyên.
- Workspace Interaction Polish runtime `85ef2c5`: U1–U5 đã PASS.
- Baseline ổn định: `21fdc737949b5858b50c8af249cdece405c18217` — Timeline Selection & Ripple Delete T1–T4 đã PASS; nhánh `delivery/timeline-ripple-21fdc73`.
- OPT-3.1: `b59c3db0304312400e7db6594b683807705d1cd9`, nhánh `delivery/opt3.1-export-profile-b59c3db`. Đã đo và phân tích A/B/C, accounting PASS.
- OPT-3.2: nhánh `delivery/opt3.2-cpu-compositor-fastpath`; commit bàn giao runtime `38c95ede80a018a3b8aacb8486649b25a878c8cb`. Profile có dòng OPT-3.2, nhưng không in SHA runtime; chưa xác nhận SHA riêng trong log.
- Commit con: `0f384dc` (fast background/reuse), `76dc54c` (counters), `38c95ed` (test).
- Chưa merge main. Nhánh tài liệu tách riêng, cập nhật hồ sơ không thay đổi runtime.

## 3. File thay đổi OPT-3.2
Runtime cần bàn giao (so với OPT-3.1):
- `timelineexportframes.h`: Fast Path, canvas thuộc sở hữu compositor, sao chép từng hàng RGBA, tái sử dụng canvas khi không có output còn tham chiếu; không sửa decoder/held frame.
- `timelineexport.cpp`: báo cáo Fast background frames và Reference canvas frames.

Test, không yêu cầu người dùng chép để chạy ứng dụng:
- `tests/project/tst_timeline_export_frames.cpp`: fastBackgroundParityAndOwnership, so sánh đường tham chiếu, bảo vệ source/retained output, fallback và accounting. Chưa xác nhận chạy test thành công.

## 4. Điều kiện Fast Path
Opaque đã xác định, RGBA8888, đúng kích thước, DPR 1, video transform mặc định, không AudioZoom/AudioShake/ExposurePulse. Direct Path không hiệu ứng vẫn ưu tiên. Trường hợp khác giữ reference QPainter canvas. Spectrum/Bokeh/Rain Glass/Particles/Glow tiếp tục dùng renderer CPU hiện tại. Không zero-copy; vẫn sao chép vào canvas riêng. Không đổi decoder/encoder transport, FPS, quality hay thiết kế hiệu ứng.

## 5. Kết quả runtime A/B/C do người dùng gửi
Windows 11 25H2, x86_64, Qt 6.12.0. Nguồn AV1 1920x1080 yuv420p 30/1, đầu ra 1920x1080 30 FPS, quality 23, 855 frame = 28,5 s. A: Intel QSV Direct; B: Intel QSV + Spectrum; C: libx264 veryfast + Spectrum.

| Chỉ số | A OPT-3.1 → OPT-3.2 | B OPT-3.1 → OPT-3.2 | C OPT-3.1 → OPT-3.2 |
|---|---:|---:|---:|
| Total (s) | 25,55 → 25,82 | 70,20 → 30,29 | 70,31 → 31,93 |
| Overall FPS | 33,46 → 33,11 | 12,18 → 28,22 | 12,16 → 26,78 |
| Real-time | 1,12x → 1,10x | 0,41x → 0,94x | 0,41x → 0,89x |
| Frame input (ms/frame) | 18,071 → 18,342 | 17,553 → 18,183 | 17,357 → 18,721 |
| Compose (ms/frame) | 0,082 → 0,079 | 53,168 → 8,270 | 53,330 → 9,260 |
| Video draw (ms/frame) | không áp dụng | 44,053 → bỏ qua | 44,173 → bỏ qua |
| Canvas setup (ms/frame) | không áp dụng | 4,265 → 3,200 | 4,393 → 3,748 |
| Spectrum bars (ms/frame) | không áp dụng | 4,400 → 4,643 | 4,296 → 5,013 |
| Encoder send (ms/frame) | 10,951 → 11,021 | 6,678 → 6,825 | 6,602 → 7,058 |
| P95 frame upper (ms) | 44 → 44 | 101 → 51 | 98 → 54 |
| Output MP4 bytes | 4.152.606 → 4.152.606 | 5.489.018 → 5.061.951 | 4.550.714 → 4.334.511 |

- A: Direct 855, Fast 0, Reference 0. B/C: Direct 0, Fast 855, Reference 0.
- Cả 3: held 4, recovery 0, scheduled 855, raw frames 851, profile accounting PASS.
- Payload không đổi: decoder 7.058.534.400 byte, encoder 7.091.712.000 byte; tổng logic khoảng 14,15 GB, không phải RAM/GPU traffic.
- Giảm tổng thời gian B 56,85% (2,32x); C 54,59% (2,20x). Compose B giảm 84,45%, C giảm 82,64%.
- Mục tiêu <=40 s, <=10 ms compose, >=21,38 FPS, video draw <=5 ms (bỏ qua), accounting PASS: đạt B/C.
- Stage là worker wall time, có producer/consumer stalls; không suy ra trực tiếp CPU/GPU codec time, không cộng trùng stage lồng nhau.
- Chỉ một lượt đo mới mỗi trường hợp; không kết luận A regression từ +1,06% đơn lẻ.
- Output B/C giảm dung lượng lần lượt 7,78%/4,75%; A giống về số byte. Dung lượng không chứng minh chất lượng/pixel parity.

## 6. Nghiệm thu chức năng OPT-3.2 — đang chờ D–G
A/B/C hiệu năng PASS. Chưa nghiệm thu toàn bộ chức năng/chất lượng. Test tự động đã viết, chưa có báo cáo chạy. Không giả định PASS.
Dùng video 28,5 giây và Intel QSV, không cần cả hai encoder cho mỗi mục. D/E nên kết hợp Spectrum.
- D1: Scale; D2: Position X/Y; D3: Rotation. Kiểm tra hình ảnh sau Export. Bổ sung fade/wipe, khác tỷ lệ và gap nếu có thể để kiểm tra fallback.
- E1: Audio Zoom; E2: Audio Shake; E3: Exposure Pulse. Kiểm tra hiệu ứng đúng theo nhạc sau Export.
- F1: Hình ảnh, màu sắc, Spectrum/Glow, không bóng dư/nhấp nháy/held-frame accumulation; F2: âm thanh, âm lượng, không mất tiếng/đứt đoạn; F3: A/V và hiệu ứng đồng bộ đầu, giữa, cuối. Nếu có thể, chạy test pixel parity Fast/Reference trước encode.
- G1: Cancel trong lúc Export có hiệu ứng, ứng dụng không treo; G2: Export ngay sau Cancel, file đầu ra phát bình thường.
- D: một lượt Scale khác 100% xuyên suốt cả 855 frame, gửi dòng `OPT-3.2 | Fast background frames: ... / ... | Reference canvas frames: ...`. Kỳ vọng Fast 0/855, Reference 855 nếu toàn bộ frame đều biến đổi.
- Người dùng chỉ cần trả kết quả PASS/FAIL theo từng mục và dòng profile Fallback; nếu FAIL, bổ sung ảnh, mô tả, log liên quan. Không cần gửi MP4/video quay màn hình hay toàn bộ profile nếu mọi thứ bình thường.

Mẫu:
```text
Kết quả nghiệm thu OPT-3.2
Runtime: 38c95ed
D1 Scale: PASS / FAIL
D2 Position: PASS / FAIL
D3 Rotation: PASS / FAIL
E1 Audio Zoom: PASS / FAIL
E2 Audio Shake: PASS / FAIL
E3 Exposure Pulse: PASS / FAIL
F1 Chất lượng hình ảnh và hiệu ứng: PASS / FAIL
F2 Chất lượng âm thanh: PASS / FAIL
F3 A/V Sync: PASS / FAIL
G1 Cancel: PASS / FAIL
G2 Export lại sau Cancel: PASS / FAIL
Profile Fallback:
Ghi chú:
```

## 7. Bước tiếp theo
Sau khi nghiệm thu chức năng/chất lượng OPT-3.2, đề xuất OPT-3.3 — Decoder & Frame Transport Optimization, lấy commit OPT-3.2 đã nghiệm thu làm nền. Frame input chiếm khoảng 52% (B), 51% (C) tổng thời gian mỗi frame. Kiểm tra raw-frame read/assembly và bounded loopback TCP 256 KiB, phân biệt codec với transport/wait; chưa đổi pixel format/codec/hardware decode nếu chưa đo. Mục tiêu đề xuất: vượt real-time 30 FPS với B/C cùng benchmark, bảo toàn timing/frame count, chất lượng và fallback.
Tiếp theo (đề xuất): OPT-3.4 Encoder Pipeline; OPT-3.5 GPU Export Compositor nếu cần; OPT-3.6 Export Regression & Final Acceptance.

## 8. Tiếp nhận khi mở chat mới
Đọc hồ sơ tại https://github.com/Huytrhg/WaveformStudio/blob/docs/project-handover/HANDOVER.md và đối chiếu nhánh/commit runtime. Đã PASS benchmark hiệu năng A/B/C OPT-3.2, đang chờ D–G và kiểm tra parity trước khi chốt nghiệm thu. Giữ quy trình chỉ bàn giao file runtime thay đổi, cập nhật hồ sơ GitHub sau mỗi bước, không bắt đầu sửa OPT-3.3 trên baseline cũ hoặc nhánh chưa xác minh.

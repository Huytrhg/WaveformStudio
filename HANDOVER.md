# WaveformStudio — Hồ sơ bàn giao dự án

Cập nhật: 02/12/2026. OPT-3.2 đã nghiệm thu runtime; OPT-3.3a đã triển khai ứng viên kiểm thử, chưa nghiệm thu. Đây là hồ sơ tiếp nối chính thức trên nhánh tài liệu cố định `docs/project-handover`. Khi mở chat mới, đọc hồ sơ này trước, đối chiếu commit runtime và nhánh được ghi nhận; không dùng nhánh tài liệu làm nền build hoặc thay thế nhánh runtime.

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
- Baseline lịch sử trước OPT-3: `21fdc737949b5858b50c8af249cdece405c18217` — Timeline Selection & Ripple Delete T1–T4 đã PASS; nhánh `delivery/timeline-ripple-21fdc73`.
- OPT-3.1: `b59c3db0304312400e7db6594b683807705d1cd9`, nhánh `delivery/opt3.1-export-profile-b59c3db`. Đã đo và phân tích A/B/C, accounting PASS.
- OPT-3.2: ACCEPTED/PASS về hiệu năng và chức năng runtime theo kết quả người dùng ngày 02/12/2026. Nhánh `delivery/opt3.2-cpu-compositor-fastpath`; commit bàn giao `38c95ede80a018a3b8aacb8486649b25a878c8cb` là baseline nghiệm thu mới cho OPT-3.3. Profile có dòng OPT-3.2 nhưng không in SHA riêng, do đó SHA runtime dựa trên bản bàn giao; chưa có xác minh SHA độc lập từ log.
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

## 6. Nghiệm thu chức năng OPT-3.2 — ACCEPTED/PASS (02/12/2026)

A/B/C hiệu năng PASS theo mục 5. Người dùng xác nhận toàn bộ D–G PASS trong lượt kiểm thử tiếp theo:

| Hạng mục | Kết quả runtime |
|---|---|
| A — Intel QSV Direct | PASS |
| B — Intel QSV + Spectrum | PASS |
| C — CPU H.264 + Spectrum | PASS |
| D1 — Scale | PASS |
| D2 — Position | PASS |
| D3 — Rotation | PASS |
| E1 — Audio Zoom | PASS |
| E2 — Audio Shake | PASS |
| E3 — Exposure Pulse | PASS |
| F1 — Chất lượng hình ảnh và hiệu ứng | PASS |
| F2 — Chất lượng âm thanh | PASS |
| F3 — A/V Sync | PASS |
| G1 — Cancel | PASS |
| G2 — Export lại sau Cancel | PASS |
| Profile Fallback | PASS |
| Profile accounting A/B/C | PASS |

Profile Fallback người dùng gửi nguyên văn:
```text
OPT-3.2 | Fast background frames: 0 / 855 | Reference canvas frames: 855
```

Kết quả đúng kỳ vọng cho lượt kiểm tra fallback toàn bộ frame. B/C trước đó xác nhận Fast background 855/855, Reference 0; A xác nhận Direct 855/855. Không có lỗi runtime được báo cáo trong các mục nghiệm thu trên. Chốt nghiệm thu OPT-3.2 về hiệu năng và chức năng thực tế, giữ nguyên baseline `38c95ed`.

Giới hạn bằng chứng: kết quả pixel parity tự động Fast/Reference đã có test nhưng chưa có báo cáo chạy; không khẳng định bit-exact hay toàn bộ test tự động PASS. Dung lượng đầu ra khác nhau không chứng minh sai khác chất lượng. Không có xác nhận riêng cho các trường hợp mở rộng fade/wipe, tỷ lệ khác và gap trong lượt kiểm thử này; giữ test hồi quy khi triển khai tiếp.

## 7. OPT-3.3 — Decoder & Frame Transport Optimization

Người dùng đồng ý bắt đầu OPT-3.3 sau nghiệm thu OPT-3.2. Baseline nghiệm thu giữ nguyên `38c95ede80a018a3b8aacb8486649b25a878c8cb`. Vòng đầu OPT-3.3a ưu tiên transport CPU, chưa chạy song song, chưa đổi codec/format hoặc phần cứng.

### 7.1. Ứng viên bàn giao
- Nhánh: `delivery/opt3.3-frame-transport`.
- Commit bàn giao: `50c6db8c5b0f4d81e21f1730217873de918e8a9f`; compare với baseline xác nhận 3 commit mới, không behind, chỉ 3 file thay đổi.
- `bc60f41`: tăng Qt socket buffer có giới hạn từ 256 KiB lên 2 MiB; service QProcess mỗi frame, định kỳ 10 ms khi nhận dữ liệu, và khi wait không ready; check cancel mỗi vòng; API readFrameInto.
- `6bd04fa`: hai buffer lastGoodFrame/receiveScratch, swap chỉ khi nhận đủ frame; giữ last-good khi EOF hoặc partial frame; QImage đọc từ lastGoodFrame đến khi encoder.send hoàn tất; đếm fresh/reused complete frames. Giữ Direct/Fast/Reference compositor, frame schedule, held/tail recovery, codec và encoder.
- `50c6db8`: test transport tái sử dụng, shared storage, clean EOF/partial EOF last-good; FFmpeg small/large dùng API mới; test cũ giữ lại.
- Chỉ gửi 2 file runtime để cập nhật: [timelineexportprocess.h](https://github.com/Huytrhg/WaveformStudio/blob/50c6db8c5b0f4d81e21f1730217873de918e8a9f/timelineexportprocess.h), [timelineexport.cpp](https://github.com/Huytrhg/WaveformStudio/blob/50c6db8c5b0f4d81e21f1730217873de918e8a9f/timelineexport.cpp). File `tests/exportio/test_export_process.cpp` lưu GitHub, không cần chép để build runtime thông thường.
- Không merge main. Không yêu cầu tải toàn bộ repository. Chưa build/chạy test ở môi trường trợ lý (không có Qt6 dev; không truy cập được GitHub qua git trong container). Đã đối chiếu code và diff bằng kết nối GitHub; chưa khẳng định build/test PASS.

### 7.2. Cơ sở và mục tiêu đo
OPT-3.2 B/C: khoảng 110 nghìn socket read/wait cho 851 raw frame; frame input 18,183/18,721 ms, tổng 30,29/31,93 s. Chi phí gồm decoder và producer/consumer stall, không phải riêng codec CPU. Việc tăng buffer/throttle child polling chưa bảo đảm số lần đọc socket giảm; cần profile thực tế. Hai receive buffer full HD khoảng 15,82 MiB tổng cộng; giới hạn Qt socket buffer 2 MiB, chưa bao gồm OS/process/canvas.
Mục tiêu cả OPT-3.3: B frame-input <=13 ms; B <=27 s; C <=28 s; B/C >1x real-time; A không regression đáng kể. Vòng 3.3a là một bước đo, chưa khẳng định đạt mục tiêu.

### 7.3. Kiểm thử người dùng — đang chờ
- Build trên nền OPT-3.2 đã nghiệm thu; chỉ thay 2 file runtime.
- A/B/C: chạy lại đúng project/nguồn AV1 855 frame, 1920x1080 @30, quality 23; A QSV Direct, B QSV Spectrum, C libx264 veryfast Spectrum; gửi toàn bộ 3 profile để đo.
- Profile phải ghi `Decoder transport: bounded loopback TCP (2 MiB Qt read buffer)` và dòng `OPT-3.3a | Receive buffers: fresh complete frames ... | reused complete frames ... | child poll interval 10 ms`.
- Với 1 segment và 851 raw frames, kỳ vọng fresh complete frames 2, reused 849 (tổng bằng raw frames 851; không đếm EOF/partial attempt). Direct A 855, Fast B/C 855, Held 4, Recovery 0, raw bytes/encoder bytes giữ nguyên và accounting PASS.
- Đối chiếu frame-input, decoder-read, decoder-read-wait/calls, decoder-socket-read/calls, frame P95, total; không cộng trùng stage lồng nhau.
- D: Export timeline nhiều clip/trim, khác kích thước hoặc gap; kiểm tra thứ tự, đủ frame, held frame không bóng dư. E: video biến đổi (Reference fallback) và hiệu ứng; F: hình ảnh/âm thanh/A-V sync; G: Cancel khi Export và Export lại. Chỉ cần PASS/FAIL, nếu FAIL gửi log/ảnh; không yêu cầu file MP4 khi bình thường.
- Test tự động ở GitHub: basic transport, FFmpeg byte parity small, >4 GiB stress (large), partial EOF, process error, timeout, cancel. Chưa xác nhận chạy.

### 7.4. Bước tiếp theo
Chờ profile A/B/C và kiểm thử chức năng ứng viên OPT-3.3a. Nếu đạt, nghiệm thu hoặc cân nhắc bước tiếp theo dựa trên số liệu; nếu chưa đạt, phân tích transport/codec, xem xét bounded prefetch song song với compose/encode sau khi đánh giá dữ liệu và rủi ro cancellation/tail recovery. Không đổi encoder, pixel format hoặc hardware decode trong vòng a.
Tiếp theo (đề xuất): OPT-3.4 Encoder Pipeline; OPT-3.5 GPU Export Compositor nếu cần; OPT-3.6 Export Regression & Final Acceptance.

## 8. Tiếp nhận khi mở chat mới
Đọc hồ sơ tại https://github.com/Huytrhg/WaveformStudio/blob/docs/project-handover/HANDOVER.md và đối chiếu nhánh/commit runtime. OPT-3.2 ACCEPTED/PASS: A/B/C, D1–D3, E1–E3, F1–F3, G1–G2, fallback và accounting đã PASS qua kiểm tra runtime; test pixel parity tự động chưa có kết quả xác nhận riêng. Baseline nghiệm thu `38c95ed`; ứng viên OPT-3.3a `50c6db8` trên nhánh `delivery/opt3.3-frame-transport` đang chờ build/profile A/B/C và D–G. Đọc mục 7 trước khi tiếp tục, không coi ứng viên là đã nghiệm thu. Giữ quy trình chỉ bàn giao file runtime thay đổi, cập nhật hồ sơ GitHub sau mỗi bước, không bắt đầu sửa OPT-3.3 trên baseline cũ hoặc nhánh chưa xác minh.

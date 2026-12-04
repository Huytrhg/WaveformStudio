# WaveformStudio — Hồ sơ bàn giao dự án

Cập nhật: 04/12/2026. **OPT-3 FINAL ACCEPTED/PASS — baseline nghiệm thu hiện tại `ce50d59f1572edc5d335e9274696955f84a2885c` trên `delivery/opt3-final`.** Người dùng đồng ý bắt đầu OPT-4 — Long Project Optimization. OPT-4.1 đã rà soát nguồn và bàn giao ứng viên đo tài nguyên `fa11663` trên `delivery/opt4.1-resource-profiling`: Help → Long Project Profiling (5 s), mặc định tắt, log WFS-OPT4.1. Đã nhận Build PASS và log OPT-4.1.txt (433 mẫu trong 35m56s), profiling PASS về thu thập dữ liệu. L1 phát/seek video dài bình thường, L2 có 3 nguồn proxy unavailable, L3 giữ frame cũ khi New Project và giữ Source PCM; zoom tối thiểu 12px/s và không follow playhead. Người dùng đồng ý bắt đầu OPT-4.2a — Project Resource Lifecycle & Preview Reset. Đã bàn giao ứng viên `b7f127c` từ `fa11663`, nhánh `delivery/opt4.2a-project-lifecycle`; 6 file runtime, reset Preview bằng player/sink mới, Source PCM/ready/capacity và inactive plan, generation guards; marker WFS-OPT4.2a project-reset và thêm preview snapshot. **OPT-4.2a ACCEPTED/PASS tại b7f127c trong phạm vi kiểm thử đã thống nhất:** người dùng báo R1–R5 PASS; R5 QSV Bars 25,35s, accounting PASS; log bổ sung 20 mẫu/95s, 2 marker reset hợp lệ, Source PCM/capacity/Preview về 0 và 14 mẫu project rỗng liên tiếp không tái xuất hiện dữ liệu cũ. Private Commit 327,41→131,66MiB, Working Set 412,48→179,19MiB. Ghi nhận 2 cảnh báo QIODevice khi mở project, chưa xác định nguồn, không thấy lỗi chức năng; 3 proxy unsupported cũ vẫn tồn tại. Chốt b7f127c làm nền phát triển cho OPT-4.2b. Người dùng đã đồng ý bắt đầu OPT-4.2b — Proxy Compatibility & Idle Preparation; đã bàn giao vòng 4.2b.1 diagnostic tại `321a846`, nhánh `delivery/opt4.2b-proxy-diagnostics`, 8-file overlay. Tách lý do metadata, allowlist evidence, jobId/cancel reason/age, idle-state transition và trạng thái queue. Giữ nguyên eligibility/PTS/encode/index/budget/scheduler permissions; test C++ Proxy Job Policy PASS 174661 checks, Qt metadata fixture chưa chạy. Chờ Windows build và log ba source ID lỗi, chưa sửa tương thích hoặc scheduling policy (4.2b.2). Baseline Final ổn định toàn giai đoạn vẫn ce50d59; xem mục 17.6 và 18. Fit/Follow thuộc OPT-4.3a. Xem mục 17. OPT-3.3 ACCEPTED/PASS tại vòng 3.3a; baseline lịch sử `50c6db8`. OPT-3.4a đã đo A/B/C: accounting PASS nhưng không đạt mục tiêu tốc độ; không nghiệm thu tối ưu. Baseline vẫn 50c6db8; OPT-3.4b đã đo A/B/C, accounting PASS nhưng tốc độ thấp hơn cả 3.3a và 3.4a. Không nghiệm thu hai ứng viên OPT-3.4; đề xuất dừng thử nghiệm encoder queue. Người dùng đã gửi đủ A/B/C sau cập nhật driver trên đường xử lý OPT-3.3a; A/B QSV ổn định trong mẫu đo, C chậm hơn 8,14%, accounting PASS cả ba. Người dùng xác nhận 4/4 kiểm tra driver/Preview/Playback/QSV PASS; giữ driver 32.0.101.7092. OPT-3.5a đã hoàn thành rà soát tĩnh. Người dùng đồng ý OPT-3.5b; đã đo ứng viên GPU Bars opt-in `4a27882`: GPU UHD 730 thực sự render 855/855 frame ở B2/C2, accounting PASS, nhưng GPU compose chậm hơn CPU và không đạt mục tiêu end-to-end. Không nghiệm thu GPU prototype. Người dùng đồng ý OPT-3.5c; đã bàn giao ứng viên phân tích CPU Canvas/pixel format `915e218`, giữ đường RGBA production, test profiler C++ PASS 30.014 checks. Đã nhận 3 profile runtime: B1 và profile ghi C1 đều QSV OFF, B2 QSV ON; accounting PASS, 4 format pixel-exact trên 8 mẫu. Row copy chiếm >96% Canvas; không format nào đạt ngưỡng tiết kiệm 2 ms/frame. Đã nhận bổ sung C libx264 Analysis ON (29,15 s, không dùng làm mốc OFF), xác nhận 4 format pixel-exact trên 8 mẫu. Người dùng đồng ý OPT-3.5d; ứng viên `9ec8d0f` opt-in contiguous canvas copy đã đo đủ B1/C1/B2/C2 Analysis OFF: copy giảm 18,69%/15,72%, Total giảm 2,75%/2,90% ở QSV/libx264; accounting PASS, chưa đạt mục tiêu khoảng 2 ms/frame. Đã nhận 8 lượt bổ sung, đủ 12 profile (3 mỗi cấu hình): median QSV row/contiguous 25,50/24,77 s (-2,86%), libx264 26,37/25,09 s (-4,85%); canvas-copy giảm 1,102/1,209 ms/frame (19,55%/21,88%), accounting PASS 12/12. Lợi ích nhất quán trong mẫu đo nhưng chưa đạt ngưỡng 2 ms/frame. Người dùng đồng ý giữ ứng viên 9ec8d0f với mức lợi ích thấp hơn mục tiêu và bắt đầu OPT-3.6 final regression. Không cần đo lại B/C. Đã nhận profile A QSV Direct: 21,74 s, 39,33 FPS, 855/855 direct, không Canvas Copy, ba accounting PASS; A PASS về routing/accounting và không suy giảm đáng kể thời gian trong lượt đo. Người dùng xác nhận 11/11 D–H PASS trên runtime 9ec8d0f; tổng A–H 14/14 PASS theo checklist runtime. Hoàn thành kiểm tra hồi quy ứng viên opt-in. Qt test tự động/padded stride chưa có kết quả xác nhận riêng. Người dùng đồng ý triển khai OPT-3 Final; đã đóng gói commit `ce50d59` trên `delivery/opt3-final`, contiguous mặc định, giữ override 0 và analysis off. Chỉ thay timelineexport.cpp; kiểm tra diff PASS, chạy lại profiler C++ PASS 30016 checks. Đã nhận A/B/C Final 21,80/24,79/25,74 s; marker default/contiguous default, Analysis OFF và cả ba accounting PASS ở mỗi profile, Direct/Contiguous routing đúng. Chốt baseline OPT-3 Final `ce50d59` theo quy trình đã thống nhất; hoàn thành OPT-3. Không merge main. Override R và Qt tests tự động chưa có kết quả chạy riêng, chất lượng D–H đã PASS trên bản nền 9ec8d0f; xem mục 15.3–15.4. Đây là hồ sơ tiếp nối chính thức trên nhánh tài liệu cố định `docs/project-handover`. Khi mở chat mới, đọc hồ sơ này trước, đối chiếu commit runtime và nhánh được ghi nhận; không dùng nhánh tài liệu làm nền build hoặc thay thế nhánh runtime.

## 1. Quy trình làm việc bắt buộc
- Tiếp tục trên đúng commit/nhánh GitHub đã được kiểm chứng. Không dùng file nguồn cũ trong Project làm nền thay thế.
- Giữ nguyên các tính năng đã nghiệm thu; tránh thay đổi ngoài phạm vi; giữ reference/fallback khi cần.
- Triển khai trên nhánh riêng, ghi commit, cung cấp đúng commit runtime và hướng dẫn kiểm thử. Không tự merge main khi chưa nghiệm thu.
- Chỉ bàn giao các file nguồn thay đổi cần thiết để chạy chương trình, giữ tên và đường dẫn tương đối, để người dùng cập nhật và build trên máy. Không gửi toàn bộ repository; file test và tài liệu phát triển vẫn quản lý trên GitHub.
- Sau mỗi lượt triển khai, nhận kết quả hoặc nghiệm thu, cập nhật hồ sơ này trên GitHub: commit, nhánh, file runtime, thay đổi, test, số đo, blocker, trạng thái, bước tiếp theo. Giữ các quy trình đã thống nhất khác.
- Phân biệt đã viết test với đã chạy test PASS; không coi dự báo là kết quả đo thực tế.

## 2. Mốc mã nguồn và trạng thái
- Repository: https://github.com/Huytrhg/WaveformStudio
- **Baseline hiện tại (ưu tiên cao nhất cho công việc tiếp theo): OPT-3 Final ACCEPTED/PASS, `ce50d59f1572edc5d335e9274696955f84a2885c`, nhánh `delivery/opt3-final`.** Runtime regression 14/14 tại 9ec8d0f và Final smoke A/B/C PASS về routing/accounting/hiệu năng; chưa merge main. Các baseline/mục chờ ở phần lịch sử phía dưới chỉ mô tả trạng thái tại thời điểm tương ứng. Chi tiết và giới hạn nghiệm thu xem mục 15.3–15.4.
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

Người dùng đồng ý bắt đầu OPT-3.3 sau nghiệm thu OPT-3.2. Baseline đầu vào OPT-3.3 là `38c95ede80a018a3b8aacb8486649b25a878c8cb`; baseline nghiệm thu đầu ra là `50c6db8c5b0f4d81e21f1730217873de918e8a9f`. Vòng đầu OPT-3.3a ưu tiên transport CPU, chưa chạy song song, chưa đổi codec/format hoặc phần cứng.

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
Mục tiêu cả OPT-3.3: B frame-input <=13 ms; B <=27 s; C <=28 s; B/C >1x real-time; A không regression đáng kể. Vòng 3.3a đã đạt tất cả mục tiêu định lượng trên bộ benchmark A/B/C do người dùng gửi ngày 03/12/2026; D–G cũng đã PASS (mục 7.4).

### 7.3. Benchmark runtime OPT-3.3a — PASS (03/12/2026)

Người dùng gửi ba profile của ứng viên bàn giao `50c6db8` (profile xác nhận dòng OPT-3.3a, không in SHA độc lập). Cùng cấu hình báo cáo: AV1 yuv420p 1920x1080 @30/1, xuất 1920x1080 @30 FPS, quality 23, 855 frame/28,5 s, Qt 6.12.0. Lưu ý OS trong profile mới là Windows 11 Version 26H2, còn baseline OPT-3.2 báo 25H2. Do điều kiện môi trường không hoàn toàn đồng nhất và chỉ một lượt đo mỗi trường hợp, không quy toàn bộ cải thiện cho riêng mã nguồn; nếu cần cô lập hiệu quả, đo lại cả hai commit trên cùng môi trường (nhiều lượt, median).

| Chỉ số | A OPT-3.2 → 3.3a | B OPT-3.2 → 3.3a | C OPT-3.2 → 3.3a |
|---|---:|---:|---:|
| Total (s) | 25,82 → 21,92 | 30,29 → 25,80 | 31,93 → 25,68 |
| Giảm total | 15,10% | 14,82% | 19,57% |
| Overall FPS | 33,11 → 39,00 | 28,22 → 33,13 | 26,78 → 33,29 |
| Real-time | 1,10x → 1,30x | 0,94x → 1,10x | 0,89x → 1,11x |
| Frame input (ms/frame) | 18,342 → 10,672 | 18,183 → 8,406 | 18,721 → 8,804 |
| Frame input self (total ms) | 3.534,671 → 49,002 | 3.678,098 → 30,341 | 3.462,592 → 27,276 |
| Decoder-read (ms/call) | 14,258 → 10,652 | 13,930 → 8,400 | 14,723 → 8,803 |
| Decoder-read self (total ms) | 4.728,478 → 471,925 | 4.336,113 → 342,216 | 4.726,614 → 399,770 |
| Decoder-read-wait calls | 114.006 → 159.741 | 109.884 → 162.620 | 111.208 → 160.662 |
| Decoder-read-wait total (ms) | 6.143,275 → 6.810,694 | 6.367,430 → 5.363,323 | 6.777,132 → 5.555,126 |
| Decoder-socket-read calls | 114.010 → 159.740 | 109.884 → 162.619 | 111.217 → 160.662 |
| Decoder-socket-read total (ms) | 1.226,789 → 1.745,118 | 1.121,576 → 1.410,012 | 997,434 → 1.503,039 |
| Compose (ms/frame) | 0,079 → 0,038 | 8,270 → 12,031 | 9,260 → 11,473 |
| Canvas setup (ms/frame) | không áp dụng | 3,200 → 6,510 | 3,748 → 5,633 |
| Spectrum bars (ms/frame) | không áp dụng | 4,643 → 4,752 | 5,013 → 5,107 |
| Encoder send (ms/frame) | 11,021 → 14,174 | 6,825 → 8,038 | 7,058 → 7,984 |
| Frame mean (ms) | 29,611 → 24,983 | 34,926 → 29,647 | 36,793 → 29,486 |
| P95 frame upper (ms) | 44 → 30 | 51 → 35 | 54 → 36 |
| Output MP4 bytes | 4.152.606 → 4.152.606 | 5.061.951 → 5.061.951 | 4.334.511 → 4.334.511 |

- Cả A/B/C: bounded TCP Qt read buffer 2 MiB, child poll 10 ms; fresh complete frames 2, reused 849 (99,76% trên 851 raw frames); held 4, regular decoder starts 1, recovery 0, scheduled/video frames 855, gap 0, decoder logical bytes 7.058.534.400, encoder bytes 7.091.712.000; accounting PASS.
- A Direct 855/855, Fast 0, Reference 0; B/C Direct 0, Fast 855/855, Reference 0. Các bộ đếm đúng kỳ vọng; dung lượng MP4 giữ nguyên từng trường hợp nhưng không chứng minh bit-exact.
- Tất cả mục tiêu định lượng OPT-3.3 đạt: B <=27 s, C <=28 s, B frame-input <=13 ms, B/C >1x real-time, A nhanh hơn. Frame input giảm 41,82%/53,77%/52,97% A/B/C.
- Số lần đọc socket tăng 40–48%, không giảm. Cải thiện lớn nằm ở frame-input self và decoder-read self; phù hợp với reuse và giảm polling, không chứng minh riêng đóng góp của từng thay đổi. Wait/copy tăng hoặc giảm tùy đường xử lý; đây là worker wall time, không phải codec CPU/GPU time.
- Compose B tăng 45,48%, C tăng 23,90%, chủ yếu canvas-setup; encoder-send tăng cả ba. Không thay đổi compositor/encoder ở 3.3a; có thể do tranh chấp tài nguyên/cách pipeline chờ hoặc môi trường, chưa xác định nguyên nhân. B hiện compose 12,031 ms/frame là stage lớn nhất; A encoder-send 14,174 ms/frame lớn nhất. C compose 11,473 ms/frame lớn nhất. Giữ theo dõi trước khi tối ưu thêm.
- Kết quả A/B/C cho thấy ứng dụng đã chạy Export thành công; sau đó D–G đều PASS theo báo cáo người dùng. Chưa có báo cáo chạy bộ test tự động. Baseline nghiệm thu mới `50c6db8`.

### 7.4. Kiểm thử chức năng — ACCEPTED/PASS (03/12/2026)

Người dùng báo cáo nguyên văn:
- D1 — Nhiều clip và Trim: PASS
- D2 — Khoảng trống timeline: PASS
- D3 — Trim cuối clip và held frame: PASS
- E — Video Transform và hiệu ứng: PASS
- F1 — Chất lượng hình ảnh và hiệu ứng: PASS
- F2 — Âm thanh và A/V Sync: PASS
- G1 — Cancel: PASS
- G2 — Export lại sau Cancel: PASS

Cùng benchmark A/B/C và accounting ở mục 7.3, tất cả tiêu chí nghiệm thu runtime OPT-3.3 đã đạt ở vòng 3.3a. Chốt baseline `50c6db8c5b0f4d81e21f1730217873de918e8a9f` trên `delivery/opt3.3-frame-transport`; không triển khai thêm 3.3b khi chưa có nhu cầu thực tế. Chưa có kết quả chạy test tự động riêng (basic transport, FFmpeg byte parity, >4 GiB stress, partial EOF, process error, timeout, cancel). Không suy diễn PASS các trường hợp ngoài phạm vi báo cáo. Không thay đổi runtime trong lượt nghiệm thu.

### 7.5. Bước tiếp theo
OPT-3.3 đã nghiệm thu; người dùng đã đồng ý triển khai OPT-3.4 — Encoder Pipeline Optimization. Xem mục 8 về ứng viên 3.4a. Ưu tiên rà soát encoder-send/encoder-write, ownership bộ đệm, backpressure và drain/cancel; không giả định wall time là thời gian codec. Baseline A/B/C: 21,92/25,80/25,68 s, encoder-send 14,174/8,038/7,984 ms/frame. Cần giữ nguyên codec/preset/quality/FPS, Direct/Fast/Reference, frame order/count/held, audio sync, kiểm tra lỗi và giới hạn bộ nhớ; đo lại A/B/C trên cùng môi trường, D–G. Nếu thử pipeline song song, giữ queue hữu hạn, thứ tự và lifetime, không làm mất lỗi hay deadlock; chỉ thực hiện khi có bằng chứng lợi ích. Theo dõi compose/canvas-setup tăng ở B/C; chưa xác định nguyên nhân. Không cần 3.3b/bounded decoder prefetch lúc này.
Tiếp theo (đề xuất): OPT-3.4 Encoder Pipeline; OPT-3.5 GPU Export Compositor nếu cần; OPT-3.6 Export Regression & Final Acceptance.

## 8. OPT-3.4 — Encoder Pipeline Optimization

Người dùng đã đồng ý triển khai. Baseline nghiệm thu `50c6db8c5b0f4d81e21f1730217873de918e8a9f`. Vòng 3.4a thử bounded QProcess pending queue, chưa thêm luồng encoder riêng hoặc đổi transport stdin, codec, preset, quality, màu sắc/FPS. Không merge main.

### 8.1. Ứng viên bàn giao
- Nhánh `delivery/opt3.4-encoder-pipeline`.
- Commit bàn giao `41539b639ed621fafaac2d76fa2d46e206126e3c`.
- `a3ce43c`: configureEncoderQueue; giới hạn pending tối đa 2 raw frame, trần 64 MiB; đợi đủ chỗ trước khi write; poll 0 ms sau write khi pending; giữ chế độ đồng bộ drain từng frame; ghi peak, số frame/byte, pending return, pending cuối; check lỗi ghi bền vững, Cancel, idle timeout 60 s; flush rõ ràng trước đóng stdin.
- `dc2298f`: bật bounded mặc định khi Export, env `WFS_EXPORT_ENCODER_SYNC=1` chọn synchronous reference; profile/counters riêng, explicit drain trong EncoderDrain, giữ verifier và QSaveFile. QProcess copy dữ liệu vào storage của Qt trước khi send trả về; không giữ QImage view decoder qua lần reuse tiếp.
- `9f8d8a7`, `41539b6`: test consumer fixture đọc đúng byte FIFO, sửa dữ liệu source sau send, giới hạn pending, reference, child failure, Cancel khi queue đầy/drain; dùng 8 MiB frame trong fixture stall để ép pending. Các test đã viết, chưa chạy.
- Chỉ bàn giao 2 file runtime tại root: [timelineexportprocess.h](https://github.com/Huytrhg/WaveformStudio/blob/41539b639ed621fafaac2d76fa2d46e206126e3c/timelineexportprocess.h), [timelineexport.cpp](https://github.com/Huytrhg/WaveformStudio/blob/41539b639ed621fafaac2d76fa2d46e206126e3c/timelineexport.cpp). File `tests/exportio/test_export_process.cpp` chỉ lưu GitHub, không yêu cầu người dùng chép để build runtime.
- Môi trường trợ lý không có Qt6 development (đã kiểm tra qmake/pkg-config), chưa build hoặc chạy test C++/Qt; không khẳng định test PASS. Đã kiểm tra code/diff trên GitHub.

### 8.2. Cơ sở và mục tiêu
OPT-3.3a encoder-send A/B/C 14,174/8,038/7,984 ms/frame, encoder-write 13,210/7,599/7,794 ms; total 21,92/25,80/25,68 s. Encoder write có thể bao gồm chi phí copy/Qt pipe, không phải thời gian codec riêng. Trước đây send drain toàn bộ frame rồi mới compose frame tiếp theo. Bounded queue có thể cho phép overlap nhưng không bảo đảm OS/Qt thực thi song song; phải đo. Qt pending byte cap là giới hạn logic, không phải giới hạn toàn bộ RAM/process/OS pipe. Full HD RGBA 8.294.400 byte/frame, limit 16.588.800 byte; 4K RGBA 33.177.600 byte/frame, limit 66.355.200 byte; không thêm app frame queue. Qt QProcess docs: https://doc.qt.io/qt-6/qprocess.html và QIODevice https://doc.qt.io/qt-6/qiodevice.html.
Mục tiêu toàn OPT-3.4: A <=19 s, B/C <=23 s, B/C >=37 FPS và khoảng >=1,24x real-time, accounting PASS, không suy giảm chất lượng/chức năng. Vòng 3.4a đã có số đo: không đạt mục tiêu thời gian/tốc độ, xem mục 8.3.

### 8.3. Benchmark runtime OPT-3.4a — không đạt mục tiêu tốc độ (03/12/2026)

Người dùng gửi đủ profile A/B/C: Win 11 26H2 x86_64, Qt 6.12.0, AV1 1920x1080 @30/1, đầu ra Full HD 30 FPS quality 23, 855 frame/28,5 s. Cùng phiên bản OS/Qt được báo cáo như 3.3a. Profile có marker OPT-3.4a, không in SHA độc lập; ứng viên bàn giao 41539b6.

| Chỉ số | A 3.3a → 3.4a | B 3.3a → 3.4a | C 3.3a → 3.4a |
|---|---:|---:|---:|
| Total (s) | 21,92 → 22,20 | 25,80 → 25,92 | 25,68 → 26,22 |
| Thay đổi total | +1,28% | +0,47% | +2,10% |
| Render (s) | 21,40 → 21,79 | 25,36 → 25,50 | 25,23 → 25,76 |
| Overall FPS | 39,00 → 38,52 | 33,13 → 32,99 | 33,29 → 32,61 |
| Real-time | 1,30x → 1,28x | 1,10x → 1,10x | 1,11x → 1,09x |
| Frame input (ms/frame) | 10,672 → 10,553 | 8,406 → 9,001 | 8,804 → 8,580 |
| Compose (ms/frame) | 0,038 → 0,035 | 12,031 → 11,772 | 11,473 → 11,470 |
| Canvas setup (ms/frame) | n/a | 6,510 → 6,215 | 5,633 → 5,586 |
| Encoder send (ms/frame) | 14,174 → 14,774 | 8,038 → 7,834 | 7,984 → 8,924 |
| Encoder write (ms/call) | 13,210 → 14,141 | 7,599 → 7,323 | 7,794 → 8,798 |
| Encoder wait total (ms) | 685,548 → 419,228 | 319,337 → 356,837 | 79,721 → 48,233 |
| Encoder drain (ms) | 67,046 → 55,626 | 74,803 → 57,375 | 100,505 → 95,796 |
| Frame P95 upper (ms) | 30 → 30 | 35 → 37 | 36 → 40 |

- Queue bounded limit 16.588.800 bytes; peak A/B 16.588.800, C 8.294.400; returns with pending A/B 3/855 (0,35%), C 0/855; pending at drain 0 cả ba. Queue accounting PASS. Cho thấy Qt pending hầu như không còn khi send trả về, nên chưa đạt overlap theo thiết kế. Không chứng minh encoder subprocess không chạy song song; codec/OS buffering vẫn có thể tồn tại.
- Cả A/B/C: queue frames 855, submitted 7.091.712.000 bytes, raw frames 851, held 4, recovery 0, decoder bytes 7.058.534.400, receive fresh 2/reused 849; A direct 855, B/C fast 855, Reference 0; profile accounting PASS.
- Output MP4 bytes giữ nguyên từng trường hợp: A 4.152.606, B 5.061.951, C 4.334.511; không khẳng định bit-exact. Output verifier đã qua trong các lượt Export thành công.
- Mục tiêu A <=19 s, B/C <=23 s, B/C >=37 FPS và >=1,24x chưa đạt. Total tăng nhẹ cả ba, chưa đủ mẫu để khẳng định regression có ý nghĩa; không có bằng chứng tăng tốc. Không phải vấn đề dời wait sang drain (pending at drain 0, drain không tăng).
- Encoder-write chiếm đa số encoder-send: A 12.090,280/12.632,021 ms, B 6.261,510/6.698,289 ms, C 7.521,930/7.629,728 ms. Đây là wall time quanh QProcess.write, không phải chỉ memcpy hoặc thời gian codec. Cần đo thêm trước khi quy kết Qt/Windows/FFmpeg.
- D–G chưa được người dùng báo cáo ở 3.4a; không cần yêu cầu vòng kiểm thử đầy đủ cho ứng viên không đạt hiệu năng trước khi chọn phương án tiếp theo. Test tự động chưa chạy.
- Kết luận: 3.4a không nghiệm thu tối ưu, giữ nhánh/commit để truy vết. Không thay đổi baseline nghiệm thu 50c6db8; không merge main.

### 8.4. Thiết kế OPT-3.4b — Dedicated Encoder Worker
- Đề xuất tạo worker encoder riêng trên nền 50c6db8 đã nghiệm thu; không tiếp tục tăng Qt pending queue đơn thuần. QProcess được tạo/sử dụng/hủy trong thread encoder, giữ đường send đồng bộ đã ổn định. Producer decode/compose và consumer encoder có thể hoạt động chồng lấp thực sự.
- FIFO giới hạn 2 frame sở hữu dữ liệu, phải tính cả frame in-flight và buffer copy khi công bố giới hạn bộ nhớ; không chuyển QImage view mượn từ lastGoodFrame trực tiếp giữa thread, vì decoder reuse. Có thể giữ ảnh thực sự sở hữu riêng hoặc copy vào pool có lifetime rõ. Không giả định copy miễn phí hoặc tăng tốc chắc chắn.
- Bảo toàn frame order/count, gap/held, A/V duration, codec/quality, verifier/QSaveFile; propagate lỗi, cancel và drain; wake mọi waiter khi lỗi/cancel, join worker trước khi dọn file tạm. Không tự retry sau lỗi; giữ chế độ đồng bộ đối chiếu.
- Recorder OPT-3.1 không thread-safe: worker phải có recorder riêng, không cộng trùng wall time giữa hai thread. Profile rõ producer enqueue/copy/wait, worker send/write/wait, queue peak, frames submitted/sent, drain/join; accounting riêng từng thread và byte/frame conservation. Giữ ý nghĩa các trường baseline hoặc ghi rõ thay đổi, không so trực tiếp thời gian khác ngữ nghĩa.
- Đo A/B/C cùng môi trường; nếu cần cô lập tác động, thử sync và worker trong cùng build, lặp nhiều lần lấy median. Mục tiêu giữ nguyên: A <=19 s, B/C <=23 s, B/C >=37 FPS, khoảng >=1,24x real-time, chất lượng và accounting PASS. Chỉ nghiệm thu khi đạt tiêu chí hiệu năng và D–G (thêm G3 Cancel trong finalize nếu có thể; N/A nếu quá nhanh). Ưu tiên test byte order/ownership, queue bounds, failure, cancel khi queue đầy/drain.
- Người dùng đã đồng ý triển khai 3.4b. Bàn giao chỉ file runtime thay đổi, xem mục 8.5. Không kế thừa nhánh thử nghiệm 3.4a.

### 8.5. Ứng viên bàn giao OPT-3.4b (03/12/2026)
- Baseline nghiệm thu: `50c6db8c5b0f4d81e21f1730217873de918e8a9f`; nhánh riêng `delivery/opt3.4b-dedicated-encoder-worker`, commit `c8c8972975adb36733b4d13917e48b4ef3858eab`. Compare xác nhận ahead 5/behind 0 so với baseline, khác nhánh 3.4a, chỉ 4 file thay đổi gồm 3 runtime và 1 test. Không merge main.
- `03752db`: thêm stage encoder-queue-copy, encoder-queue-wait, encoder-worker, encoder-worker-idle vào recorder.
- `949726b`: EncoderWorker template trong timelineexportprocess.h, 2 slot QByteArray sở hữu riêng, bao gồm in-flight; copy trước publish, FIFO, giữ slot đến hết Process.send, condition_variable 20 ms poll cho Cancel; abort riêng, propagate exception_ptr, drain/join trước dọn staging. Giữ send đồng bộ trên worker, bổ sung phát hiện WriteError, không dùng queue Qt của 3.4a.
- `f986acb`: tích hợp mặc định worker, env WFS_EXPORT_ENCODER_SYNC=1 chọn reference; kiểm tra frame size/stride, health trước frame/enqueue, tách recorder producer và worker, verify/QSaveFile giữ nguyên. Producer encoder-enqueue thay encoder-send, encoder-drain là join; không cộng wall time 2 thread. Worker root profile, start/idle/send/write/wait/drain và accounting.
- `6e74c72`: QThread::create để QProcess có Qt thread context; tạo, dùng và hủy Process trong worker. Không cần event loop riêng; blocking Qt APIs.
- `c8c8972`: fixture đọc stdin nhị phân FIFO, source overwrite sau enqueue, slot bound, profile conservation, startup/child failure, cancel khi full/drain, abort/join khi producer unwind. Đã viết test, chưa chạy. Không có Qt6 dev/qmake/pkg-config ở môi trường trợ lý, không thấy GitHub Actions push run cho commit bàn giao. Chưa xác nhận build/test PASS.
- Bàn giao đúng 3 file runtime ở root (ghi đè cả 3 dù máy đang dùng 3.4a hay 3.3a):
  - [timelineexportprocess.h](https://github.com/Huytrhg/WaveformStudio/raw/c8c8972975adb36733b4d13917e48b4ef3858eab/timelineexportprocess.h)
  - [timelineexport.cpp](https://github.com/Huytrhg/WaveformStudio/raw/c8c8972975adb36733b4d13917e48b4ef3858eab/timelineexport.cpp)
  - [timelineexportprofile.h](https://github.com/Huytrhg/WaveformStudio/raw/c8c8972975adb36733b4d13917e48b4ef3858eab/timelineexportprofile.h)
  - File tests/exportio/test_export_process.cpp chỉ lưu GitHub, không cần chép để chạy ứng dụng; nếu build test, dùng đúng phiên bản cùng commit. Không đổi CMakeLists.txt.
- Bộ nhớ slot payload tối đa 2 x raw frame (Full HD 16.588.800 B, 4K 66.355.200 B), gồm frame in-flight và slot đang chép; ngoài ra QProcess có thể copy một frame vào bộ nhớ riêng và OS/FFmpeg có buffer riêng. Không zero-copy; chi phí copy đo riêng. Worker không đụng source/decoder buffer mượn. Lỗi worker đánh thức queue waiter và được kiểm tra trước mỗi frame/enqueue; nếu producer đang chờ decoder, nhận lỗi khi quay lại kiểm tra, không cam kết ngắt ngay blocking decode. Destructor abort/join; không tự retry, không sửa UI Cancel flag khi lỗi.
- Mục tiêu toàn OPT-3.4: A <=19 s, B/C <=23 s, >=37 FPS (B/C), ~1,24x, accounting/chất lượng PASS. 3.4b đã có benchmark, không đạt mục tiêu; xem mục 8.7.

### 8.6. Kế hoạch kiểm thử ứng viên 3.4b (lịch sử)
- Build sau ghi đè 3 file. Chạy lại A/B/C (cùng project/nguồn, 1920x1080, 30 FPS, quality 23, A QSV Direct, B QSV Spectrum, C libx264 veryfast Spectrum). Gửi nguyên profile cả 3; không đặt WFS_EXPORT_ENCODER_SYNC=1 cho lượt mặc định.
- Marker OPT-3.4b | Encoder mode: dedicated worker | owned slots: 2 | slot payload limit bytes: 16588800 | peak occupied slots: 1 hoặc 2 | occupied at drain: 0..2.
- Encoder worker frames submitted/sent: 855/855 | bytes submitted/sent: 7091712000/7091712000. Encoder worker accounting PASS và Profile accounting PASS. Giữ các counter 851 raw, held 4, fresh 2/reused 849, recovery 0, Direct A 855, Fast B/C 855. Worker encoder-send 855 call; producer encoder-enqueue 855 call, queue-copy 855 call. Peak 2 có nghĩa có lúc hai slot bận, không tự chứng minh tăng tốc. So sánh Total và Finalize/verify, queue-copy/wait, worker send/idle, không cộng 2 profile song song.
- Sau A/B/C, nếu đạt mục tiêu, kiểm thử D1 nhiều clip/trim, D2 gap, D3 trim cuối/held, E transforms/effects, F1 hình ảnh, F2 audio/A-V sync, G1 cancel, G2 export lại, G3 cancel lúc finalize (N/A nếu quá nhanh); nếu FAIL gửi ảnh/log. Có thể kiểm tra reference mode cùng build bằng env WFS_EXPORT_ENCODER_SYNC=1, khởi động lại app; marker synchronous reference; bỏ biến để quay lại dedicated. Nếu gần ngưỡng hoặc kết quả mâu thuẫn, đo lặp A/B/C trên cùng môi trường, so median; không yêu cầu test toàn bộ nếu phương án không đạt tốc độ.
- Không coi 3.4b đã nghiệm thu trước kết quả. Baseline ổn định vẫn 50c6db8.

### 8.7. Kết quả benchmark OPT-3.4b — không đạt mục tiêu hiệu năng (03/12/2026)

Người dùng gửi A/B/C: Windows 11 Version 26H2 x86_64, Qt 6.12.0, AV1 1920x1080 yuv420p @30/1, xuất 1920x1080 30 FPS, quality 23, 855 frame/28,5 s. Marker dedicated worker xác nhận chế độ 3.4b, không in SHA độc lập; commit bàn giao c8c8972. D–G chưa báo cáo; test tự động chưa chạy. Không khẳng định hồi quy thống kê từ một lượt đo mỗi trường hợp.

| Chỉ số | A 3.3a → 3.4b | B 3.3a → 3.4b | C 3.3a → 3.4b |
|---|---:|---:|---:|
| Total (s) | 21,92 → 23,75 | 25,80 → 26,11 | 25,68 → 27,11 |
| Total 3.4a (s) | 22,20 | 25,92 | 26,22 |
| Thay đổi total so với 3.3a | +8,35% | +1,20% | +5,57% |
| Render (s) | 21,40 → 23,21 | 25,36 → 25,67 | 25,23 → 26,64 |
| Overall FPS | 39,00 → 36,00 | 33,13 → 32,75 | 33,29 → 31,54 |
| Real-time | 1,30x → 1,20x | 1,10x → 1,09x | 1,11x → 1,05x |
| Frame mean (ms) | 24,983 → 27,130 | 29,647 → 30,004 | 29,486 → 31,136 |
| Frame P95 upper (ms) | 30 → 39 | 35 → 35 | 36 → 42 |
| Frame input (ms/frame) | 10,672 → 22,191 | 8,406 → 13,588 | 8,804 → 14,841 |
| Decoder-read self (total ms) | 471,925 → 3.469,103 | 342,216 → 1.823,214 | 399,770 → 2.002,020 |
| Decoder-read-wait total (ms) | 6.810,694 → 12.257,621 | 5.363,323 → 6.981,662 | 5.555,126 → 7.703,866 |
| Decoder-socket-read total (ms) | 1.745,118 → 3.145,979 | 1.410,012 → 2.733,477 | 1.503,039 → 2.900,974 |
| Compose (ms/frame) | 0,038 → 0,053 | 12,031 → 12,977 | 11,473 → 12,977 |
| Canvas setup (ms/frame) | n/a | 6,510 → 7,176 | 5,633 → 6,741 |
| Encoder send baseline → worker send (ms/frame) | 14,174 → 15,633 | 8,038 → 9,984 | 7,984 → 10,653 |
| Producer enqueue 3.4b (ms/frame) | 4,763 | 2,216 | 2,055 |
| Producer queue copy (ms/frame) | 4,304 | 1,870 | 2,035 |
| Producer queue copy total (ms) | 3.679,859 | 1.598,572 | 1.740,297 |
| Queue wait calls/total (ms) | 3 / 353,460 | 1 / 282,259 | 0 / 0 |
| Worker lifetime (ms) | 23.290,771 | 25.735,495 | 26.743,566 |
| Worker idle total (ms) | 9.844,755 | 17.124,129 | 17.520,650 |
| Worker idle share | 42,27% | 66,54% | 65,51% |
| Peak occupied slots / at drain | 2 / 2 | 2 / 1 | 1 / 1 |
| Producer join (ms) | 77,285 | 68,415 | 108,301 |
| Worker drain (ms) | 56,839 | 58,866 | 99,445 |

- Cả A/B/C: encoder mode dedicated worker, owned slots 2, limit payload 16.588.800 B, submitted/sent 855/855, bytes 7.091.712.000/7.091.712.000; worker accounting PASS và producer profile accounting PASS. Raw 851, held 4, recovery 0, fresh 2/reused 849; A direct 855, B/C fast 855; decoder bytes 7.058.534.400. MP4 size A/B/C giữ nguyên 4.152.606 / 5.061.951 / 4.334.511 B; không chứng minh bit-exact hoặc chất lượng hình ảnh/âm thanh.
- Không đạt A <=19 s, B/C <=23 s, B/C >=37 FPS/~1,24x. Tất cả total chậm hơn cả 3.3a và 3.4a trong mẫu đo hiện tại. 3.4b hoạt động về mặt frame/byte accounting, nhưng không nghiệm thu hiệu năng; không cần D–G cho ứng viên không được chọn.
- Producer frame-input tăng 107,94% / 61,65% / 68,57%. Riêng A, giảm chi phí producer encoder-send → enqueue 9,411 ms/frame, nhưng frame-input tăng 11,519 ms/frame. B/C cũng mất lợi ích overlap vì frame-input và compose tăng. Worker send tự nó tăng so với baseline; worker idle lớn, queue đầy hiếm. Không cộng profile hai thread; worker idle không phải GPU/codec idle.
- Thêm một lần copy 855 frame RGBA (~7,09 GB payload) cho FIFO. Tranh chấp CPU/bộ nhớ/cache, đổi nhịp producer/consumer và đo wall time wait là các giả thuyết, chưa cô lập nguyên nhân. Không khẳng định decoder codec chậm gấp đôi hay RAM bandwidth là nguyên nhân duy nhất. Queue lớn hơn không có cơ sở từ số liệu hiện tại.

### 8.8. Quyết định đề xuất và khôi phục baseline
- Giữ nguyên baseline đã nghiệm thu `50c6db8` (OPT-3.3a); 3.4a/3.4b là thử nghiệm không đạt mục tiêu, lưu lịch sử nhánh, không merge main. Đề xuất dừng tăng queue/thread ở giai đoạn này, không tự mở 3.4c khi chưa có bằng chứng. Profile sau cập nhật driver có marker OPT-3.3a, không có OPT-3.4a/b; phù hợp với runtime đã quay về baseline, chưa có SHA build độc lập. Chưa triển khai OPT-3.5.
- Để quay từ runtime 3.4b về 3.3a, tải và ghi đè đúng ba file đã xác minh tồn tại tại commit 50c6db8:
  - [timelineexportprocess.h](https://github.com/Huytrhg/WaveformStudio/raw/50c6db8c5b0f4d81e21f1730217873de918e8a9f/timelineexportprocess.h)
  - [timelineexport.cpp](https://github.com/Huytrhg/WaveformStudio/raw/50c6db8c5b0f4d81e21f1730217873de918e8a9f/timelineexport.cpp)
  - [timelineexportprofile.h](https://github.com/Huytrhg/WaveformStudio/raw/50c6db8c5b0f4d81e21f1730217873de918e8a9f/timelineexportprofile.h)
  - Không cần tải toàn bộ repository hay đổi CMakeLists.txt. Clean/rebuild; profile có OPT-3.3a, không có OPT-3.4a/b. Nếu build test, khôi phục tests/exportio/test_export_process.cpp theo baseline, không cần file này để build ứng dụng. Đây là file cũ đã nghiệm thu, không phải commit runtime mới; profile C sau cập nhật driver phù hợp với việc đã khôi phục đường xử lý baseline.
- Nếu cần cô lập ảnh hưởng của threading: tùy chọn chạy cùng build 3.4b ở WFS_EXPORT_ENCODER_SYNC=1 và dedicated mặc định, lặp 3 lượt mỗi cấu hình, lấy median trên cùng máy/project; không bắt buộc để tiếp tục dùng baseline. Reference trong 3.4b có thay đổi kiểm tra lỗi, không đồng nhất hoàn toàn mã nguồn baseline. 
- Định hướng đề xuất tiếp theo: OPT-3.5a — đánh giá tính khả thi GPU Export Compositor trên baseline 50c6db8 trước khi thay kiến trúc; rà soát renderer hiện có, CPU canvas/Spectrum, upload/readback, đồng bộ GPU, pixel parity và bảo toàn fallback. CPU Direct A không hưởng lợi trực tiếp từ GPU compositor. Chỉ triển khai prototype nếu có đường giảm chi phí end-to-end, không giả định GPU nhanh hơn do chi phí truyền frame. Nếu không khả thi, cân nhắc tối ưu CPU/transport giảm copy có đo kiểm hoặc chuyển OPT-3.6 nghiệm thu cuối. Chưa sửa mã nguồn mới, chờ người dùng đồng ý.

## 9. Chuẩn hóa môi trường trước OPT-3.5a — cập nhật Intel UHD driver (03/12/2026)

- Thông tin phần cứng từ ảnh dxdiag người dùng gửi: Intel Core i5-11400, Intel UHD Graphics 730, RAM 8 GB, Gigabyte B560M AORUS PRO, BIOS F7, Windows 11 Pro 64-bit build 26300; DirectX 12, feature level 12_1, WDDM 3.2 trước cập nhật. Display memory 128 MB, shared memory 3994 MB theo dxdiag (không phải VRAM vật lý riêng tương đương). GPU tích hợp chia sẻ bộ nhớ hệ thống. Không lưu tên máy.
- Driver trước cập nhật: 32.0.101.7085 (dxdiag ngày 03/03/2026). Installer Intel đề xuất 32.0.101.7092. Người dùng xác nhận đã cập nhật và sau đó xác nhận cả 4 mục kiểm tra nhanh đều OK, bao gồm phiên bản 32.0.101.7092 trong dxdiag. Đây là xác nhận của người dùng, không có ảnh dxdiag mới độc lập. Khuyến nghị bỏ chọn oneAPI Level Zero SDK và không clean install khi chưa cần; SDK không phải yêu cầu của đường D3D11/QSV hiện tại.
- Tách cập nhật driver khỏi thay đổi mã nguồn; lấy OPT-3.3a 50c6db8 làm nền. Benchmark A QSV Direct, B QSV Spectrum, C CPU H.264 veryfast Spectrum; giữ nguyên nguồn, project, cấu hình. Không quy thất bại OPT-3.4a/b cho driver cũ khi không có bằng chứng.

### 9.1. Profile C sau cập nhật — đã nhận
So sánh C OPT-3.3a trước cập nhật với C sau cập nhật (người dùng gửi 03/12/2026, Windows 11 26H2 x86_64, Qt 6.12.0, AV1 yuv420p 1920x1080 @30/1, 855 frame, quality 23, CPU QPainter + Spectrum, libx264 veryfast, encoder input RGBA).

| Chỉ số | Trước | Sau |
|---|---:|---:|
| Total (s) | 25,68 | 27,77 |
| Render/encode (s) | 25,23 | 27,29 |
| Overall FPS | 33,29 | 30,79 |
| Real-time | 1,11x | 1,03x |
| Frame mean (ms) | 29,486 | 31,902 |
| P95 frame upper (ms) | 36 | 41 |
| Frame input (ms/frame) | 8,804 | 8,941 |
| Compose (ms/frame) | 11,473 | 11,817 |
| Canvas setup (ms/frame) | 5,633 | 5,705 |
| Spectrum bars (ms/frame) | 5,107 | 5,383 |
| Encoder send (ms/frame) | 7,984 | 10,003 |
| Encoder write (ms/call) | 7,794 | 9,861 |
| Encoder wait total (ms) | 79,721 | 50,955 |
| Encoder drain (ms) | 100,505 | 108,693 |
| Decoder-read self (total ms) | 399,770 | 363,275 |
| Decoder-read-wait total (ms) | 5.555,126 | 5.819,988 |
| Decoder-socket-read total (ms) | 1.503,039 | 1.392,696 |

- C total tăng 2,09 s (+8,14%), vẫn >1x real-time; encoder-send tăng 2,019 ms/frame (~1,73 s/855 frame), chủ yếu encoder-write; frame-input và compose tăng nhẹ. Không phải kết quả đo riêng phần codec hay GPU. C dùng software decoder, CPU compositor và libx264; một lượt đo trước/sau không chứng minh driver gây chậm. Có thể do tải CPU/tiến trình nền/điều kiện hệ thống. Không đề xuất rollback driver chỉ vì C.
- Marker OPT-3.3a present, không có OPT-3.4a/b; direct 0, fast 855, reference 0; raw 851, held 4, recovery 0, fresh 2/reused 849; decoder bytes 7.058.534.400, encoder bytes 7.091.712.000, output MP4 4.334.511 bytes (giữ nguyên dung lượng, không chứng minh bit-exact), accounting PASS.
- C sau cập nhật: encoder-send 8.552,210 ms, encoder-write 8.431,339 ms, frame-input 7.644,944 ms, compose 10.103,879 ms. Mốc trước cập nhật giữ nguyên để đối chiếu; bộ A/B/C sau cập nhật là mốc đo tham chiếu tạm thời cho môi trường mới, không phải median nhiều lượt.

### 9.2. Profile A/B sau cập nhật — đã nhận (03/12/2026)

Người dùng gửi A/B sau cập nhật, cùng marker OPT-3.3a, không có OPT-3.4a/b. Windows 11 26H2 x86_64, Qt 6.12.0, AV1 1920x1080 yuv420p @30/1, xuất Full HD @30 FPS, Intel QSV H.264/nv12 quality 23. A Direct, B Spectrum. SHA runtime và driver version không in độc lập trong profile; phù hợp với bản khôi phục 50c6db8 và lời xác nhận đã cập nhật driver.

| Chỉ số | A trước → sau | B trước → sau |
|---|---:|---:|
| Total (s) | 21,92 → 21,92 | 25,80 → 25,58 |
| Overall FPS | 39,00 → 39,00 | 33,13 → 33,42 |
| Real-time | 1,30x → 1,30x | 1,10x → 1,11x |
| Frame mean (ms) | 24,983 → 25,146 | 29,647 → 29,422 |
| P95 frame upper (ms) | 30 → 29 | 35 → 34 |
| Frame input (ms/frame) | 10,672 → 9,400 | 8,406 → 8,490 |
| Compose (ms/frame) | 0,038 → 0,031 | 12,031 → 12,012 |
| Canvas setup (ms/frame) | n/a | 6,510 → 6,471 |
| Spectrum bars (ms/frame) | n/a | 4,752 → 4,824 |
| Encoder send (ms/frame) | 14,174 → 15,644 | 8,038 → 7,716 |
| Encoder write (ms/call) | 13,210 → 15,135 | 7,599 → 7,233 |
| Decoder-read self (total ms) | 471,925 → 376,705 | 342,216 → 346,023 |
| Decoder-read-wait total (ms) | 6.810,694 → 6.017,762 | 5.363,323 → 5.351,390 |
| Decoder-socket-read total (ms) | 1.745,118 → 1.564,844 | 1.410,012 → 1.488,003 |
| Output MP4 bytes | 4.152.606 → 4.152.606 | 5.061.951 → 5.061.951 |

- A tổng thời gian bằng nhau ở độ chính xác hiển thị 0,01 s; frame-input giảm 1,272 ms/frame nhưng encoder-send tăng 1,470 ms/frame. B nhanh hơn 0,22 s (0,85%), compose gần như không đổi, encoder-send giảm 0,322 ms/frame. P95 frame cải thiện 1 ms cả hai; chưa có căn cứ xác định thay đổi có ý nghĩa thống kê.
- A sau cập nhật: render 21.516,047 ms, frame-input 8.037,006 ms, compose 26,469 ms, encoder-send 13.375,719 ms, encoder-write 12.940,821 ms, encoder-drain 53,015 ms. B: render 25.169,161 ms, frame-input 7.259,340 ms, compose 10.270,081 ms, canvas-setup 5.532,632 ms, spectrum-bars 4.124,298 ms, encoder-send 6.596,799 ms, encoder-write 6.184,431 ms, encoder-drain 53,075 ms.
- A/B/C sau cập nhật: scheduled/video 855, raw 851, held 4, recovery 0, decoder starts 1, receive fresh 2/reused 849, raw bytes 7.058.534.400, encoder bytes 7.091.712.000, accounting PASS. A direct 855, B/C fast 855, reference 0. Kích thước MP4 từng bài không đổi, không khẳng định bit-exact. QSV Export A/B thành công; chưa có xác nhận riêng chất lượng hình ảnh, A/V Sync và Preview/Playback sau cập nhật.

### 9.3. Mốc tham chiếu môi trường mới và quyết định đề xuất

| Profile | Trước cập nhật (s) | Sau cập nhật (s) | Sau cập nhật FPS | Sau cập nhật realtime |
|---|---:|---:|---:|---:|
| A QSV Direct | 21,92 | 21,92 | 39,00 | 1,30x |
| B QSV Spectrum | 25,80 | 25,58 | 33,42 | 1,11x |
| C CPU H.264 veryfast Spectrum | 25,68 | 27,77 | 30,79 | 1,03x |

- A/B QSV ổn định trong mẫu đo hiện tại, C chậm hơn 2,09 s (+8,14%); cả ba vẫn vượt real-time. Khuyến nghị giữ driver mới, không rollback chỉ vì C. Không suy diễn driver gây tăng/giảm tốc độ từ một lượt đo mỗi cấu hình trước và sau. C có thể đo thêm 2 lượt trên môi trường mới để lấy median 3 lượt khi cần baseline ổn định hơn; nếu cần đánh giá nhân quả driver, phải có nhiều lượt đối chứng ở cả hai môi trường.
- Baseline mã nguồn vẫn 50c6db8; lưu bộ kết quả sau cập nhật làm tham chiếu tạm thời cho OPT-3.5a, giữ nguyên dữ liệu lịch sử. Không thay đổi runtime trong lượt này.
- Với B/C mới, canvas-setup 6,471/5,705 ms/frame, spectrum-bars 4,824/5,383 ms/frame, tổng compose 12,012/11,817 ms/frame. Đây là ngân sách CPU cần đối chiếu với GPU upload + draw + synchronization + readback nếu thử GPU compositor. A đi Direct Path, không cần compositor GPU; không giả định GPU nhanh hơn, nhất là UHD 730 dùng RAM chia sẻ và máy có 8 GB.
- Người dùng xác nhận nguyên văn: “4 mục kiểm tra nhanh đều ok”. Tương ứng driver 32.0.101.7092 trong dxdiag, GPU Preview đúng hiệu ứng, Playback video/audio bình thường, Intel QSV Export hình ảnh/A-V sync chính xác: 4/4 PASS theo kiểm tra người dùng. Giữ driver mới. Không cần gửi lại A/B/C trừ khi đo lặp. Bắt đầu rà soát feasibility OPT-3.5a, xem mục 10.

## 10. OPT-3.5a — GPU Export Compositor Feasibility Analysis (03/12/2026)

### 10.1. Trạng thái
- Baseline nghiệm thu 50c6db8c5b0f4d81e21f1730217873de918e8a9f, nhánh delivery/opt3.3-frame-transport; không kế thừa 3.4a/b. Driver mới 32.0.101.7092 theo xác nhận của người dùng, kiểm tra nhanh 4/4 PASS. Mốc A/B/C 21,92 / 25,58 / 27,77 s là tham chiếu tạm thời (một lượt đo), không phải median.
- OPT-3.5a đã rà soát mã nguồn tại chính commit baseline; kết luận là rà soát tĩnh, không phải nghiệm thu hiệu năng GPU. Sau khi người dùng đồng ý, OPT-3.5b đã có ứng viên riêng, xem mục 11.

### 10.2. Bằng chứng từ mã nguồn baseline
- [gpurenderer.h](https://github.com/Huytrhg/WaveformStudio/blob/50c6db8c5b0f4d81e21f1730217873de918e8a9f/gpurenderer.h): constructor private, singleton instance(), mutable D3D11 device/context, texture/vertex buffer/cache, native swapchain, 3-slot staging/readback ring, timing; renderColoredRects có requireFreshReadback. Không dùng chung singleton Preview với export worker.
- [gpurenderer.cpp](https://github.com/Huytrhg/WaveformStudio/blob/50c6db8c5b0f4d81e21f1730217873de918e8a9f/gpurenderer.cpp): dòng 141–195 singleton và init hardware rồi WARP fallback; 415–540 render target B8G8R8A8_UNORM, staging ring, reusable vertices, background convertToFormat ARGB32 và UpdateSubresource; 657–806 draw, native present, fresh readback (CopyResource + blocking Map + row copy vào ARGB32_Premultiplied), async preview có thể trả cachedPhase3Image từ lần trước. Không được lấy cached frame hoặc bỏ frame vì queue đầy trong Export. WARP không được tính là tăng tốc hardware.
- [spectrumrenderer.h](https://github.com/Huytrhg/WaveformStudio/blob/50c6db8c5b0f4d81e21f1730217873de918e8a9f/spectrumrenderer.h): forEachShape dùng chung primitive/geometry/color cho Bars (mode 0) và Dancing Particles (mode 4); QPainter paint áp opacity, clip, AA, rounded rect, ellipse, pen round cap; GPU dùng quad analytic coverage nên không mặc định pixel-exact. Lines, Circular, Filled có đường paint riêng. Glow của Filled/Lines không tự động tương thích GPU Bars.
- [mainwindow.cpp](https://github.com/Huytrhg/WaveformStudio/blob/50c6db8c5b0f4d81e21f1730217873de918e8a9f/mainwindow.cpp): 1794–1814 tạo geometry và nhân opacity một lần, 1815–1870 background CPU cache, glow và renderColoredRects; Preview native DXGI có thể không readback, không tương đương Export. Giữ nguyên hành vi Preview/Playback.
- [timelineexportframes.h](https://github.com/Huytrhg/WaveformStudio/blob/50c6db8c5b0f4d81e21f1730217873de918e8a9f/timelineexportframes.h): FrameComposer direct cho opaque RGBA đúng kích thước transform mặc định không hiệu ứng; fast background row memcpy vào owned RGBA canvas; reference QPainter cho transform/zoom/shake/pulse/gap/khác size; Bokeh/RainGlass/Particles/Exposure/Glow rồi Spectrum theo thứ tự, layerAt lấy project-time FFT history, spectra_.retain quản lý state. GPU thử nghiệm không thay đổi state/time hoặc tiến state hai lần khi fallback.
- [timelineexport.cpp](https://github.com/Huytrhg/WaveformStudio/blob/50c6db8c5b0f4d81e21f1730217873de918e8a9f/timelineexport.cpp): FFmpeg decoder software RGBA, encoder raw rgba pipe:0, QSV nv12/libx264 yuv420p output; compose trả QImage, encoder send đồng bộ. GPU-only surface không thể truyền thẳng cho đường stdin hiện tại. Không đổi codec, FFmpeg args hay encoder transport ở prototype.
- CMake đã link d3d11/dxgi/d3dcompiler trên Windows. Tài liệu kỹ thuật Microsoft: https://learn.microsoft.com/en-us/windows/win32/direct3d11/overviews-direct3d-11-render-multi-thread-intro (immediate context không thread-safe), https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-copyresource (copy có thể async), https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_usage (staging cho CPU read). Không giả định upload/readback trên iGPU miễn phí.

### 10.3. Ngân sách và quyết định feasibility
- B/C sau driver: CPU compose 12,012/11,817 ms/frame; canvas setup 6,471/5,705; bars 4,824/5,383. A Direct compose 0,031 ms/frame, không hưởng lợi từ GPU compositor. Không đưa A qua GPU.
- Full HD RGBA 8.294.400 byte/frame. Nếu 855 frame đều eligible: upload và readback mỗi chiều ~7,09 GB logic, tổng ~14,18 GB, chưa tính staging copy, CPU copy/format, driver/OS; không phải đo bandwidth RAM/PCIe. UHD 730 dùng RAM chia sẻ, máy 8 GB; không tăng số buffer thiếu căn cứ.
- Với giả định các stage khác không đổi, để B <=23 s cần giảm khoảng 3,02 ms/frame (GPU compose <=8,99 ms); C <=23 s cần giảm ~5,58 ms/frame (GPU compose <=6,24 ms). Đây là ước tính ngân sách, không phải dự báo. Đề xuất ngưỡng sàng lọc prototype GPU compose tổng <=8 ms, lý tưởng <=6 ms; end-to-end phải được đo, không chỉ GPU shader hoặc draw submit.
- Kết luận: khả thi về nền tảng API/geometry, chưa chứng minh khả thi hiệu năng/chất lượng trên máy người dùng. Không chuyển toàn bộ compositor hoặc zero-copy encoder ngay. Đề xuất OPT-3.5b prototype có opt-in, CPU mặc định và fallback; người dùng đã đồng ý triển khai prototype, xem mục 11.

### 10.4. Phạm vi thiết kế prototype OPT-3.5b
1. Instance D3D11 offscreen riêng tạo/dùng/hủy trên export worker; không gọi hoặc sửa state singleton Preview, không swapchain/present, không WARP như đường GPU tăng tốc. Chỉ Windows/hardware; không hỗ trợ thì CPU.
2. Chỉ một layer Spectrum Bars, video nguồn opaque RGBA8888 đúng size/DPR, transform mặc định, không overlay/effect khác; dùng layerAt và forEachShape hiện có, alpha một lần. Cố ý chưa Dancing Particles, Lines, Circular, Filled, edge Glow, nhiều layer, transform, gap/letterbox, các tổ hợp khác. Có thể thắt chặt eligibility nếu chưa kiểm chứng Bars glow/peak/animation/geometry; giữ reference/direct path nguyên trạng. CPU fallback cùng frame, cùng sampled state, không double-advance. Nếu GPU lỗi thì disable GPU cho lượt export, báo reason/count, không retry encoder.
3. Ưu tiên render target R8G8B8A8_UNORM và staging đúng format cho RGBA đầu vào/ra, kiểm tra format support; 1 target + 1 staging + 1 owned QImage output, reuse khi độc quyền, row pitch đúng; không BGRA round-trip nếu khả thi. Fresh synchronous readback đúng frame, Map blocking có rủi ro stall; không dùng cache ảnh preview hay tăng ring/thread trước khi đo. Giữ frame ownership, frame count, Cancel/error/device removed; kiểm tra Cancel trước/sau GPU call, không hứa ngắt tức thời blocking Map.
4. Profile: GPU init/warm-up, geometry, resource build/reuse, upload submit (không nhầm GPU execution), draw submit, CopyResource + Map wait, CPU row copy/format, GPU compose total, GPU success/CPU fallback reasons, Direct/Fast CPU/Reference/GPU mutually exclusive counts. Đo total, P95, encoder send/drain và input/compose, accounting. Không cộng GPU time với CPU submit như thể tuần tự; nếu có GPU query ghi riêng. Chất lượng: so sánh frame CPU/GPU trước encode với ảnh màu, alpha, biên AA, gradient, peak, held frame, opacity, animation/time; không yêu cầu bit-exact tại biên AA nếu tiêu chí sai lệch được định nghĩa và người dùng chấp nhận, không bỏ qua sai màu hoặc alpha.
5. A/B/C cùng build CPU mặc định và GPU opt-in, mỗi mode 3 lượt median nếu cần; A Direct không GPU, không regression đáng kể; B/C cùng nguồn/project/quality, tiêu chí sơ bộ GPU compose <=8 ms và total cải thiện có ý nghĩa, mục tiêu 23 s B/C là tham khảo kế thừa OPT-3.4, không tự coi đã đạt. Nếu tổng thời gian không tốt hơn, dừng/giữ CPU; không yêu cầu D–G trước khi có bằng chứng tốc độ. Nếu đạt, kiểm thử D–G, GPU fallback (unsupported/effect/device error), Preview/Playback sau export, QSV/libx264 A/V Sync, cancel/re-export; test tự động cần chạy thật.
- Đây là kế hoạch thiết kế từ OPT-3.5a; bản đã triển khai và giới hạn thực tế xem mục 11. Nếu prototype không có lợi, cân nhắc giảm copy CPU hoặc OPT-3.6 final regression.

## 11. OPT-3.5b — GPU Bars Compositor Prototype (03/12/2026)

### 11.1. Ứng viên bàn giao
- Người dùng đồng ý triển khai. Baseline nghiệm thu `50c6db8c5b0f4d81e21f1730217873de918e8a9f`. Nhánh riêng `delivery/opt3.5b-gpu-bars-prototype`, commit bàn giao `4a27882ef189a56bed591a57e99882abfd197a0c`. Đã compare: ahead 7, behind 0, merge-base đúng baseline, 7 file thay đổi (5 runtime, 2 test), không merge main.
- `ec7723f`: thêm stage GPU vào recorder.
- `050595e`: renderer offscreen độc lập trong timelineexportgpu.h, hardware-only D3D11, RGBA target/staging, geometry/shader Bars và fresh synchronous readback; validation CPU/GPU tùy chọn.
- `c775a18`: FrameComposer nhận callback GPU; eligibility, exclusive counters, reuse layer đã tính khi fallback, disable thử lại GPU sau lỗi.
- `48589a6`: tích hợp opt-in, kiểm tra Cancel trước/sau GPU, GPU accounting và profile; giữ encoder/decoder/audio/output verifier.
- `b26a94e`: thêm header mới vào CMakeLists.txt root (đã link D3D11/DXGI/D3DCompiler từ trước).
- `84cd3a5`: test routing/failure/fallback state/source ownership và hardware fresh RGBA readback/pixel fixture; `4a27882`: test target link D3D11 trên Windows.
- Chỉ bàn giao 5 file runtime ở root, đã xác minh nội dung từng file tại commit bàn giao:
  - [timelineexportgpu.h](https://github.com/Huytrhg/WaveformStudio/raw/4a27882ef189a56bed591a57e99882abfd197a0c/timelineexportgpu.h) (file mới)
  - [timelineexportframes.h](https://github.com/Huytrhg/WaveformStudio/raw/4a27882ef189a56bed591a57e99882abfd197a0c/timelineexportframes.h)
  - [timelineexport.cpp](https://github.com/Huytrhg/WaveformStudio/raw/4a27882ef189a56bed591a57e99882abfd197a0c/timelineexport.cpp)
  - [timelineexportprofile.h](https://github.com/Huytrhg/WaveformStudio/raw/4a27882ef189a56bed591a57e99882abfd197a0c/timelineexportprofile.h)
  - [CMakeLists.txt](https://github.com/Huytrhg/WaveformStudio/raw/4a27882ef189a56bed591a57e99882abfd197a0c/CMakeLists.txt)
- Tests/project/tst_timeline_export_frames.cpp và tests/project/CMakeLists.txt chỉ lưu GitHub, không cần tải để chạy app. Không sửa Preview renderer, mainwindow, decoder transport hoặc encoder. Môi trường trợ lý Linux, có g++/cmake nhưng không tìm thấy Qt6 development, không có D3D11/Windows/UHD730; chưa build hay chạy test. Không có GitHub Actions push run cho commit bàn giao. Đã rà soát/đối chiếu diff, không khẳng định build/test/hiệu năng PASS.

### 11.2. Thiết kế thực tế
- CPU mặc định; env `WFS_EXPORT_GPU_BARS=1` opt-in trước khi mở app. Env `WFS_EXPORT_GPU_VALIDATE=1` chỉ có hiệu lực khi bật GPU, thêm đo parity sampled, không dùng số thời gian validation để so hiệu năng. Không thêm tùy chọn UI ở vòng prototype.
- Eligible: exact-size opaque RGBA8888, DPR 1, transform mặc định, fast background đủ điều kiện, kích thước tối thiểu 2x2 và không quá 1920x1080 theo từng chiều; đúng một active effect là Spectrum Bars (mode 0). Direct/no-effect giữ nguyên; Lines/Circular/Filled/Dancing, Bokeh/Rain/Particles/edge Glow/zoom/shake/pulse, nhiều layer, gap, letterbox, transform, quá FHD giữ CPU. Bars halo/peak dùng chung forEachShape và analytic coverage giống Preview shader; chưa xác nhận parity mọi trường hợp. Shader sao chép từ Preview vào prototype để không thay renderer cũ, sau nghiệm thu mới xem xét tách dùng chung.
- GPU renderer là instance local trên export worker, lazy init chỉ khi frame đủ điều kiện, hardware D3D11 (không WARP), kiểm tra RGBA8 texture/render/blend support. Target/staging R8G8B8A8_UNORM, upload trực tiếp RGBA qua UpdateSubresource, batch vertices, alpha nhân opacity một lần, CopyResource + blocking Map, copy hàng theo RowPitch về owned QImage RGBA. Cache 1 target, 1 staging, 1 output (khi exclusive); tổng payload danh nghĩa ~23,73 MiB ở Full HD, chưa tính retained image, validation CPU image, vertex/driver/OS/decoder/encoder. Không zero-copy, không BGRA roundtrip, không async ring, không thêm thread.
- Nếu GPU thất bại, trả null, báo reason, giải phóng tài nguyên prototype, CPU fallback ngay frame đó với layerAt đã tính một lần; disable GPU hết lượt Export, không retry encoder. Giữ order/count, spectra_.retain, held frame, source buffer không mutate. Check Cancel trước/sau render; Map blocking không bảo đảm hủy tức thời. Không khẳng định tương đồng pixel tuyệt đối giữa QPainter AA và analytic shader.
- Profiling nested: gpu-compose (GPU callback gồm toàn bộ init/resources/geometry/upload/draw/readback/output), gpu-init, gpu-resources, gpu-geometry, gpu-upload-submit, gpu-draw-submit (có map vertex), gpu-copy-map (copy và chờ Map), gpu-cpu-copy, gpu-validation. Stage compose tổng gồm cả effect/spectrum state và GPU hoặc CPU path. Draw/upload là CPU wall/submit, không phải GPU execution time riêng. Không cộng trùng rows Total.
- Counters: GPU candidates = success + failed + skipped after failure. Attempted = success + failed. GPU mode opt-in: candidates + ineligible non-direct + direct = scheduled. Partition direct + CPU fast + CPU reference + GPU = scheduled. GPU accounting và Profile accounting cần PASS. CPU default không attempt GPU. Marker OPT-3.2 Fast background nay là CPU-fast count, Reference đã trừ GPU count; xem partition để tránh nhầm.
- Với B/C cùng benchmark và toàn bộ 855 frame eligible, kỳ vọng GPU frames 855, failed/skipped 0, resource builds/reuses 1/854, logical upload/readback mỗi chiều 7.091.712.000 byte; chỉ là kỳ vọng. Nếu 0 hoặc ít GPU frames, xem reason/candidates/eligibility trước khi kết luận hiệu năng. A Direct 855, GPU 0, adapter not initialized là đúng.
- Validation opt-in: frame GPU thành công đầu tiên và mỗi 120 frame thành công (tối đa khoảng 8 mẫu nếu 855 frame). Vẽ CPU reference từ cùng layer, so RGB MAE/max, pixel có max channel error >8/>32, alpha mismatch và mismatch ngoài bounding rect bao toàn bộ geometry (mở rộng 2 px). Nếu alpha hoặc ngoài bounds mismatch, fallback/disable GPU; các chỉ số RGB là chẩn đoán, chưa ngưỡng nghiệm thu tổng quát. Không dùng kết quả mẫu này để khẳng định mọi frame bit-exact hay chất lượng toàn clip. Hardware fixture kiểm tra màu nền/core, frame mới và ảnh giữ lại; chưa chạy.

### 11.3. Kế hoạch kiểm thử người dùng (lịch sử)
Build trên mã nguồn baseline đã nghiệm thu và 5 file runtime trên. Clean/reconfigure/rebuild nếu cần (CMakeLists thay đổi). Đóng app trước mỗi lần đổi biến môi trường. Từ PowerShell trong thư mục chứa WaveformStudio.exe:
```powershell
# CPU đối chứng (cùng build)
Remove-Item Env:WFS_EXPORT_GPU_BARS -ErrorAction SilentlyContinue
Remove-Item Env:WFS_EXPORT_GPU_VALIDATE -ErrorAction SilentlyContinue
.\WaveformStudio.exe
# Sau khi đóng app, GPU benchmark
$env:WFS_EXPORT_GPU_BARS = '1'
Remove-Item Env:WFS_EXPORT_GPU_VALIDATE -ErrorAction SilentlyContinue
.\WaveformStudio.exe
# Sau khi đóng app, GPU validation
$env:WFS_EXPORT_GPU_BARS = '1'
$env:WFS_EXPORT_GPU_VALIDATE = '1'
.\WaveformStudio.exe
```
Nếu chạy từ Qt Creator, đặt tương ứng trong Run Environment, không phải Build Environment. Xóa cả hai biến/khởi động lại để về CPU mặc định. Không yêu cầu cài SDK Level Zero.
- Ưu tiên B — Intel QSV + một Spectrum Bars và C — CPU H.264 veryfast + cùng Bars. Cùng project/video, 1920x1080 @30, quality 23, không effect khác/transform; chạy CPU mặc định B/C một lượt đối chứng cùng build, GPU opt-in B/C một lượt, gửi đủ 4 profile. A QSV Direct GPU opt-in một lượt kiểm tra Direct bypass nếu thuận tiện (A expected GPU 0); có thể đo thêm 3 lượt/mode median nếu kết quả sát nhau. Sau khi GPU có lợi, chạy B validation riêng, gửi profile và quan sát hình ảnh/AA/color; không trộn số thời gian validation vào benchmark. Nếu GPU không có lợi rõ ràng, chưa cần chạy validation/D–G đầy đủ; báo lỗi build hoặc GPU fallback reason nếu có.
- Mốc tham chiếu sau driver trên 50c6db8 A/B/C 21,92/25,58/27,77 s; B/C CPU compose 12,012/11,817 ms/frame. Sàng lọc: GPU stage compose tổng <=8 ms, lý tưởng <=6 ms, B/C total giảm có ý nghĩa so cùng build CPU (mục tiêu tham khảo <=23 s B/C), GPU/overall accounting PASS, không thay đổi logical encoder/decoder bytes/frame count. Không coi mục tiêu đã đạt trước số đo. Khi timing không tăng tốc hoặc GPU không đủ điều kiện, giữ CPU mặc định và baseline; nếu đạt, đánh giá pixel/visual parity, D–G, Preview/Playback, Cancel/device failure, QSV/libx264 A/V sync.
- Đã nhận đủ B1/C1/B2/C2 (mục 11.4); chưa có A opt-in, validation hay D–G. Không nghiệm thu hiệu năng GPU prototype. Baseline nghiệm thu vẫn `50c6db8`.

### 11.4. Kết quả benchmark OPT-3.5b — 03/12/2026
Người dùng chạy qua Qt Creator Run Settings → Environment (PowerShell standalone không mở app; chưa xác định nguyên nhân). CPU: WFS_EXPORT_GPU_BARS=0, WFS_EXPORT_GPU_VALIDATE=0; GPU: 1/0; đã gửi đủ bốn profile. Marker và chế độ đúng, runtime phù hợp ứng viên 4a27882 (không in SHA độc lập); xuất thành công. Windows 11 26H2 x86_64, Qt 6.12.0, Intel UHD Graphics 730, AV1 yuv420p 1920x1080 @30/1, 855 scheduled frames, quality 23. Driver 32.0.101.7092 theo xác nhận trước đó. Không chạy validation trong cả 4 profile.

| Chỉ số | B1 QSV CPU | B2 QSV GPU | C1 x264 CPU | C2 x264 GPU |
|---|---:|---:|---:|---:|
| Total (s) | 27,20 | 26,74 | 27,10 | 28,10 |
| Overall FPS | 31,43 | 31,97 | 31,55 | 30,43 |
| Real-time | 1,05x | 1,07x | 1,05x | 1,01x |
| Render (ms) | 26722,669 | 26341,144 | 26642,524 | 27644,283 |
| Frame mean (ms) | 31,197 | 30,790 | 31,142 | 32,316 |
| Frame P95 upper (ms) | 37 | 35 | 40 | 41 |
| Frame input (ms/frame) | 8,785 | 9,253 | 9,221 | 8,826 |
| Bands (ms/frame) | 1,025 | 1,103 | 1,081 | 1,105 |
| Compose (ms/frame) | 11,891 | 12,460 | 11,796 | 13,335 |
| Compose total (ms) | 10166,642 | 10653,441 | 10085,185 | 11401,660 |
| Effect state (ms/frame) | 0,133 | 0,319 | 0,122 | 0,268 |
| Spectrum state (ms/frame) | 0,465 | 0,719 | 0,472 | 0,638 |
| Canvas setup (ms/frame) | 6,251 | n/a | 5,754 | n/a |
| Spectrum bars (ms/frame) | 4,915 | n/a | 5,328 | n/a |
| Encoder send (ms/frame) | 9,447 | 7,897 | 8,989 | 8,991 |
| Encoder write (ms/call) | 8,877 | 7,334 | 8,849 | 8,829 |
| Encoder drain (ms) | 62,624 | 52,160 | 102,851 | 90,933 |
| Output MP4 (bytes) | 5061951 | 5067874 | 4334511 | 4332869 |

| GPU stage | B2 total ms / mean ms | C2 total ms / mean ms |
|---|---:|---:|
| gpu-compose | 9709,731 / 11,356 | 10564,675 / 12,356 |
| gpu-init (1 call) | 22,584 / 22,584 | 22,612 / 22,612 |
| gpu-resources | 3,545 / 0,004 | 3,526 / 0,004 |
| gpu-geometry | 164,831 / 0,193 | 167,482 / 0,196 |
| gpu-upload-submit | 4793,766 / 5,607 | 5012,375 / 5,862 |
| gpu-draw-submit | 107,361 / 0,126 | 117,417 / 0,137 |
| gpu-copy-map | 2747,104 / 3,213 | 2967,327 / 3,471 |
| gpu-cpu-copy | 1820,977 / 2,130 | 2224,343 / 2,602 |

- B1/C1 CPU default, CPU fast 855, GPU 0, adapter not initialized. B2/C2 opt-in, adapter Intel(R) UHD Graphics 730, candidates/attempted/success 855/855/855, failed/skipped/ineligible 0; partition GPU 855, direct/CPU fast/CPU reference 0. Resources builds/reuses 1/854. Logical upload/readback 7091712000/7091712000 B mỗi bài GPU (~14,18 GB hai chiều, không phải đo RAM/PCIe). GPU accounting PASS và Profile accounting PASS cả bốn.
- Cả bốn: scheduled 855, raw 851, held 4, recovery 0, decoder starts 1, receive fresh 2/reused 849; decoder bytes 7058534400, encoder bytes 7091712000, PCM calls 855/7002496 B. CPU outputs trùng kích thước lịch sử. GPU output B tăng 5923 bytes (~0,117%), C giảm 1642 bytes (~0,038%); không suy ra chất lượng/pixel parity từ kích thước. Validation off nên chưa xác nhận màu/AA/alpha/chất lượng; chưa có D–G hay A bypass mới. Test tự động chưa chạy.
- B2 total giảm 0,46 s (-1,69%), chủ yếu do encoder-send giảm 1,550 ms/frame (khoảng 1,33 s); Compose tăng 0,569 ms/frame (+4,79%). C2 total tăng 1,00 s (+3,69%), Compose tăng 1,539 ms/frame (+13,05%), encoder-send gần như không đổi. Cả hai GPU không đạt mục tiêu compose <=8 ms hoặc total <=23 s. Một lượt mỗi mode, không khẳng định chênh lệch nhỏ có ý nghĩa thống kê; dùng CPU/GPU cùng build làm đối chứng chính, không trộn mốc lịch sử sau driver.
- Upload + copy-map + CPU copy chiếm B2 9361,847/9709,731 ms (96,42%; 10,950 ms/frame), C2 10204,045/10564,675 ms (96,59%; 11,935 ms/frame). Đây là chi phí wall-time bao gồm đồng bộ/driver/chờ GPU, không phải riêng băng thông hoặc shader execution. Draw submit chỉ đo CPU; Map có thể chờ cả công việc trước đó. Không quy toàn bộ chi phí cho RAM hoặc driver. GPU init/resource reuse không phải nút thắt đáng kể trong mẫu này.
- Kết luận: prototype xác nhận khả năng chạy D3D11 hardware và accounting trên máy đích; không nghiệm thu tối ưu tốc độ. Không cần validation/D–G đầy đủ nếu không chọn đường GPU này. Giữ lịch sử nhánh và CPU mặc định, không merge main.

### 11.5. Hướng tiếp theo và khôi phục
- Khuyến nghị kết thúc thử nghiệm full-frame GPU upload/readback ở kiến trúc FFmpeg stdin hiện tại, không tăng ring/thread/queue hoặc chuyển toàn bộ hiệu ứng sang GPU khi chưa có lợi ích. Direct GPU-to-encoder là hướng kiến trúc khác, không có sẵn trong đường raw RGBA pipe; chưa triển khai, không hứa tăng tốc. GPU Preview giữ nguyên.
- Khuyến nghị dùng CPU mode WFS_EXPORT_GPU_BARS=0, WFS_EXPORT_GPU_VALIDATE=0 trong QC ngay lập tức. Để trở về đúng baseline nghiệm thu 50c6db8, ghi đè 4 file root đã xác minh tồn tại:
  - [CMakeLists.txt](https://github.com/Huytrhg/WaveformStudio/raw/50c6db8c5b0f4d81e21f1730217873de918e8a9f/CMakeLists.txt)
  - [timelineexport.cpp](https://github.com/Huytrhg/WaveformStudio/raw/50c6db8c5b0f4d81e21f1730217873de918e8a9f/timelineexport.cpp)
  - [timelineexportframes.h](https://github.com/Huytrhg/WaveformStudio/raw/50c6db8c5b0f4d81e21f1730217873de918e8a9f/timelineexportframes.h)
  - [timelineexportprofile.h](https://github.com/Huytrhg/WaveformStudio/raw/50c6db8c5b0f4d81e21f1730217873de918e8a9f/timelineexportprofile.h)
  - Xóa file mới timelineexportgpu.h (không còn được include); nếu đã cập nhật test thì khôi phục tests/project/CMakeLists.txt và tst_timeline_export_frames.cpp ở baseline. timelineexportprocess.h không đổi ở 3.5b. Reconfigure/Clean/Rebuild, marker OPT-3.3a, không còn OPT-3.5b. Chưa thực hiện rollback trên máy người dùng.
- Hướng thiết kế OPT-3.5c — CPU Canvas & Pixel Format Analysis (đã triển khai ứng viên, xem mục 12): tách canvas-setup thành allocation/detach, row copy và QPainter begin/setup; đo chi phí thực trên RGBA8888 so với format raster phù hợp (ví dụ ARGB32 premultiplied với ảnh opaque; BGRA trên little-endian nếu thay đổi transport), tính đủ conversion nếu cần, dùng microbench/CPU reference parity trước khi đụng decoder/encoder. Không tự đổi raw pixel format, không paint vào borrowed decoder/held data, không bỏ effect state. Chỉ thử prototype nếu có bằng chứng tiết kiệm toàn pipeline; nếu không, chuyển OPT-3.6 final regression. Nếu người dùng muốn tiếp tục nghiên cứu GPU, giảm dữ liệu bằng overlay/ROI là giả thuyết riêng cần đo và bảo toàn blending, không mặc định hiệu quả. Người dùng đã đồng ý OPT-3.5c; ứng viên chỉ đo/phân tích trên baseline 50c6db8, chưa đổi format production, xem mục 12.
- Không cần bắt người dùng đo lại bốn profile ngay; khi cần khẳng định mức chênh lệch nhỏ, lặp 3 lượt mỗi mode trên cùng máy/project, median và cùng cấu hình Debug/Release, driver, nguồn. Baseline nghiệm thu vẫn 50c6db8, driver mới giữ nguyên.

## 12. OPT-3.5c — CPU Canvas & Pixel Format Analysis (03/12/2026)

### 12.1. Ứng viên bàn giao
- Người dùng đồng ý triển khai. Baseline nghiệm thu `50c6db8c5b0f4d81e21f1730217873de918e8a9f`, nhánh riêng `delivery/opt3.5c-cpu-canvas-analysis`, commit bàn giao `915e218a74fc8924a440849f128c214faeabfe9f`. Compare đã xác nhận ahead 8, behind 0, merge-base đúng baseline; 7 file thay đổi (5 runtime, 2 test). Không kế thừa 3.4a/b hoặc 3.5b, không merge main.
- `ce6e418`: thêm Stage::CanvasStorage/CanvasCopy/CanvasFill/PainterBegin/CanvasAnalysis vào Recorder.
- `3c9c0cc`: header CanvasFormatAnalysis, đối chứng 4 định dạng trên frame Bars thực tế, lấy mẫu, đo cả input/output convert và so pixel.
- `58053b2`: tách Canvas trong FrameComposer, counters allocation/reuse/copy bytes, probe cùng layer đã evaluate sau PainterEnd, không thay ảnh production hoặc tiến state lần nữa.
- `0f3596c`: tích hợp WFS_EXPORT_CANVAS_ANALYSIS=1, summary/accounting và ghi rõ overhead; default off.
- `67478ce`: CMake root liệt kê header mới; `10a06db`: Qt fixture kiểm tra ownership, nested counters, pixel/control parity, alpha guard; `a1570b4`: include tường minh và timing boundary; `915e218`: test profiler scope conservation.
- Bàn giao chỉ 5 file root, đã fetch xác minh đúng commit:
  - [timelineexportcanvasanalysis.h](https://github.com/Huytrhg/WaveformStudio/raw/915e218a74fc8924a440849f128c214faeabfe9f/timelineexportcanvasanalysis.h) (file mới)
  - [timelineexportframes.h](https://github.com/Huytrhg/WaveformStudio/raw/915e218a74fc8924a440849f128c214faeabfe9f/timelineexportframes.h)
  - [timelineexport.cpp](https://github.com/Huytrhg/WaveformStudio/raw/915e218a74fc8924a440849f128c214faeabfe9f/timelineexport.cpp)
  - [timelineexportprofile.h](https://github.com/Huytrhg/WaveformStudio/raw/915e218a74fc8924a440849f128c214faeabfe9f/timelineexportprofile.h)
  - [CMakeLists.txt](https://github.com/Huytrhg/WaveformStudio/raw/915e218a74fc8924a440849f128c214faeabfe9f/CMakeLists.txt)
- Ghi đè 4 file hiện có và thêm header mới. Nếu vẫn ở 3.5b, CMake mới đã loại timelineexportgpu.h khỏi target, timelineexport.cpp/frames/profile đã thay đường GPU prototype bằng code phân tích CPU; có thể xóa timelineexportgpu.h cũ. Không thay timelineexportprocess.h, mainwindow.cpp, gpurenderer.*, Preview/Playback, Decoder/Encoder FFmpeg args, PCM, verifier, QSaveFile. Nếu đã tự sửa test theo 3.5b, khi build test cần khôi phục tests/project/CMakeLists.txt baseline và dùng 2 file test mới ở commit 3.5c; user chỉ cần file runtime cho app.
- Test độc lập C++: môi trường Linux có g++, không có Qt6 development (qmake/pkg-config); DNS raw.githubusercontent.com không truy cập được từ container. Đã chép nội dung 2 file từ GitHub connector, kiểm tra git hash-object khớp blob timelineexportprofile.h `16b190ced9662f1f1f758a1aff790ec129a5631c` và tests/project/test_export_profile.cpp `379409c1d51a85c0b4ae61bcf2359120140e515a`, build g++ -std=c++17 -O2 -Wall -Wextra -pedantic và chạy: **PASS 30014 export profiling checks**. Đây chỉ là test Recorder không phụ thuộc Qt, không phải build/test toàn ứng dụng. Qt fixture tst_timeline_export_frames.cpp đã viết nhưng chưa chạy. Không có Actions push run tại commit bàn giao. Chưa xác nhận runtime build, pixel parity hoặc hiệu năng trên Windows.

### 12.2. Đo chi phí CPU Canvas (luôn bật ở build phân tích)
- Giữ production QImage::Format_RGBA8888, opaque Direct Path, owned reusable canvas và reference QPainter như OPT-3.3a/3.2. Không paint lên borrowed decoder/held frame. Thêm kiểm tra p.isActive() để báo lỗi nếu painter không bắt đầu được. Không tối ưu copy/định dạng thực tế ở vòng này.
- Stage canvas-setup vẫn là inclusive scope chứa canvas-storage (kiểm tra độc quyền/cấp phát/reuse), canvas-row-copy (row memcpy + truy cập scanLine/counters ở fast path), canvas-fill (fill black ở reference), painter-begin-setup (QPainter constructor/hints/canvas rect/isActive), và self. Không phải đo riêng malloc/physical memory bandwidth; cấp phát có thể lazy first-touch, CPU cost của copy có cả truy cập dòng. painter-end vẫn stage riêng. Không cộng các Total lồng nhau.
- Marker: OPT-3.5c | Canvas allocations: ... | reused: ... | row copy logical bytes: ...; Canvas accounting PASS khi allocation+reuse = canvas frames (scheduled-direct), canvas/storage/begin/end call = canvas frames; row-copy calls=fast, fill=canvas-fast, logical copy bytes=fast*width*height*4; child + self conservation; canvas-format-analysis calls=selected, selected<=eligible<=fast. Profile accounting cũ tiếp tục PASS.
- B/C benchmark 855 fast frames: kỳ vọng allocations 1/reused 854 nếu output đã giải phóng mỗi vòng, copy 7.091.712.000 byte, row-copy/storage/painter-begin 855 calls, fill 0 (row không xuất hiện), canvas + profile accounting PASS. Không tự coi số lượng allocation chính xác trước runtime. A direct 855: allocations/reuses/bytes=0, không Canvas/Painter hoặc probe.
- Mốc tham chiếu CPU trước 3.5c cùng build 3.5b B1/C1 total 27,20/27,10 s, compose 11,891/11,796 ms/frame, canvas 6,251/5,754, bars 4,915/5,328; lịch sử 50c6db8 sau driver A/B/C 21,92/25,58/27,77 s. Mục tiêu hiện tại là phân rã chi phí, không hứa tăng tốc ngay. Giữ cấu hình build Debug/Release nhất quán khi so.

### 12.3. Phép đo pixel format sampled (opt-in, không đổi production)
- Cơ sở tài liệu Qt 6.12: https://doc.qt.io/qt-6.12/qimage.html và https://doc.qt.io/qt-6/qpainter.html (Raster ưu tiên ARGB32_Premultiplied/RGB32; RGBX8888 và RGBA8888_Premultiplied cũng được tối ưu). Chỉ là cơ sở chọn ứng viên; không suy ra tốc độ thực trên máy đích.
- Bật WFS_EXPORT_CANVAS_ANALYSIS=1 ở Run Environment của Qt Creator; mặc định off. Không cần GPU, không yêu cầu SDK. Probe chỉ khi một active Spectrum Bars, fastBackground opaque RGBA8888, exact-size/DPR1/default transform, 2x2 tới 1920x1080. Lấy tối đa 8 mẫu, ở eligible frames 1,121,...841; mỗi sample kiểm tra alpha=255 thực tế của nguồn và production reference, nếu không opaque hoặc format không hợp lệ thì skip. Direct, gap, transform, nhiều layer/hiệu ứng khác không thử. Giữ source/held buffer bất biến.
- Sau paint production và painter-end, lấy chính WfsTimelineSpectrum::Layer đã evaluate, paint lại trên scratch cho mỗi variant, không evaluate FFT/history thêm và không thay output thực gửi FFmpeg. Thứ tự 4 variants xoay giữa samples. Sample hợp lệ đầu tiên warm-up (quality vẫn tính, timing không tính); với 855 eligible kỳ vọng 8 valid, 7 timed/variant. Bounded memory: 3 reusable RGBA/RGBX/RGBA-premult scratch (3 x 8.294.400 B FHD), tối đa 2 temporary ARGB/RGBA conversion buffers trong variant 4, ngoài production buffers; không phải RAM tổng. Chỉ khi opt-in.
- 4 variant: RGBA8888 control (cùng cách copy/paint hiện tại); RGBX8888 (byte-compatible với opaque RGBA, retag về RGBA, không swap R/B); RGBA8888_Premultiplied (opaque => byte-compatible, retag); ARGB32_Premultiplied (convertToFormat từ RGBA và convertToFormat RGBA sau paint, tính đủ cả hai allocation/conversion; không thử BGRA transport). Các retag chỉ trong scratch, output actual alpha được đối chiếu; production không reinterpret. Với ARM/endian khác ARGB dùng Qt conversion, không assume byte-order.
- Table timing mean ms: storage, input copy/convert, begin, paint, end, output retag/convert, total. Timing excludes pixel comparison và cuối cùng destruction của temporary; ARGB includes both Qt allocating conversions. Probe không phải independent end-to-end benchmark; cache locality, order, sample content, allocations và Debug ảnh hưởng, không suy ra chắc chắn tốc độ pipeline. Stage canvas-format-analysis gồm toàn bộ probe, scan/compare, overhead được cộng vào compose/total, do đó **không dùng total của analysis ON để so tốc độ Export**.
- So normalized RGBA với production trước encode: compared pixels, different pixels (bất kỳ channel), pixels max RGB delta>1, RGB MAE, max RGB channel delta, alpha mismatch. Control phải exact (Canvas analysis control: PASS), sample accounting PASS nếu đủ mẫu/không failure/warm-up excluded. Không yêu cầu variant khác bit-exact khi đo, ghi sai khác và đánh giá trước khi dùng production. Nếu control mismatch, kết quả pixel không hợp lệ cho quyết định; kiểm tra nguyên nhân. Alpha mismatch disqualify candidate; RGB differences cần xem cụ thể; không tự chấp nhận dung sai. Output MP4 vẫn production format; kích thước bằng lịch sử không chứng minh pixel parity.
- Nếu analysis allocation/QPainter/convert/retag lỗi, ghi failed/skip; không dùng scratch làm output. Opt-in có thêm chi phí và Cancel có thể đợi probe xong; không hứa ngắt tức thời. Không dùng timing sample một cách máy móc để extrapolate end-to-end; chỉ chọn hướng đáng nghiên cứu nếu tổng copy+paint+output thấp hơn control rõ rệt (đề xuất sàng lọc >=2 ms/frame, khoảng >=1,71 s/855 frame nếu stage khác không đổi), chất lượng phù hợp; phải prototype production riêng opt-in và benchmark cùng build trước nghiệm thu nếu người dùng đồng ý. Nếu không có ứng viên rõ ràng, xem xét giảm row copy CPU có bảo vệ ownership hoặc chuyển OPT-3.6.

### 12.4. Kế hoạch kiểm thử người dùng (lịch sử)
- Build sau cập nhật 5 file. Qt Creator Projects → Run Settings → Environment, giữ nguyên dòng #WAVEFORM_PREVIEW_NV12_DIRECT=1 nếu có; GPU vars cũ có thể xóa hoặc đặt 0 (không còn được runtime đọc). Không sửa Build Environment; đóng/restart bằng Ctrl+R khi đổi biến; không cần rebuild chỉ vì đổi env. Giữ driver 32.0.101.7092.
- Chế độ phân tích OFF: `WFS_EXPORT_CANVAS_ANALYSIS=0`. Xuất B — Intel QSV + Spectrum Bars, C — libx264 veryfast + Spectrum Bars, cùng project, Full HD 30 FPS quality 23. Gửi 2 profile đầy đủ, marker canvas analysis mode off, Canvas accounting PASS, Profile accounting PASS.
- Chế độ phân tích ON: `WFS_EXPORT_CANVAS_ANALYSIS=1`. Chỉ cần xuất B một lượt (QSV + một Bars, cùng project, không transform/overlay khác) và gửi nguyên profile gồm 2 bảng CanvasFormatAnalysis. Kỳ vọng eligible 855, selected/valid 8/8, skipped 0, each complete 8/timed 7; compared 16.588.800 px/variant, control PASS, sample accounting PASS. Nếu không có mẫu, xem eligibility. A Direct optional chỉ sau khi có kết quả cần đối chiếu; không yêu cầu D–G toàn bộ ở vòng phân tích. Đưa env về 0 sau đo.
- Nếu Build FAIL gửi lỗi compile đầu tiên; nếu Canvas accounting hoặc control FAIL, điều tra trước khi quyết định hướng pixel format. Đã có 3 profile QSV, xem mục 12.5; chưa có libx264 OFF ở ứng viên này. Baseline nghiệm thu vẫn 50c6db8; không tự nghiệm thu hay merge.

### 12.5. Kết quả phân tích runtime OPT-3.5c (03/12/2026)
Người dùng gửi 3 profile từ ứng viên 915e218, marker OPT-3.5c xác nhận đường phân tích đã chạy; không in SHA runtime độc lập. Windows 11 26H2 x86_64, Qt 6.12.0, nguồn AV1 yuv420p Full HD @30/1, 855 frame, quality 23. Cả 3 profile đều ghi Intel QSV, nv12; profile có nhãn C1 KHÔNG phải libx264. Ghi nhận C1 như lượt QSV OFF thứ hai, không dùng làm benchmark CPU encoder. Build/runtime Export thành công theo profile; Qt test tự động chưa có xác nhận.

| Chỉ số | B1 QSV OFF | C1 theo nhãn (QSV OFF) | B2 QSV ON |
|---|---:|---:|---:|
| Total (s) | 25,44 | 25,47 | 25,74 |
| Render (ms) | 24973,343 | 25064,101 | 25318,463 |
| Overall FPS | 33,60 | 33,57 | 33,22 |
| Real-time | 1,12x | 1,12x | 1,11x |
| Frame mean (ms) | 29,174 | 29,293 | 29,593 |
| P95 frame upper (ms) | 33 | 34 | 34 |
| Frame input (ms/frame) | 8,907 | 9,057 | 9,299 |
| Current bands (ms/frame) | 1,093 | 1,142 | 1,118 |
| Compose (ms/frame) | 11,478 | 11,479 | 11,737 |
| Compose total (ms) | 9813,838 | 9814,119 | 10035,304 |
| Canvas setup (ms/frame) | 5,952 | 5,971 | 5,693 |
| Canvas setup total (ms) | 5088,568 | 5105,187 | 4867,209 |
| Canvas storage (ms/frame) | 0,009 | 0,010 | 0,010 |
| Canvas storage total (ms) | 7,391 | 8,363 | 8,152 |
| Canvas row copy (ms/frame) | 5,737 | 5,750 | 5,478 |
| Canvas row copy total (ms) | 4905,400 | 4916,190 | 4683,718 |
| Painter begin (ms/frame) | 0,201 | 0,206 | 0,200 |
| Painter begin total (ms) | 171,470 | 176,208 | 170,845 |
| Spectrum bars (ms/frame) | 4,806 | 4,777 | 4,810 |
| Encoder send (ms/frame) | 7,631 | 7,549 | 7,375 |
| Encoder write (ms/call) | 7,010 | 7,018 | 6,885 |
| Canvas-format-analysis (total ms) | 0 | 0 | 328,156 |

- Cả 3: Canvas allocations 1/reused 854, canvas row copy 7091712000 logical B; direct 0, fast 855, reference 0, raw 851, held 4, fresh 2/reused 849, recovery 0, decoder bytes 7058534400, encoder bytes 7091712000, PCM 855 calls/7002496 B, output MP4 5061951 B. Canvas accounting và Profile accounting PASS. Không suy ra bit-exact toàn MP4 từ cùng kích thước.
- Hai lượt OFF total chênh 0,03 s, compose gần bằng nhau. B1 row copy 4905,400/5088,568 ms = 96,40% Canvas, 49,98% Compose, 19,64% Render. Lượt OFF thứ hai 4916,190/5105,187 = 96,30% Canvas, 50,09% Compose, 19,61% Render. Đây là wall time của row memcpy + scanLine access/counters, không phải phép đo riêng RAM bandwidth. Storage nhỏ và reuse đúng; Painter Begin ~0,2 ms/frame. Không có bằng chứng cấp phát/QPainter init là nút thắt.
- B1 25,44 s so mốc QSV 50c6db8 sau driver 25,58 s và 3.5b CPU B1 27,20 s; 3.5c là instrumentation, không khẳng định tăng tốc từ thay đổi code. B2 ON thêm probe 328,156 ms, không dùng total/compose ON để so hiệu năng end-to-end.

### 12.6. Kết quả sampled Pixel Format
B2 eligible 855, selected 8, valid 8, skipped 0; mỗi variant complete 8, failed 0, timed 7 (warm-up đầu loại khỏi timing).

| Format | Storage | Input copy/convert | Begin | Paint | End | Output retag/convert | Total mean (ms) |
|---|---:|---:|---:|---:|---:|---:|---:|
| RGBA8888 control | 0,003 | 2,315 | 0,041 | 3,291 | 0,002 | 0,001 | 5,653 |
| RGBX8888 | 0,001 | 1,735 | 0,049 | 3,343 | 0,003 | 0,001 | 5,132 |
| RGBA8888 premultiplied | 0,001 | 1,711 | 0,038 | 3,187 | 0,003 | 0,001 | 4,942 |
| ARGB32 premultiplied | 0,000 | 2,815 | 0,087 | 3,096 | 0,002 | 2,661 | 8,663 |

- Mỗi format so 16588800 pixel: different pixels 0, max channel delta >1 pixels 0, RGB MAE 0, max RGB channel delta 0, alpha mismatch 0. Canvas analysis control PASS và sample accounting PASS. Exact parity trên 8 sampled opaque Bars frames, không chứng minh mọi frame/mode/alpha/transform đều exact. Production RGBA vẫn giữ nguyên, scratch không encode.
- RGBX tiết kiệm 0,521 ms (9,22%) so control; RGBA premultiplied 0,711 ms (12,58%); ARGB32 premultiplied chậm hơn 3,010 ms (53,25%) vì input/output conversions tổng 5,476 ms. Không variant nào đạt ngưỡng sàng lọc >=2 ms/frame. Nếu extrapolate thuần túy, ứng viên tốt nhất tiết kiệm 0,608 s/855 frame, nhưng không coi đó là dự báo đáng tin.
- Chênh lệch input copy RGBA control 2,315 → RGBX 1,735 / RGBA premult 1,711 ms; paint 3,291 → 3,343 / 3,187 ms. Phần lớn chênh lệch total đến từ copy, không phải paint. Cả 3 format byte-compatible cùng kiểu row copy trong probe. Không gán khác biệt copy cho pixel format; cache/order/sampling/build có thể ảnh hưởng. Probe control cũng nhanh hơn đáng kể so production canvas+Bars (B1 10,758 ms), vì probe lặp lại trên cùng source sau production, nên không extrapolate timing sampled trực tiếp sang end-to-end.
- Kết luận OPT-3.5c hoàn thành mục tiêu phân rã và thử format trên QSV/Bars; chưa đủ C libx264 để hoàn tất ma trận benchmark đã đề ra, nhưng không cản trở kết luận về phép thử format. Không đổi production format, không nghiệm thu tăng tốc mới. D–G, Qt test tự động chưa có kết quả; không merge.

### 12.7. Thiết kế hướng cuối trước OPT-3.6
- Khuyến nghị tắt WFS_EXPORT_CANVAS_ANALYSIS=0 trong QC, giữ RGBA8888; không cần chạy lại B1/B2 hay validation GPU. Có thể gửi bổ sung đúng một C OFF (libx264 veryfast, yuv420p) để hoàn thành dữ liệu encoder CPU; không bắt buộc để kết luận pixel format.
- Đề xuất OPT-3.5d — Contiguous Canvas Copy Fast Path, phạm vi thấp rủi ro: thử một memcpy toàn frame khi source và owned canvas cùng size, format RGBA8888, stride chính xác width*4, sizeInBytes đúng width*height*4, không overflow; lấy destination bits/source constBits một lần; giữ row-by-row fallback cho padding/stride khác. Không sửa borrowed decoder/held buffer, không bỏ deep copy bắt buộc, không đổi FFmpeg pixel format/codec, không thread/queue/GPU, không đổi effect order. Đây là thay đổi cách copy, không phải zero-copy. Việc production row copy 5,7 ms so probe 1,7–2,3 ms chỉ cho thấy cần thử đo, chưa xác định nguyên nhân hay chắc chắn memcpy toàn frame nhanh hơn.
- Nếu người dùng đồng ý: xây opt-in contiguous path trên ứng viên instrumentation 915e218 (gốc baseline 50c6db8), CPU row-copy reference mặc định, tắt probe khi benchmark; counter contiguous/row fallback + byte conservation, tests exact pixel parity/retained frame ownership/padded stride/gap/held. So A/B/C same build/mode, ưu tiên B/C 3 lượt mỗi mode lấy median; A Direct không copy, không regression. Đề xuất ngưỡng sàng lọc giảm row copy và total rõ ràng (mục tiêu khoảng >=2 ms/frame, không hứa đạt). Có thể kiểm tra Release riêng nếu cần, không trộn với Debug để quy kết code. Nếu không có cải thiện thực tế, dừng tối ưu và chuyển OPT-3.6 final regression trên baseline đã nghiệm thu; chưa quyết định đưa instrumentation vào baseline chính thức.
- Người dùng đồng ý 3.5d đồng thời gửi bổ sung C libx264 (Analysis ON). Kết quả xem mục 12.8 và ứng viên 3.5d xem mục 13. Baseline nghiệm thu vẫn 50c6db8; driver giữ nguyên.

### 12.8. C1 libx264 bổ sung — Analysis ON (03/12/2026)
- Người dùng gửi C1 đúng encoder libx264 veryfast, yuv420p, quality 23, 1920x1080 @30 FPS, Windows 11 26H2 x86_64, Qt 6.12.0, AV1 nguồn yuv420p @30/1. Marker 3.5c; cùng đường production RGBA. Khác yêu cầu C OFF ban đầu, Analysis đang bật. Lưu riêng, không coi Total là benchmark C OFF hoặc trừ probe rồi suy diễn tương đương OFF.
- Total 29,15 s, 29,34 FPS, realtime 0,98x; render 28638,090 ms, frame mean/P95 33,477/46 ms. Frame input 9,878, current bands 1,219, compose 13,062, canvas setup 6,373, bars 5,302, encoder send 9,249, write 9,043 ms/frame (write per call). Probe overhead 360,448 ms/8 samples. 
- Canvas storage 9,741 ms (0,011/frame), row copy 5237,792 ms (6,126/frame), painter begin 196,278 ms (0,230/frame), canvas total 5449,328 ms; row copy chiếm 96,12% canvas. Allocation/reuse 1/854, background logical bytes 7091712000; Canvas/Profile accounting PASS.
- Scheduled 855, raw 851, held 4, fresh/reused 2/849, recovery 0, direct 0, fast 855, reference 0, decoder bytes 7058534400, encoder bytes 7091712000, PCM calls/bytes 855/7002496, MP4 4334511 B (khớp kích thước lịch sử, không chứng minh bit-exact).
- Probe eligible 855, selected/valid 8/8, skipped 0; mỗi format completed 8, failed 0, timed 7. 

| Format | Storage | Input | Begin | Paint | End | Output | Total mean ms |
|---|---:|---:|---:|---:|---:|---:|---:|
| RGBA8888 control | 0,005 | 2,086 | 0,057 | 3,248 | 0,003 | 0,001 | 5,401 |
| RGBX8888 | 0,002 | 1,823 | 0,052 | 3,295 | 0,003 | 0,001 | 5,177 |
| RGBA8888 premultiplied | 0,002 | 1,832 | 0,046 | 3,143 | 0,004 | 0,002 | 5,028 |
| ARGB32 premultiplied | 0,000 | 3,135 | 0,091 | 3,089 | 0,003 | 3,608 | 9,926 |

- Tất cả 4 variants: 16588800 pixels/variant, different 0, >1 0, RGB MAE 0, max delta 0, alpha mismatch 0; Canvas analysis control/sample accounting PASS. Parity exact trên 8 frame đã lấy mẫu, không khẳng định mọi frame/mode. RGBA premult tốt nhất tiết kiệm 0,373 ms/frame (~6,91%), RGBX 0,224 ms, ARGB premult chậm 4,525 ms. Không đạt 2 ms/frame. Kết luận 3.5c không đổi: bottleneck chính là row copy, không đổi format. Đã hoàn tất dữ liệu chẩn đoán cả hai encoder, vẫn chưa có C OFF tại 3.5c; không cần yêu cầu đo thêm trước 3.5d.

## 13. OPT-3.5d — Contiguous Canvas Copy Fast Path (03/12/2026)

### 13.1. Ứng viên bàn giao
- Người dùng đồng ý triển khai. Base trực tiếp `915e218a74fc8924a440849f128c214faeabfe9f` (3.5c instrumentation), gốc nghiệm thu `50c6db8c5b0f4d81e21f1730217873de918e8a9f`. Nhánh riêng `delivery/opt3.5d-contiguous-canvas-copy`, commit `9ec8d0f90fefeda610ef312d711c4d95128ce671`. Compare so 915e218 ahead 5/behind 0, đúng merge base, 5 file thay đổi gồm 3 runtime và 2 test. So baseline 50c6db8 ahead 13/behind 0, đúng merge base, 7 file khác biệt lũy kế. Không merge main.
- `440c2bb`: đổi tên hiển thị parent CanvasCopy thành canvas-copy, thêm child stages canvas-copy-contiguous và canvas-copy-rows.
- `43e3d99`: bổ sung opt-in trong FrameComposer, kiểm tra kích thước/stride/overflow, chọn whole-frame memcpy hoặc row copy, counters frames/bytes.
- `ef6fc74`: env WFS_EXPORT_CANVAS_CONTIGUOUS_COPY=1, copy accounting, mode/counters/profile; giữ Canvas/Profile accounting hiện có.
- `a3655e1`: test parity năm mode Spectrum, borrowed/retained/held, padded stride, gap/alpha/scale/direct bypass; `9ec8d0f`: test nested profiling conservation.
- Bàn giao đúng 3 file runtime trên bản 915e218, đã xác minh tại commit:
  - [timelineexportframes.h](https://github.com/Huytrhg/WaveformStudio/raw/9ec8d0f90fefeda610ef312d711c4d95128ce671/timelineexportframes.h)
  - [timelineexport.cpp](https://github.com/Huytrhg/WaveformStudio/raw/9ec8d0f90fefeda610ef312d711c4d95128ce671/timelineexport.cpp)
  - [timelineexportprofile.h](https://github.com/Huytrhg/WaveformStudio/raw/9ec8d0f90fefeda610ef312d711c4d95128ce671/timelineexportprofile.h)
  - Không cần thay CMakeLists.txt, timelineexportcanvasanalysis.h, timelineexportprocess.h nếu đã ở 3.5c. Nếu vẫn ở 3.5b/50c6db8, cần cả CMakeLists.txt và timelineexportcanvasanalysis.h từ commit 3.5d (không đổi so 3.5c) để đủ 5 runtime files; xóa header GPU cũ nếu còn. Không đổi Preview/Playback, decoder/encoder args/transport. Tests/project/test_export_profile.cpp và tst_timeline_export_frames.cpp lưu GitHub, không cần tải để build app.
- Test Recorder C++ độc lập: lấy 2 file test đã xác minh hash từ 3.5c, áp đúng thay đổi, xác nhận git hash-object trùng blob timelineexportprofile.h `72b8c50991ab33d5d443e9ab26ff796a95f16191` và tests/project/test_export_profile.cpp `85ca2aa16f4cce7ec4bf24ad7462b95c5da377ca`. Build g++ -std=c++17 -O2 -Wall -Wextra -pedantic -I. và chạy: **PASS 30016 export profiling checks**. Qt6 development không có trong container, chưa build Windows/QImage/Qt test. Không có Actions push run tại commit. Không khẳng định pixel parity hay runtime hiệu năng của 3.5d trước kiểm tra.

### 13.2. Thiết kế thực tế
- CPU row reference mặc định. WFS_EXPORT_CANVAS_CONTIGUOUS_COPY=1 bật candidate; giữ WFS_EXPORT_CANVAS_ANALYSIS=0 khi đo tốc độ. Không thêm UI.
- Giữ eligibility fastBackground của 3.2: source known opaque RGBA8888 đúng kích thước/DPR1/default transform, không AudioZoom/Shake/ExposurePulse; direct bypass trước canvas; reference fill/draw không đổi. Owned canvas allocate/reuse khi exclusive; không mutate borrowed source/held bytes hoặc retained output.
- Kiểm tra width/height dương, width*4 và rowBytes*height không overflow qsizetype, stride >= rowBytes, sizeInBytes/height đủ stride. Invalid layout báo lỗi thay vì truy cập ngoài phạm vi. Chỉ khi cả hai stride==rowBytes, sizeInBytes==frameBytes, opt-in bật mới gọi bits/constBits một lần và memcpy toàn frame. Padded stride hợp lệ hoặc mode off dùng row memcpy như cũ. Không giả định source bên ngoài có backing store lớn hơn QImage contract; decoder vẫn duy trì buffer chính xác. Không zero-copy, không thay pixel format, không tăng buffer/thread. Copy payload vẫn width*height*4 per fast frame.
- Giữ parent Stage::CanvasCopy, tên hiển thị mới canvas-copy (tương đương canvas-row-copy cũ về phạm vi tổng quát, thêm chút kiểm tra/counter); child scopes canvas-copy-contiguous / canvas-copy-rows, có self ở parent, không cộng trùng. Marker 3.5c đổi 'row copy logical bytes' thành 'background copy logical bytes'. 
- Marker 3.5d Canvas copy mode row reference hoặc contiguous opt-in; Contiguous frames, row-copy frames, row fallback frames (=rows nếu opt-in, 0 nếu ref); bytes từng phương thức; Logical memcpy calls (tính từ số frame/height, không phải đo hàm thư viện thực thi); copy accounting PASS nếu partition fast, byte conservation, calls và nested time conservation, Canvas accounting PASS.
- Full HD 855 fast frames: row ref 0 contiguous / 855 rows, fallback 0, logical memcpy 923400; candidate 855 contiguous / 0 rows, fallback 0, logical memcpy 855. Tổng background bytes 7091712000 ở cả hai. A direct 855, copy frames/bytes/calls 0 cả mode. Số này là kỳ vọng, chưa runtime.
- Mức giảm copy cần kiểm chứng: 3.5c QSV OFF 5,737/5,750 ms/frame; libx264 ON 6,126. Probe copy ngắn hơn không chứng minh production giảm bằng contiguous. Giữ ngưỡng sàng lọc khoảng >=2 ms/frame (~1,71 s/855) và cải thiện Total có ý nghĩa, không hứa đạt. Test parity trước encode đã viết cho 5 Spectrum mode, padded row fallback, ownership, gap/alpha/size/transform/direct; chưa chạy Qt.

### 13.3. Kế hoạch kiểm thử người dùng
- Ghi đè đúng ba file trên bản 3.5c, build lại. Qt Creator Projects → Run Settings → Environment. Đóng app và Ctrl+R mỗi lần thay biến, không cần rebuild khi chỉ đổi env. Giữ cùng kit/build Debug như các profile đã đo, driver 32.0.101.7092, source/project/quality 23, 1920x1080 @30 FPS, một Spectrum Bars. Có thể xóa biến GPU cũ; không đổi Preview env.
- Row reference: WFS_EXPORT_CANVAS_ANALYSIS=0, WFS_EXPORT_CANVAS_CONTIGUOUS_COPY=0. Chạy B1 Intel QSV và C1 libx264 veryfast.
- Candidate: WFS_EXPORT_CANVAS_ANALYSIS=0, WFS_EXPORT_CANVAS_CONTIGUOUS_COPY=1. Chạy B2 Intel QSV và C2 libx264 veryfast. Gửi đầy đủ 4 profile, kiểm tra đúng Encoder header và marker OFF, mode. Ưu tiên 1 lượt mỗi case trước; nếu có tín hiệu tăng tốc/biến động, bổ sung 2 lượt mỗi case, lấy median 3 lượt cùng build. A Direct opt-in optional lúc đầu, cần test trước nghiệm thu nếu chọn. Không bắt đo lại C 3.5c OFF, sẽ có đối chứng cùng build 3.5d.
- So sánh Total, canvas-copy inclusive, canvas-copy-rows/contiguous, Compose, Input, Encoder Send, P95, frame/byte/MP4 counts. Mục tiêu copy giảm rõ (~2 ms/frame) và total cải thiện, không chỉ giảm logical calls. Không so analysis ON với OFF, không coi profile accounting là pixel parity. Nếu không có lợi rõ, dừng tối ưu và chuyển OPT-3.6 trên baseline đã nghiệm thu; nếu có lợi, kiểm tra A Direct, D–G, chất lượng/A-V Sync, cancel/re-export, padded/reference và tests Qt nếu có thể. Chưa nghiệm thu 3.5d và chưa chọn instrumentation vào baseline.
- Đã có 4 profile runtime 3.5d, xem mục 13.4–13.5. Chưa nghiệm thu. Baseline nghiệm thu vẫn `50c6db8`. Không đổi main.

### 13.4. Kết quả benchmark OPT-3.5d — vòng 1 (03/12/2026)
- Người dùng gửi đầy đủ 4 profile B1/C1 row reference, B2/C2 contiguous opt-in. Đúng encoder QSV nv12 và libx264 veryfast yuv420p; Analysis OFF cả 4; marker 3.5c/3.5d phù hợp runtime ứng viên 9ec8d0f, không in SHA độc lập. Build/Export thành công theo profile; chưa có xác nhận Qt test tự động. Windows 11 26H2 x86_64, Qt 6.12.0, nguồn AV1 yuv420p Full HD @30/1, export 1920x1080 @30 FPS quality 23. Driver 32.0.101.7092 theo xác nhận trước đó.

| Chỉ số | B1 QSV row | B2 QSV contiguous | C1 x264 row | C2 x264 contiguous |
|---|---:|---:|---:|---:|
| Total (s) | 25,50 | 24,80 | 26,54 | 25,77 |
| Overall FPS | 33,53 | 34,47 | 32,22 | 33,18 |
| Real-time | 1,12x | 1,15x | 1,07x | 1,11x |
| Render total (ms) | 25082,229 | 24401,977 | 26081,269 | 25303,947 |
| Frame mean (ms) | 29,315 | 28,521 | 30,486 | 29,577 |
| Frame P95 upper (ms) | 33 | 33 | 38 | 38 |
| Frame input (ms/frame) | 9,388 | 9,095 | 8,889 | 8,987 |
| Current bands (ms/frame) | 1,145 | 1,136 | 1,081 | 1,154 |
| Compose (ms/frame) | 11,307 | 10,598 | 11,429 | 10,978 |
| Compose total (ms) | 9667,078 | 9061,108 | 9771,948 | 9386,604 |
| Effect state (ms/frame) | 0,192 | 0,179 | 0,114 | 0,160 |
| Canvas setup (ms/frame) | 5,784 | 4,824 | 5,594 | 4,814 |
| Canvas setup total (ms) | 4945,616 | 4124,179 | 4783,114 | 4116,356 |
| Canvas storage (ms/frame) | 0,010 | 0,009 | 0,007 | 0,009 |
| Canvas copy (ms/frame) | 5,576 | 4,534 | 5,386 | 4,539 |
| Canvas copy total (ms) | 4767,477 | 3876,653 | 4604,917 | 3880,835 |
| Canvas copy child (ms/frame) | 5,567 rows | 4,525 contiguous | 5,379 rows | 4,531 contiguous |
| Canvas copy child total (ms) | 4759,692 | 3868,866 | 4598,819 | 3873,662 |
| Canvas copy P95 upper (ms) | 7 | 6 | 7 | 6 |
| Painter begin (ms/frame) | 0,196 | 0,277 | 0,198 | 0,264 |
| Spectrum state (ms/frame) | 0,442 | 0,544 | 0,469 | 0,571 |
| Spectrum bars (ms/frame) | 4,805 | 4,947 | 5,164 | 5,329 |
| Encoder send (ms/frame) | 7,410 | 7,625 | 9,046 | 8,399 |
| Encoder write (ms/call) | 6,875 | 7,047 | 8,930 | 8,223 |
| Encoder send total (ms) | 6335,409 | 6519,331 | 7734,036 | 7180,755 |
| Output MP4 bytes | 5061951 | 5061951 | 4334511 | 4334511 |

- Cả 4: 855 scheduled/video frames, 851 raw, held 4, recovery 0, decoder starts 1, receive fresh/reuse 2/849, direct 0, fast 855, reference 0; Canvas allocations/reuse 1/854; background copy 7091712000 logical bytes; decoder RGBA 7058534400, encoder RGBA 7091712000, PCM calls/bytes 855/7002496. Canvas accounting, copy accounting, Profile accounting PASS cả 4.
- B1/C1: contiguous 0, row 855, fallback 0 (reference mode), contiguous/row bytes 0/7091712000, logical memcpy calls 923400. B2/C2: contiguous 855, row/fallback 0/0, contiguous/row bytes 7091712000/0, logical memcpy calls 855. Giảm 1080 lần logical calls, không giảm payload, không phải đo thực tế số gọi hàm libc hay bandwidth. MP4 size giống đối chứng theo encoder; không khẳng định pixel-exact/hash/A-V sync. Padded fallback chưa chạy runtime; A Direct và D–G chưa báo cáo trên 3.5d.
- B: copy giảm 890,824 ms/855 frame (1,042 ms/frame; 18,69%), Compose giảm 605,970 ms (6,27%), Total giảm 0,70 s (2,75%). Frame input giảm 250,612 ms, encoder send tăng 183,922 ms, painter begin/spectrum state/bars tăng nhẹ. C: copy giảm 724,082 ms (0,847 ms/frame; 15,72%), Compose giảm 385,344 ms (3,94%), Total giảm 0,77 s (2,90%). Frame input tăng 83,069 ms, encoder send giảm 553,281 ms, painter begin/spectrum state/bars tăng nhẹ. Các stage khác biến động, không quy toàn bộ Total improvement cho copy hay suy diễn nguyên nhân riêng.
- So sánh chính là cùng build 3.5d, Analysis OFF. B2/C2 đều nhanh hơn reference và copy P95 giảm 1 ms, frame P95 không đổi. Tín hiệu khả quan ở hai encoder nhưng một lượt mỗi case chưa đủ xác định độ ổn định. Mục tiêu sàng lọc khoảng >=2 ms/frame chưa đạt (1,042/0,847 ms). Không tự hạ ngưỡng nghiệm thu.
- So mốc lịch sử 50c6db8 sau driver: B 25,58 → B2 24,80, C 27,77 → C2 25,77 s; chỉ tham khảo, không dùng để quy toàn bộ cải thiện cho code 3.5d (cùng build đối chứng C1 đã 26,54 s). Giữ dữ liệu lịch sử.

### 13.5. Đánh giá vòng 1 và đề xuất đo lặp (lịch sử)
- OPT-3.5d: Build/Export, route/counters, logical frame/byte accounting PASS trên 4 profile. Hiệu năng có tín hiệu tốt nhưng dưới ngưỡng 2 ms/frame và chưa có repeated median. Chưa nghiệm thu runtime. Không tự thay default, merge main hoặc cập nhật baseline.
- Khuyến nghị giữ đúng ứng viên 9ec8d0f, không sửa thêm mã nguồn hay mở hướng kiến trúc mới. Theo kế hoạch 13.3, do đã có tín hiệu tăng tốc, đo bổ sung 2 lượt mỗi case (8 lượt Export), cùng kit/build Debug, driver, source/project, 1080p30 quality 23, Analysis OFF; alternation row/contiguous và đảo thứ tự mỗi vòng nếu thuận tiện. Tính median 3 lần cho từng case/metric (gồm lượt đã nhận), kiểm tra độ dao động và counters. Gửi đầy đủ profile, không cần build lại, không cần chạy lại analysis/GPU. Nếu người dùng không muốn đo thêm, có thể kết thúc tối ưu và chuyển OPT-3.6 trên baseline đã nghiệm thu.
- Nếu kết quả lặp xác nhận lợi ích nhỏ nhưng ổn định và người dùng đồng ý chấp nhận mức thấp hơn mục tiêu ban đầu, cân nhắc đưa 3.5d vào ứng viên final regression (không tự hạ tiêu chí); kiểm tra A Direct, D1–D3, E, F hình ảnh/A-V sync, G Cancel/re-export, fallback/reference và Qt parity tests nếu chạy được trước nghiệm thu. Nếu không cải thiện rõ hoặc chất lượng không đạt, giữ baseline 50c6db8. Không cần D–G đầy đủ ngay khi chưa quyết định.
- Lượt nhận profile chỉ cập nhật tài liệu, không đổi runtime. Baseline nghiệm thu vẫn 50c6db8, driver giữ nguyên; chờ kết quả lặp hoặc quyết định của người dùng.

### 13.6. Kết quả benchmark OPT-3.5d — đủ 12 lượt (03/12/2026)
- Người dùng gửi thêm 8 profile lần 2/3, đủ 3 lần mỗi cấu hình kể cả vòng 1 ở mục 13.4. Đã đọc và parse trực tiếp file Pasted text.txt, kiểm tra đủ 8 nhãn và encoder/mode, 1080p30, quality 23, Analysis OFF. Cùng marker 3.5d, Qt 6.12.0, Windows 11 26H2 x86_64, AV1 yuv420p @30/1. Driver/build theo cấu hình đã thống nhất, không có log SHA/driver/build-type độc lập trong profile. Không có lượt nào bị loại.

| Profile | Total lần 1 (s) | Lần 2 (s) | Lần 3 (s) | Median (s) | Min–max (s) |
|---|---:|---:|---:|---:|---:|
| B1 QSV row | 25,50 | 25,73 | 25,38 | 25,50 | 25,38–25,73 |
| B2 QSV contiguous | 24,80 | 24,77 | 24,52 | 24,77 | 24,52–24,80 |
| C1 x264 row | 26,54 | 26,37 | 25,96 | 26,37 | 25,96–26,54 |
| C2 x264 contiguous | 25,77 | 24,92 | 25,09 | 25,09 | 24,92–25,77 |

| Profile | Canvas copy lần 1 (ms/frame) | Lần 2 | Lần 3 | Median |
|---|---:|---:|---:|---:|
| B1 | 5,576 | 5,636 | 5,702 | 5,636 |
| B2 | 4,534 | 4,303 | 4,549 | 4,534 |
| C1 | 5,386 | 5,775 | 5,525 | 5,525 |
| C2 | 4,539 | 4,316 | 4,280 | 4,316 |

| Chỉ số từng lượt mới | B1-2 | B1-3 | B2-2 | B2-3 | C1-2 | C1-3 | C2-2 | C2-3 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Overall FPS | 33,23 | 33,69 | 34,51 | 34,87 | 32,42 | 32,93 | 34,32 | 34,08 |
| Frame mean ms | 29,599 | 29,189 | 28,480 | 28,186 | 30,301 | 29,812 | 28,588 | 28,783 |
| Frame P95 upper ms | 34 | 34 | 33 | 32 | 38 | 36 | 34 | 35 |
| Frame input mean ms | 9,458 | 9,189 | 9,375 | 8,913 | 8,646 | 8,983 | 8,972 | 9,123 |
| Current bands mean ms | 1,146 | 1,116 | 1,146 | 1,208 | 1,086 | 1,199 | 1,158 | 1,165 |
| Compose mean ms | 11,419 | 11,392 | 10,343 | 10,500 | 11,810 | 11,496 | 10,536 | 10,507 |
| Canvas setup mean ms | 5,852 | 5,916 | 4,605 | 4,844 | 5,998 | 5,744 | 4,581 | 4,548 |
| Canvas copy total ms | 4819,053 | 4875,507 | 3679,109 | 3889,034 | 4937,623 | 4723,718 | 3689,861 | 3659,495 |
| Canvas copy P95 upper ms | 7 | 7 | 5 | 6 | 7 | 7 | 6 | 6 |
| Painter begin mean ms | 0,203 | 0,202 | 0,290 | 0,282 | 0,211 | 0,208 | 0,253 | 0,256 |
| Spectrum Bars mean ms | 4,831 | 4,758 | 4,920 | 4,865 | 5,109 | 5,012 | 5,153 | 5,158 |
| Encoder send mean ms | 7,510 | 7,428 | 7,550 | 7,498 | 8,718 | 8,075 | 7,851 | 7,918 |

| Median độc lập từng chỉ số (3 lượt/case) | B1 | B2 | C1 | C2 |
|---|---:|---:|---:|---:|
| Total s | 25,50 | 24,77 | 26,37 | 25,09 |
| Overall FPS | 33,53 | 34,51 | 32,42 | 34,08 |
| Real-time | 1,12x | 1,15x | 1,08x | 1,14x |
| Frame mean ms | 29,315 | 28,480 | 30,301 | 28,783 |
| Frame P95 upper ms | 34 | 33 | 38 | 35 |
| Frame input mean ms | 9,388 | 9,095 | 8,889 | 8,987 |
| Current bands mean ms | 1,145 | 1,146 | 1,086 | 1,158 |
| Compose mean ms | 11,392 | 10,500 | 11,496 | 10,536 |
| Canvas setup mean ms | 5,852 | 4,824 | 5,744 | 4,581 |
| Canvas copy mean ms | 5,636 | 4,534 | 5,525 | 4,316 |
| Canvas copy total ms | 4819,053 | 3876,653 | 4723,718 | 3689,861 |
| Canvas copy P95 upper ms | 7 | 6 | 7 | 6 |
| Painter begin mean ms | 0,202 | 0,282 | 0,208 | 0,256 |
| Spectrum bars mean ms | 4,805 | 4,920 | 5,109 | 5,158 |
| Encoder send mean ms | 7,428 | 7,550 | 8,718 | 7,918 |

- Median độc lập từng metric, không phải mọi metric thuộc cùng lượt và không cộng các median lồng nhau. QSV: Total giảm 0,73 s (2,86%), copy giảm 1,102 ms/frame (19,55%; total copy median giảm 942,400 ms), Compose giảm 0,892 ms/frame (7,83%). libx264: Total giảm 1,28 s (4,85%), copy giảm 1,209 ms/frame (21,88%; total copy median giảm 1033,857 ms), Compose giảm 0,960 ms/frame (8,35%). Frame P95 median giảm 34→33 và 38→35 ms; copy P95 median 7→6 cả hai.
- Mọi lượt contiguous nhanh hơn mọi lượt row của cùng encoder trong 12 mẫu: worst candidate vs best ref còn nhanh hơn 0,58 s QSV và 0,19 s libx264. Khoảng dao động max-min QSV row/contiguous 0,35/0,28 s; x264 0,58/0,85 s. Số mẫu nhỏ, không khẳng định ý nghĩa thống kê hay hiệu quả ở mọi workload. Encoder send median QSV tăng 0,122 ms/frame, x264 giảm 0,800 ms/frame; các stage khác cũng biến động. Không quy toàn bộ Total improvement cho riêng copy.
- Cả 12: Canvas accounting PASS, copy accounting PASS, Profile accounting PASS; scheduled 855, raw 851, held 4, recovery 0, direct 0, fast 855, reference 0, receive fresh/reuse 2/849, canvas allocations/reuse 1/854, background logical copy 7091712000 B, decoder bytes 7058534400, encoder bytes 7091712000, PCM calls/bytes 855/7002496. Row mode 0 contiguous/855 rows, logical memcpy 923400; contiguous mode 855 contiguous/0 rows, no fallback, logical memcpy 855. MP4 sizes B 5061951, C 4334511 không đổi giữa modes/lượt; không chứng minh bit-exact/quality/A-V sync. Qt test tự động, A Direct, padded fallback, D–G chưa có kết quả mới.
- Kết luận: hoàn tất benchmark lặp theo kế hoạch. Lợi ích rõ trong mẫu đo và nhất quán ở cả hai encoder; ngưỡng sàng lọc ~2 ms/frame vẫn chưa đạt. Không cần thêm lượt benchmark B/C cùng project ở vòng này.

### 13.7. Đề xuất sau benchmark lặp (đã được người dùng đồng ý)
- Khuyến nghị dừng nghiên cứu tối ưu mới và giữ ứng viên `9ec8d0f` cho OPT-3.6 — Export Regression & Final Acceptance, nếu người dùng chấp thuận mức giảm 1,102/1,209 ms/frame và 2,86%/4,85% Total thấp hơn mục tiêu ban đầu. Không tự sửa tiêu chí, không coi đã nghiệm thu. Lý do: thay đổi copy nhỏ, không thêm thread/GPU/buffer, giữ byte layout/CPU fallback, 12/12 accounting PASS. Row reference vẫn default trong ứng viên; chưa bật contiguous mặc định.
- Không cần tải file mới/Rebuild ở lượt nhận profile. Khi người dùng đồng ý bắt đầu OPT-3.6, xác lập ứng viên 9ec8d0f với env WFS_EXPORT_CANVAS_ANALYSIS=0 và WFS_EXPORT_CANVAS_CONTIGUOUS_COPY=1, kiểm tra A QSV Direct (855 direct, copy 0, accounting PASS), D1 nhiều clip/trim, D2 gap, D3 tail/held, E transform/effects/reference fallback, F hình ảnh/audio/A-V sync cho cả QSV và libx264, G1 cancel/G2 re-export, Preview/Playback smoke. Qt tests nếu có thể (pixel parity cả năm Spectrum modes, padded stride fallback, borrowed/retained/held ownership). Không tuyên bố padded stride runtime PASS nếu chỉ xuất clip thông thường. B/C median đã có, không yêu cầu lặp lại nếu không đổi build/config. Nếu candidate regression FAIL thì xử lý/rollback; nếu PASS, mới đề xuất default/đóng gói final và nghiệm thu theo phê duyệt người dùng. Chưa triển khai OPT-3.6.
- Baseline nghiệm thu vẫn `50c6db8`, không merge main. Lượt này chỉ cập nhật HANDOVER.md, không chỉnh runtime. Nếu người dùng không chấp nhận lợi ích thấp hơn mục tiêu, chuyển OPT-3.6 với baseline 50c6db8 thay vì 9ec8d0f.

## 14. OPT-3.6 — Export Regression & Final Acceptance (03/12/2026)

### 14.1. Quyết định và ứng viên
- Sau đề xuất giữ 3.5d và chuyển OPT-3.6, người dùng trả lời "OK bạn". Ghi nhận đồng ý chấp nhận mức cải thiện nhỏ hơn ngưỡng sàng lọc 2 ms/frame và tiến hành kiểm thử hồi quy; KHÔNG phải xác nhận nghiệm thu chức năng hoặc đồng ý merge main.
- Ứng viên runtime cố định `9ec8d0f90fefeda610ef312d711c4d95128ce671` trên `delivery/opt3.5d-contiguous-canvas-copy`. Baseline nghiệm thu vẫn `50c6db8c5b0f4d81e21f1730217873de918e8a9f`. Giữ driver Intel 32.0.101.7092 và cùng môi trường benchmark. Không sửa runtime, không tạo nhánh mới, không phát hành thêm file, không cần rebuild nếu đang ở đúng ứng viên.
- Qt Creator Run Settings → Environment: WFS_EXPORT_CANVAS_ANALYSIS=0; WFS_EXPORT_CANVAS_CONTIGUOUS_COPY=1. Đóng/chạy lại app nếu thay đổi env. Row reference vẫn default khi không opt-in; chưa đổi default.
- B/C đã có đủ 12 profile: median QSV 24,77 s và x264 25,09 s khi contiguous, giảm 2,86%/4,85% so đối chứng cùng build. Canvas copy giảm 1,102/1,209 ms/frame, chưa đạt mục tiêu ban đầu; người dùng đồng ý chuyển nghiệm thu. Không yêu cầu benchmark B/C thêm trên cùng build nếu không có thay đổi hoặc bất thường.

### 14.2. Checklist runtime — kế hoạch đã hoàn thành
Dùng bản sao project để không ảnh hưởng dự án gốc. A giữ nguyên benchmark nguồn 855 frame 1080p30 quality 23, QSV, tắt toàn bộ hiệu ứng, transform mặc định. D–F có thể gộp trong một project test ngắn nhiều đoạn và xuất bằng cả QSV/libx264; không bắt buộc mỗi mục một lượt export. So với timeline/Preview hoặc row reference nếu nghi ngờ; đánh giá cả file đã encode bằng trình phát độc lập.

| Mã | Cách kiểm tra | Điều kiện PASS |
|---|---|---|
| A | QSV Direct, cùng project benchmark nhưng bỏ/tắt hiệu ứng | Export đúng, direct 855/855, fast/reference 0, contiguous/row/copy bytes/calls 0; Canvas/copy/Profile accounting PASS. Gửi full profile; so thời gian với mốc 21,92 s sau driver, nếu biến động lớn thì kiểm tra lại, không áp ngưỡng mới tùy ý. |
| D1 | Nhiều clip video nối tiếp, trim đầu/cuối và audio tương ứng | Đúng thứ tự/nội dung/thời lượng, không lặp/mất frame bất thường ở điểm nối; A/V đúng. |
| D2 | Khoảng trống giữa clip video (giữ audio nếu cần) | Nền đen tại gap nếu không có overlay, không giữ nhầm ảnh clip trước; thời lượng/audio timeline đúng. |
| D3 | Trim sát cuối nguồn và tình huống held frame đã từng kiểm tra | Không hình rác, không lấy nhầm ảnh sang clip tiếp; held đúng khi thiếu raw frame. Mốc 4 held chỉ áp dụng đúng benchmark cũ, không bắt buộc mọi project. |
| E1 | Scale/Position/Rotation khác mặc định | Đúng hình học, reference canvas xuất hiện ở frame không eligible. |
| E2 | Audio Zoom/Shake/Exposure Pulse, thử từng hiệu ứng | Đúng nhịp, không nhảy/lệch, reference canvas thay vì fast background ở frame active. |
| E3 | Bars, Lines, Circular, Filled, Dancing Particles; thêm Bokeh/Rain Glass/Particles/Glow nếu có trong project test | Hình ảnh đúng trạng thái/hiệu ứng; fast background/contiguous chỉ ở frame đủ điều kiện. Không tự coi padded fallback đã chạy từ clip thông thường. |
| F1 | Mở file xuất QSV và libx264 từ test D/E | Đúng màu/hình học/hiệu ứng, không nhấp nháy/frame cũ bất thường; không suy ra pixel-exact từ kích thước MP4. |
| F2 | Nghe và xem đầu/giữa/cuối video, điểm nối/gap; cả hai encoder | Audio đầy đủ, không lệch A/V tích lũy hoặc mất âm thanh ngoài chủ ý. |
| G1 | Cancel khi render/export đang chạy | Hủy đúng, UI trở lại bình thường, không để output hoàn chỉnh giả/ghi đè file đích cũ không mong muốn; không treo/crash. |
| G2 | Export lại sau Cancel | Export hoàn tất, file mở được, accounting PASS, không ảnh hưởng lần trước. |
| H | Preview GPU và Playback sau Export/Cancel | Hình và hiệu ứng đúng, video/audio phát bình thường, seek/trim cơ bản không hồi quy. |

- D–F: kiểm tra marker 3.5d contiguous opt-in, analysis off, Canvas/copy/Profile accounting PASS cho các lượt Export hoàn tất. Với gap/transform/effects có reference, không buộc fast/contiguous bằng total; direct + fast + reference = scheduled; contiguous + rows = fast; byte conservation. Nếu có lỗi gửi case, project settings/ảnh/log/full profile; không chốt PASS chung khi có case FAIL/N/A.
- Kiểm thử tự động: Recorder C++ PASS 30016 checks từ 3.5d; Qt test đã viết nhưng chưa chạy (contiguousCopyParityAndFallback: 5 Spectrum modes, retained/held/source ownership, padded stride, direct/reference/gap/alpha/scale). Nếu có điều kiện chạy test Qt trên Windows, lưu kết quả thật. Runtime smoke không thay thế pixel parity/padded stride tests; trường hợp chưa kiểm tra ghi NOT RUN, không khai PASS. Không bắt buộc yêu cầu người dùng cài thêm tool ở vòng runtime.
- Chỉ khi A/D–H và accounting đạt, xem xét tình trạng test chưa chạy và quyết định nghiệm thu với người dùng; nếu chấp thuận default contiguous thì tạo commit final riêng, giữ row-reference override và analysis mặc định off, kiểm tra lại build/default + smoke. Không tự bật default hay cập nhật baseline trước quyết định. Nếu FAIL, điều tra trên ứng viên và sửa phạm vi hẹp hoặc rollback 50c6db8. Không triển khai thêm tối ưu mới ở giai đoạn này.
- Trạng thái: A có profile PASS (mục 14.3); người dùng xác nhận D–H 11/11 PASS (mục 14.4). Chờ quyết định đóng gói final. Không sửa runtime trong lượt nhận kết quả.

### 14.3. Kết quả A — QSV Direct Path (03/12/2026)
- Người dùng gửi profile A trên đường xử lý OPT-3.5d contiguous opt-in, Analysis OFF; marker phù hợp ứng viên 9ec8d0f, không có SHA runtime độc lập. Windows 11 26H2 x86_64, Qt 6.12.0, AV1 nguồn yuv420p 1920x1080 @30/1, Intel QSV output nv12, 1080p30 quality 23. Driver theo cấu hình đã thống nhất.

| Chỉ số | A baseline 50c6db8 sau cập nhật driver | A ứng viên 9ec8d0f |
|---|---:|---:|
| Total (s) | 21,92 | 21,74 |
| Overall FPS | 39,00 | 39,33 |
| Real-time | 1,30x | 1,31x |
| Render/encode (s) | 21,52 | 21,33 |
| Frame mean (ms) | 25,146 | 24,923 |
| Frame P95 upper (ms) | 29 | 30 |
| Frame input (ms/frame) | 9,400 | 11,176 |
| Current bands (ms/frame) | 0,033 | 0,040 |
| Compose (ms/frame) | 0,031 | 0,039 |
| Encoder send (ms/frame) | 15,644 | 13,607 |
| Output MP4 bytes | 4152606 | 4152606 |

- A ứng viên: render 21326,863 ms, frame 21309,371 ms/855, input 9555,063 ms, decoder-read 9508,729 ms/852 calls, current-bands 34,440 ms, compose 33,161 ms, encoder-send 11634,245 ms, encoder-write 11066,811 ms, drain 54,445 ms, verify 43,694 ms. Probe 0,07 s, audio decode 0,09 s, mix 0,14 s, finalize/verify 0,10 s, save 0,01 s.
- Scheduled/video frames 855, gap frames 0, direct 855, fast background/reference 0/0; decoder starts 1, recovery 0, raw frames 851, held 4, receive fresh/reuse 2/849. Canvas allocations/reuses 0/0; background bytes 0; contiguous/row/fallback frames 0/0/0; contiguous/row bytes 0/0; logical memcpy calls 0. Analysis OFF, eligible/selected/valid/skipped 0/0/0/0. Decoder RGBA bytes 7058534400, encoder RGBA bytes 7091712000, mixed PCM read calls/bytes 0/0 (không cần spectrum FFT), output MP4 4152606 B. Canvas accounting, copy accounting, Profile accounting đều PASS.
- A Direct Path **PASS** về routing/accounting và hiệu năng trong lượt đo; contiguous không được gọi ở đường direct. Total giảm 0,18 s (0,82%), frame P95 tăng 1 ms, input tăng 1,776 ms/frame và send giảm 2,037 ms/frame. Không quy mức chênh nhỏ cho contiguous vì không copy và chỉ một lượt mỗi bản. Không suy ra bit-exact hoặc A/V sync từ kích thước MP4. Chưa có đánh giá chất lượng độc lập; F1/F2 vẫn chờ.
- Không cần đo lại A/B/C trên ứng viên cố định nếu không có bất thường. A và B/C benchmark hoàn thành; chờ D1–D3, E1–E3, F1–F2, G1–G2, H theo checklist 14.2 (11 mục). Qt parity/padded stride/ownership tests chưa chạy xác nhận. Giữ WFS_EXPORT_CANVAS_ANALYSIS=0, WFS_EXPORT_CANVAS_CONTIGUOUS_COPY=1; không tải file mới hoặc rebuild. Chưa đổi default, chưa chốt baseline mới, không merge main. Baseline nghiệm thu vẫn 50c6db8.

### 14.4. Kết quả D–H — runtime regression PASS (03/12/2026)
Người dùng báo cáo kết quả OPT-3.6 — Runtime 9ec8d0f:
- D1 — Nhiều clip và Trim: PASS
- D2 — Khoảng trống Timeline: PASS
- D3 — Trim cuối clip và Held Frame: PASS
- E1 — Scale, Position, Rotation: PASS
- E2 — Audio Zoom, Audio Shake, Exposure Pulse: PASS
- E3 — Các chế độ Spectrum và Overlay: PASS
- F1 — Chất lượng hình ảnh: PASS
- F2 — Âm thanh và A/V Sync: PASS
- G1 — Cancel Export: PASS
- G2 — Export lại sau Cancel: PASS
- H — GPU Preview và Playback: PASS
Ghi chú để trống. Mục A trong mẫu báo cáo để trống vì profile A đã gửi/ghi nhận ở mục 14.3, không yêu cầu gửi lại. 11/11 D–H PASS theo báo cáo người dùng; cộng A và B/C đã đo, checklist runtime A–H hoàn thành 14/14. Chưa có profile chi tiết riêng của từng lượt D–H, không suy diễn accounting cho mọi tình huống ngoài các profile đã nhận. Qt test tự động (pixel parity toàn bộ 5 mode, padded stride, ownership fixture) chưa có xác nhận đã chạy; không đánh dấu PASS cho test chưa chạy. Runtime checklist PASS không đồng nghĩa đã chứng minh bit-exact mọi frame hay kiểm thử mọi workload.

### 14.5. Tổng kết và bước đóng gói đề xuất
- Mốc OPT-3.1 (A/B/C): 25,55/70,20/70,31 s. Mốc ứng viên 9ec8d0f: A 21,74 s (1 lượt), B 24,77 s và C 25,09 s (median 3 lượt contiguous). Giảm lần lượt 14,91%/64,72%/64,31% so mốc lịch sử; Windows/driver có khác biệt, không quy toàn bộ lợi ích cho mã nguồn. OPT-3.5d so row reference cùng build: giảm Total B 2,86%, C 4,85%, copy giảm 1,102/1,209 ms/frame; dưới mục tiêu 2 ms/frame ban đầu nhưng người dùng đã đồng ý giữ ở 14.1. A và 12 profile B/C đều accounting PASS; 14/14 mục runtime hoàn tất theo phạm vi đã thống nhất.
- Khuyến nghị kết thúc nghiên cứu OPT-3, chuẩn bị commit final riêng từ đúng 9ec8d0f nếu người dùng đồng ý: bật contiguous mặc định khi biến WFS_EXPORT_CANVAS_CONTIGUOUS_COPY không được đặt; giá trị 0 vẫn chọn row reference, 1 vẫn chọn contiguous; giữ WFS_EXPORT_CANVAS_ANALYSIS mặc định off và chế độ chẩn đoán opt-in, giữ toàn bộ stride/ownership guards, fallback, profiling/counters; không thay đổi codec/transport/Preview. Không thêm tối ưu mới hay xóa đường dự phòng.
- Sau đóng gói, bàn giao đúng file runtime thay đổi, kiểm tra build và smoke A/B/C ở thiết lập mặc định (không cần đo lặp 12 lượt); xác nhận marker/mode và accounting, chất lượng cơ bản. Kiểm tra override row reference 0 và fallback khi có điều kiện. Cân nhắc chạy test Qt nếu môi trường cho phép; nếu không, ghi rõ giới hạn khi nghiệm thu. Chỉ chốt baseline final mới sau khi người dùng xác nhận bản đóng gói. Không merge main nếu chưa có phê duyệt riêng.
- Lượt này chỉ ghi nhận kết quả runtime PASS và cập nhật HANDOVER.md. Không sửa mã nguồn/đổi default, chưa tạo commit final. Baseline nghiệm thu trước đóng gói vẫn 50c6db8; ứng viên hồi quy đã PASS là 9ec8d0f, tiếp tục dùng opt-in=1 trên máy hiện tại. Không cần chạy lại A–H trên đúng bản 9ec8d0f nếu không có bất thường.

## 15. OPT-3 Final — Default Contiguous Copy & Baseline Freeze (03/12/2026)

### 15.1. Bản đóng gói đã bàn giao
- Người dùng yêu cầu triển khai OPT-3 Final. Base trực tiếp `9ec8d0f90fefeda610ef312d711c4d95128ce671` (runtime contiguous opt-in đã PASS 14/14 A–H). Nhánh riêng `delivery/opt3-final`, commit Final `ce50d59f1572edc5d335e9274696955f84a2885c`. GitHub compare xác nhận ahead 1, behind 0, merge-base đúng 9ec8d0f; chỉ 1 file modified, 10 additions/2 deletions. Đã fetch lại nội dung commit và đối chiếu chính xác với ba thay đổi dự kiến, PASS. Không merge main.
- Bàn giao đúng 1 file runtime trên bản 9ec8d0f: [timelineexport.cpp](https://github.com/Huytrhg/WaveformStudio/raw/ce50d59f1572edc5d335e9274696955f84a2885c/timelineexport.cpp) (blob `ad5a691a3784de599aac1d5e2555b92ab45c68d3`). Ghi đè và Rebuild. Không cần thay file khác nếu đã ở 9ec8d0f; nếu bắt đầu từ 50c6db8 thì cần đủ bộ file runtime lũy kế của 3.5c/d (CMakeLists.txt, timelineexportcanvasanalysis.h, timelineexportframes.h, timelineexportprofile.h, timelineexport.cpp tại Final), không đưa GPU/encoder thử nghiệm vào.
- Runtime chỉ đổi chọn chế độ và marker profile trong execute(): nếu !qEnvironmentVariableIsSet("WFS_EXPORT_CANVAS_CONTIGUOUS_COPY") thì contiguous=true mặc định; nếu biến có mặt, giữ quy tắc cũ qEnvironmentVariableIntValue(...)==1 (1 bật, 0 hoặc giá trị rỗng/không hợp lệ theo parser Qt chọn row reference). Không thay default nội bộ constructor FrameComposer; execute() luôn truyền lựa chọn tường minh. WFS_EXPORT_CANVAS_ANALYSIS=1 vẫn opt-in, mặc định off. Đọc env tại lúc bắt đầu execute().
- Marker mới `OPT-3 Final | Canvas copy selection: default` khi biến copy không tồn tại, `OPT-3.5d | Canvas copy mode: contiguous default`; nếu biến đặt tường minh, selection: environment override và mode: contiguous opt-in (1) hoặc row reference (0). Giữ nguyên toàn bộ counters, accounting, các stage, eligibility, stride/overflow, ownership/held, Direct Path, row fallback, CPU reference, RGBA, Decoder/Encoder FFmpeg, Preview/Playback, effects. Không thêm thread/buffer hay tối ưu mới.
- Kiểm thử phía trợ lý: Linux có g++/cmake; không tìm thấy qmake/qmake6 hoặc Qt6Core qua pkg-config. Đã chạy lại test Recorder độc lập tại /tmp/wfs-opt35d với git hash-object khớp hai blob unchanged từ 9ec8d0f: timelineexportprofile.h `72b8c50991ab33d5d443e9ab26ff796a95f16191`, test_export_profile.cpp `85ca2aa16f4cce7ec4bf24ad7462b95c5da377ca`; g++ -std=c++17 -O2 -Wall -Wextra -pedantic -I. và chạy: **PASS 30016 export profiling checks**. Đây là test profiler, không thực thi nhánh chọn env của Qt hoặc render. Không có GitHub Actions push run cho Final. Chưa build app Windows/Qt, chưa xác nhận mode mặc định/override runtime mới; Qt parity/padded stride/ownership test vẫn chưa chạy. Runtime regression 14/14 là bằng chứng ở commit nền 9ec8d0f opt-in, không tự gán cho commit Final.

### 15.2. Kế hoạch smoke test Final (lịch sử)
- Trong Qt Creator Projects → Run Settings → Environment, **xóa hẳn dòng WFS_EXPORT_CANVAS_CONTIGUOUS_COPY=1/0** (đảm bảo biến không có ở cả base environment; nếu vẫn kế thừa thì chọn Unset biến). Không chỉ đặt giá trị rỗng/0 hoặc comment nếu base vẫn chứa biến. Xóa WFS_EXPORT_CANVAS_ANALYSIS hoặc giữ =0. Các biến GPU Export cũ có thể xóa nếu còn; giữ nguyên Preview env và kit/build Debug, driver 32.0.101.7092. Đóng app, Rebuild sau ghi đè file, Ctrl+R. Mục đích kiểm chứng default không cần người dùng thiết lập env.
- Chạy đúng 1 lượt A/B/C cùng project benchmark 1080p30 quality 23, không cần lặp 12 lượt, D–H đã PASS ở nền và không đổi logic. A QSV no effects/default transform: direct 855, fast/reference 0, copy/allocations/reuse/bytes/calls 0; B QSV Bars và C libx264 veryfast Bars: direct 0, fast 855, reference 0, contiguous 855, row/fallback 0, logical calls 855, copy bytes 7091712000, allocations/reuse 1/854 nếu buffer độc quyền như trước. Cả A/B/C phải có marker Final selection default, mode contiguous default, analysis off; Canvas accounting, copy accounting, Profile accounting PASS. Kiểm tra file mở được, hình/âm thanh đúng. Gửi ba full profile. Thời gian tham chiếu A 21,74 s (1 lượt), B 24,77 s/C 25,09 s (median 3); không áp ngưỡng cứng từ một lượt smoke, kiểm tra nếu chậm bất thường.
- Khuyến nghị kiểm tra thêm override R: đặt WFS_EXPORT_CANVAS_CONTIGUOUS_COPY=0, restart app, xuất B một lần; selection environment override, mode row reference, contiguous 0/row 855/fallback 0, calls 923400, bytes 7091712000; accounting PASS. Xóa biến lần nữa và restart để trở lại default. Không cần chạy thêm probe. Nếu không kiểm tra override, ghi NOT RUN chứ không tự đánh dấu PASS; đánh giá giới hạn khi chốt.
- Nếu marker selection environment override khi định test default, kiểm tra biến kế thừa; nếu Build FAIL gửi lỗi compile đầu tiên; nếu accounting/quality FAIL điều tra hoặc rollback đúng timelineexport.cpp tại 9ec8d0f và opt-in=1 (đã PASS runtime). Không tự tuyên bố baseline Final đã nghiệm thu.
- Kế hoạch đã hoàn thành A/B/C; override R là kiểm tra bổ sung tùy chọn, chưa có profile. Xem kết quả và Freeze tại mục 15.3–15.4.

### 15.3. Kết quả Final smoke test A/B/C (03/12/2026)
Người dùng gửi đủ ba profile (Pasted text.txt); đã đọc trực tiếp file và kiểm tra từng profile. Marker OPT-3 Final và mode default xác nhận đường cấu hình Final, không có SHA runtime độc lập; đối chiếu GitHub branch delivery/opt3-final với commit ce50d59f1572edc5d335e9274696955f84a2885c: identical, ahead 0/behind 0; timelineexport.cpp blob đúng ad5a691a3784de599aac1d5e2555b92ab45c68d3. Profile Windows 11 26H2 x86_64, Qt 6.12.0, nguồn AV1 yuv420p 1920x1080 @30/1, export Full HD 30 FPS quality 23, QSV nv12 và libx264 veryfast yuv420p. Driver 32.0.101.7092 theo xác nhận trước; không có log driver/build-type riêng trong profile.

| Chỉ số | A QSV Direct | B QSV + Bars | C x264 + Bars |
|---|---:|---:|---:|
| Total s | 21,80 | 24,79 | 25,74 |
| Overall FPS | 39,23 | 34,49 | 33,22 |
| Real-time | 1,31x | 1,15x | 1,11x |
| Render total ms | 21385,214 | 24379,783 | 25283,208 |
| Frame mean ms | 24,994 | 28,496 | 29,555 |
| Frame P95 upper ms | 30 | 33 | 36 |
| Frame input mean ms | 11,006 | 9,140 | 9,115 |
| Current bands mean ms | 0,039 | 1,122 | 1,159 |
| Compose mean ms | 0,039 | 10,590 | 10,783 |
| Canvas setup mean ms | — | 4,800 | 4,527 |
| Canvas copy mean ms | — | 4,511 | 4,256 |
| Canvas copy total ms | 0 | 3856,556 | 3639,287 |
| Canvas contiguous child mean ms | — | 4,500 | 4,247 |
| Spectrum Bars mean ms | — | 5,001 | 5,452 |
| Painter begin mean ms | — | 0,277 | 0,258 |
| Encoder send mean ms | 13,848 | 7,580 | 8,434 |
| Encoder write mean ms | 13,236 | 7,068 | 8,237 |
| Output MP4 bytes | 4152606 | 5061951 | 4334511 |

- Cả 3: marker OPT-3 Final | Canvas copy selection: default; OPT-3.5d | Canvas copy mode: contiguous default; Analysis OFF, eligible/selected/valid/skipped 0/0/0/0. Scheduled/video frames 855, gap 0, raw 851, held 4, recovery 0, regular decoder start 1, receive fresh/reuse 2/849, decoder bytes 7058534400, encoder bytes 7091712000. Canvas accounting, copy accounting, Profile accounting PASS cả 3. A direct 855, fast/reference 0/0, canvas allocations/reuse 0/0, contiguous/row/fallback 0/0/0, copy bytes/calls 0/0, PCM read 0/0. B/C direct 0, fast 855, reference 0, canvas allocations/reuse 1/854, contiguous 855, row/fallback 0/0, logical copy bytes 7091712000, logical memcpy calls 855, PCM reads/bytes 855/7002496. Dung lượng MP4 đúng từng mốc cũ; không khẳng định bit-exact từ kích thước.
- So ứng viên 9ec8d0f: A 21,74→21,80 s (+0,06 s, +0,28%); B median 24,77→24,79 s (+0,02 s, +0,08%); C median 25,09→25,74 s (+0,65 s, +2,59%). B và C vẫn nằm trong min–max 3 lượt trước (24,52–24,80 và 24,92–25,77 s); A một lượt trước, sai khác nhỏ. Không suy diễn thống kê từ một smoke run. Mốc Final cả hai encoder có Bars vẫn >1x real-time. C không có dấu hiệu chậm bất thường so khoảng dao động trước, copy vẫn 4,256 ms/frame, encoder send có dao động.
- **A/B/C Final smoke PASS 3/3 về build/export thành công theo profile, default routing, counters và hiệu năng.** Chất lượng hình ảnh/A-V, D–H đã được người dùng xác nhận PASS trên 9ec8d0f (mục 14.4); chưa có xác nhận riêng về xem/nghe file Final hoặc profile D–H ở commit ce50d59. Không gán PASS test chưa chạy. Không nhận profile R override=0 ở Final, ghi NOT RUN; row reference đã được đo ở 9ec8d0f và logic chọn explicit 0 giữ nguyên theo diff. Qt fixture pixel parity/padded stride/ownership NOT RUN; Recorder C++ PASS 30016 checks đã ghi tại 15.1. Không có blocker mới trong smoke.

### 15.4. Baseline Freeze — OPT-3 FINAL ACCEPTED/PASS
- Theo yêu cầu triển khai OPT-3 Final và quy trình đã thống nhất (chốt khi smoke đạt), **chốt baseline nghiệm thu hiện tại `ce50d59f1572edc5d335e9274696955f84a2885c`, nhánh `delivery/opt3-final`** ngày 03/12/2026. Đây là mốc source cố định cho công việc tiếp theo. Giữ `50c6db8` làm mốc lịch sử/rollback, `9ec8d0f` là mốc opt-in đã PASS hồi quy. Chỉ cập nhật hồ sơ trong lượt này, không tạo thay đổi runtime, không merge main, không tạo tag/release hoặc branch protection. Freeze là quyết định dùng commit cố định, không khóa vật lý branch GitHub.
- Bằng chứng: 12 lượt benchmark 3.5d, A Direct + D–H => 14/14 checklist runtime ở 9ec8d0f; Final diff chỉ thay default và marker, smoke A/B/C đạt 3/3. Ngưỡng 2 ms/frame ban đầu không đạt, người dùng đã đồng ý giữ 3.5d với lợi ích thấp hơn; ghi nguyên giới hạn kiểm thử mục 15.3. Không yêu cầu lặp lại A/B/C hay D–H khi không có thay đổi mới hoặc bất thường. Nếu phát hiện lỗi về chất lượng/override/padded stride sau đó thì điều tra trên baseline này.
- OPT-3.1/3.2/3.3a/3.5c/3.5d giữ lại, 3.4a/b và 3.5b không đưa vào baseline, 3.5a/c hoàn thành nghiên cứu; OPT-3.6 runtime regression PASS. Giữ CPU compositor, Contiguous Copy mặc định, Analysis OFF, Row Reference override=0; xóa biến thử nghiệm để sử dụng bình thường. GPU Preview/Playback và driver giữ nguyên.
- Mốc hiệu năng Final 1080p30, 855 frames: A 21,80 s/39,23 FPS/1,31x; B 24,79 s/34,49 FPS/1,15x; C 25,74 s/33,22 FPS/1,11x. So lịch sử OPT-3.1 A 25,55 s, B 70,20 s, C 70,31 s: giảm 14,68%, 64,69%, 63,39%, tương ứng tốc độ 1,17x/2,83x/2,73x. Đây là so sánh mốc lịch sử với khác biệt OS/driver, không quy toàn bộ cho mã nguồn. Các số median cùng build ở 13.6 vẫn là bằng chứng chính cho lợi ích contiguous.
- Kết thúc OPT-3. Công việc tiếp theo chỉ bắt đầu khi có yêu cầu người dùng, dựa trên commit Final, không dựa trên file Project cũ hay nhánh docs. Không tự mở đợt tối ưu mới.

## 16. OPT-4 — Long Project Optimization (bắt đầu 03/12/2026)

### 16.1. Phạm vi và quyết định
- Người dùng hỏi có thể bắt đầu OPT-4 chưa, sau đó đồng ý ("ok bạn") với OPT-4.1 — Long Project Resource Profiling & Bottleneck Analysis. Đối chiếu lộ trình do người dùng cung cấp trong docs/OPTIMIZATION_ROADMAP.md tại ce50d59: OPT-4 tên chính thức Long Project Optimization, cache/RAM/Timeline/Audio cho project dài; OPT-5 Stability & Release. Không thay tên/gộp với OPT-3. Lộ trình chi tiết đề xuất: 4.1 đo tài nguyên; 4.2 RAM/frame/proxy cache; 4.3 Timeline nhiều clip/keyframe; 4.4 Audio/Waveform/FFT; 4.5 workload dài Playback/Export; 4.6 regression/final acceptance. Chọn mục tối ưu thực tế theo số liệu, không tự tăng scope hoặc giả định mọi thành phần có lỗi.
- Baseline đã nghiệm thu `ce50d59f1572edc5d335e9274696955f84a2885c`, delivery/opt3-final đã compare identical trước khi bắt đầu. Không dùng nguồn đính kèm cũ. Giữ OPT-3 mặc định contiguous, Analysis OFF và Preview/Playback đã nghiệm thu. Không merge main.

### 16.2. Rà soát tĩnh — điểm cần đo, chưa chứng minh bottleneck
- timelineframecache.h: LRU source QImage, 128 MiB logical image payload, 240 images. Không bao gồm decoder/renderer và image shared owners khác; clear theo playback/lifecycle hiện có.
- timelineproxypolicy.h, timelineproxystore.cpp: proxy 640x360 MJPEG, max 512 MiB pack/source, disk budget 2 GiB gồm pack+index, desired/resident source cap16, maxFrames120000, maxDurationUs3600000000. Adaptive quality và fallback đã nghiệm thu; không đổi. ready_ metadata không phải tổng bytes toàn thư mục (có pack không còn resident/staging, filesystem thay đổi). Proxy index logical size = entries*sizeof(Entry), không phải heap exact.
- timelineaudio.cpp: TimelineAudio PCM stereo s16le 48kHz (192000 B/s), 512 MiB/source (~46,6 min PCM) và 2 GiB tổng ready PCM (~186,4 min), FFmpeg ghi file tạm, peaks 100ms/bucket, read-ahead mỗi source tối thiểu khoảng 1s khi cache miss; không có eviction runtime riêng, reset xóa cache. Cache fail có thể do no audio/FFmpeg/limit, không gán tất cả failed là vượt cap. Không tự tăng budget. Các giới hạn là mã nguồn, không phải bằng chứng dự án hiện tại đã chạm cap.
- spectrumanalyzer.cpp/.h: Source Analyzer FFmpeg float32 stereo 44100 Hz, pcmData.append stdout vào QByteArray, không thấy cap cứng ở đường này; lý thuyết 1h = 1270080000 B (~1,18 GiB) chưa tính capacity, không khẳng định đo thực. stop() dừng process/reset activity nhưng không trực tiếp clear pcmData; analyzeFile() clear trước nguồn mới, lỗi finish clear. Cần đo lifecycle và vai trò trong Source/Timeline trước thay đổi.
- timelinewidget.cpp/.h, projectrules.h, timelinecliprules.h: history tối đa100 State snapshots, Qt implicit sharing nhưng sửa có thể detach; historyClipRefs là tổng số clip record logic trong các state, không phải số allocation/bytes. MaxTracks256/MaxClips10000/MaxMedia10000, MaxTime12h; duration UI có thể dài hơn cuối clip. Paint đã cull dirty vùng waveform/ruler, vẫn cần đo workload nhiều clip; không suy diễn thời gian Paint từ số lượng clip. Đo keyframe count hiện tại, plan items/segments, audio regions.
- timelineexport.cpp: export worker tách biệt, PCM nguồn và mix file tạm trên đĩa, preflight storage, profiler OPT-3 giữ nguyên; snapshot app process bao gồm worker trong cùng process, không bao gồm FFmpeg subprocess memory hoặc GPU allocations. Không đo export temp disk bằng timer mới.

### 16.3. Ứng viên OPT-4.1 đã triển khai
- Runtime `fa11663aede91ca86ba71d736c6600780815ddc3`, nhánh `delivery/opt4.1-resource-profiling`, compare với ce50d59 ahead10/behind0, merge-base đúng; 9 file runtime/build và 1 Qt test, không đổi file nào khác. Tất cả file runtime đã fetch lại theo SHA.
- `1d3d4dd` timelinewidget.h: resourceSnapshot() const, đếm current track/clip/keyframe, duration/clipEnd/playhead, history states/index/logical clip refs, waveform sources/payload, zoom, gesture. Iterate const references, không gọi projectTimeline() copy/JSON hóa model, không duyệt từng waveform bin hoặc từng keyframe.
- `67bda55` timelineaudio.h + `919c1ea` timelineaudio.cpp: snapshot cache source ready/failed/queued, decode/scan, regions, readyPcmDiskBytes và actual limits, peak/readAhead/pending logical payload, sink/device status; không PCM read/filesystem stat. Ready bytes không bao gồm staging, peak vectors có thể dùng chung với TimelineWidget.
- `7e16279` timelineproxystore.h: desired/ready/failed/attempted, job active, readyPackDiskBytes (metadata, không phải tổng đĩa), residentIndexEntries/payload, limits; không đọc pack/future wait/disk walk.
- `3ae2374` timelineplayback.h: active/running, position/planEnd, plan segment/effect/animation counts, frame cache logical count/bytes/limits, preloaderBusy, prepared boundary QImage logical bytes, nested proxy snapshot. Không đo toàn bộ standby/decoder/GPU ownership.
- `619bf3d` spectrumanalyzer.h: ready/parsing, duration, sample rate/channels, pcmPayloadBytes và pcmCapacityBytes; capacity không cộng thêm vào payload.
- `e6fa5ea` mainwindow.h, `ffb3cd9` CMakeLists.txt (Windows-only psapi link), `e22f68f` mainwindow.cpp: Help > Long Project Profiling (5 s) checkable, QTimer PreciseTimer 5000ms, chỉ khi bật mới sample, start/stop sample ngay; timer stop trước destructor resets. Read GUI-thread data; không chạm worker cache đang mutate hoặc QFuture result. Windows GetProcessMemoryInfo workingSet/peakWorkingSet/privateCommit, GetProcessHandleCount, GlobalMemoryStatusEx total/available physical; field vắng nếu API fail/non-Windows, không fake 0. Media count bỏ placeholder. log `WFS-OPT4.1 {compact JSON}` version1 event=start/sample/stop seq elapsedMs sampleGapMs exportRunning importBusy playerPlaying mediaCount, process/timeline/playback/timelineAudio/sourceAnalyzer objects, sampleBuildMs. No paths, no retained log buffer, no project persistence. Sampling overhead build time excludes JSON serialization/log output; gap reflects timer dispatch interval (stop sample may be <5s), not true frame/GUI latency. Does not directly measure CPU/GPU utilization, total process tree memory, allocator overhead, cache total disk, leak, peak transient allocations.
- `fa11663` tests/project/tst_project_persistence.cpp: resourceSnapshotIsReadOnly fixture (counts, keyframes, waveform bytes, history, stable snapshots, Undo/Redo, clearWaveforms). Đã viết, chưa chạy Qt.
- Không thay cache policy/budget, không thay playback scheduling/FFT/mixer/renderer/encoder/export, không đổi schema hoặc source media. Read-only sampling có chi phí GUI O(current clips + curves + history tracks + source counts), measured sampleBuildMs. Timer disabled mặc định, không per-frame instrumentation, không thêm worker.
- Kiểm tra: compare/fetch đúng base và diff, 10 commits/10 files, không có Actions push run. Qt6 SDK không có ở container (qmake/qmake6/pkg-config Qt6Core/Widgets/Test không thấy), không build Windows/Qt/test mới. Rerun unchanged standalone C++ export profiler tại /tmp/wfs-opt35d, git hash-object trùng 2 blobs ở candidate (72b8c50991ab33d5d443e9ab26ff796a95f16191, 85ca2aa16f4cce7ec4bf24ad7462b95c5da377ca); g++ -std=c++17 -O2 -Wall -Wextra -pedantic -I. → PASS 30016 export profiling checks. Không phải test logger/memory API.
- Gói overlay chỉ 9 runtime/build files, commit archive-only `12a295e37ab9241592622a0b620f11b6c5f4bcfd` trên delivery/opt4.1-overlay, tree ef5d8900ed128fee2ca59788a4c977a83ebad970 đã xác minh đúng 9 file/blob khớp candidate. [Tải ZIP](https://github.com/Huytrhg/WaveformStudio/archive/12a295e37ab9241592622a0b620f11b6c5f4bcfd.zip). Không merge hoặc build archive như full repo; chép đè vào ce50d59. Không tải/inspect binary ZIP trong container; đã xác minh Git tree. File: CMakeLists.txt, mainwindow.cpp/.h, spectrumanalyzer.h, timelineaudio.cpp/.h, timelineplayback.h, timelineproxystore.h, timelinewidget.h. Test/document không nằm trong ZIP.

### 16.4. Kế hoạch kiểm thử Windows (đã nhận lượt đầu)
- Overlay 9 file lên đúng OPT-3 Final, CMake reconfigure + Clean/Rebuild (có thêm psapi), giữ kit/build Debug như benchmark cũ, không cần env mới, giữ Preview env và driver, contiguous default/Analysis off. Nếu build FAIL gửi lỗi đầu tiên. Mở app, xác nhận Help item, mặc định unchecked, bật/tắt tạo start/sample/stop, không log mới khi off. Copy toàn bộ WFS-OPT4.1 lines từ Application Output Qt Creator. Giữ note elapsed/hoạt động để phân đoạn; không yêu cầu log ngoài scope trừ khi có lỗi.
- L1 — Source/Audio: mở project rỗng, bật profiling, idle 20–30s; import video/audio dài có sẵn (ưu tiên 10–30 phút nếu có; không bắt buộc tạo file khổng lồ). Ghi thời lượng/số nguồn. Đợi proxy/audio cache chuẩn bị xong hoặc báo unavailable; mở Source, Play/Seek vài phút, Pause 20–30s. Đo pcmData và ready/failed cache, không bắt buộc mọi proxy Ready ngoài eligibility. Nếu chỉ có video 4–5 phút vẫn dùng được. Không xóa cache để tạo cold test ngay vòng đầu.
- L2 — Long Timeline: dùng bản sao project, 15–30 phút nếu thuận tiện, khoảng 30–50 clip (lặp nguồn được, ghi số nguồn unique), vài effect Spectrum/Overlay/audio/keyframes. Để idle, Play 3–5 phút qua nhiều cut, Seek/Scrub 10–20 lần, zoom/scroll, sửa 10–20 thao tác Undo/Redo; lưu/mở lại; quan sát độ mượt và các marker snapshot. Không bắt buộc phát cả timeline hoặc đạt số clip chính xác. Phân biệt duration với clip count và unique media.
- L3 — lifecycle: khi app vẫn đang profiling, pause, lưu bản sao, New project/blank, idle 30–60s, mở lại project dài, Play/Pause ngắn, trở về blank và idle; tắt profiling để lấy stop sample. Không mặc định working set phải giảm ngay về 0 (allocator/OS caching); xem private commit, logical payload và repeated cycle. Nếu muốn kiểm tra Export trong cùng session, export project benchmark 28,5s B một lần; ghi marker exportRunning, so accounting/time với Final; không bắt buộc export project 15–30 phút. Không đo speed chuẩn khi profiler on. Kiểm tra nhanh Preview/Playback và Export không bất thường khi profiler off.
- Yêu cầu gửi: Build PASS/FAIL, file text WFS-OPT4.1 (mỗi session có start/stop nếu tắt bình thường), mô tả thứ tự L1/L2/L3, duration/unique media, quan sát giật/Loading/âm thanh, tùy chọn Task Manager FFmpeg/private working set/disk hoặc tổng proxy folder nếu cần; không đưa RAM process và disk payload cộng thành RAM. Nếu gặp memory pressure/treo, dừng test, gửi log đến thời điểm lỗi. Không yêu cầu lặp 12 benchmark của OPT-3.
- Phân tích sau khi có logs: trend workingSet/privateCommit/systemAvailable, handle, source pcm capacity vs duration, audio ready/fail/limit, frame/proxy index/pack, history growth, reset/reopen vs logical counts, sampleBuildMs/gap. Chưa kết luận leak hoặc tối ưu 4.2 khi chưa đo; nếu sampling chậm, giảm overhead trước. Chỉ chọn giải pháp có bằng chứng và được người dùng đồng ý. Baseline nghiệm thu vẫn ce50d59, chưa merge main/đổi default.

### 16.5. Kết quả đo OPT-4.1 — 04/12/2026 (runtime fa11663)
- Người dùng báo Build PASS. L1 một media ~31 phút, Play 5 phút được, Seek bình thường. L2 Timeline 24 phút 7 giây, 8 clip video theo báo cáo; 3 nguồn tạo proxy thất bại, thông báo unsupported-timing-or-format và updating media queue when idle; Seek gặp vấn đề. L3 New Project vẫn hiển thị một frame cũ ở Preview tại vị trí chuyển project. Ghi chú: zoom out bị giới hạn, không thể nhìn toàn bộ clip dài; playhead chạy khuất, Timeline không tự cuộn theo. Không có xác nhận riêng PASS Undo/Redo, effect, Export hay test Qt.
- Đã đọc trực tiếp toàn bộ file người dùng OPT-4.1.txt (15081 dòng, 2244877 ký tự sau đọc UTF-8, 433 JSON snapshot hợp lệ, seq 1..433 liên tục, start=0, stop=2156457ms, 431 periodic samples). Sample build mean 1,740ms, median 1,2454ms, P95 3,17482ms, max4,3293ms. Periodic gap mean4999,972ms, median5000ms, P95 5012ms, max5192ms; không phải GUI frame latency, không tính serialization/log. Thu thập profile PASS, không có lỗi parse hoặc mất seq. Không chứng minh timer off bằng session khác, không suy ra mọi chức năng PASS. Hệ thống total physical8377245696 B (~7989,2MiB).
- Process logical samples: start WS178982912 B (170,7MiB), private88793088 B (84,7MiB), handles2683, available2304348160 B (2197,6MiB). Max sampled WS1032900608 B (985,05MiB), max private1032380416 B (984,55MiB), seq415 t2070s. Windows peakWorkingSet1050128384 B (1001,48MiB, lifetime peak not same as sampled max); min system available907071488 B (865,05MiB) seq414 t2065s. Handles range2663–3441, end3170; no monotonic leak established. End WS228864000 B (218,26MiB), private227819520 B (217,27MiB), available1955897344 B (1865,29MiB). App only, not FFmpeg children/GPU, private commit != working set; cannot sum. No CPU/GPU utilization measurements.
- L1: H.264 progressive 1280x720 SAR1:1 30fps AAC44100 stereo, media duration1885390ms (~31m25s); actual timeline contains video+audio 2 records after insertion. Import only first ~710s no source analyzer PCM or timeline audio. Playback run seq169–231 t840–1150s, timeline approx4s→314258ms, private min392577024/max405467136 B (374,4–386,7MiB), WS355328000–438673408 B (338,9–418,4MiB), cache stable132710400 B (126,5625MiB), handles3257–3262. SourceAnalyzer PCM remains0 in this test, so not a stress test of 31-minute Source-mode full PCM analysis. Timeline audio ready361995008 B (345,23MiB) on disk. No evidence monotonic leak during this ~5min continuous playback.
- L2: max mediaCount9, timeline clipEnd1447174ms (24m7.174s), 16 clip records/4 tracks, 8 video plan segments/8 audio regions, effectItems/videoAnimationClips/keyframes all0. Duration UI larger than clip end, max1896223ms due earlier long media; actual content end used for Fit proposal. History states24, historyClipRefs156 (logical, not allocated copies). Min zoom12px/s. Frame cache max64 images/132710400 B below 134217728 cap (98,88%); no evidence budget overflow. Max timelineAudio.ready9, failed0, disk PCM639872124 B (610,23MiB), readAhead768000 B (0,7324MiB), pending sampled0, waveform/audio peaks133324 B (0,1271MiB each, may share), no need to raise limits. Proxy ready6/failed3 of desired9, readyPackDiskBytes923333420 B (880,56MiB, not total directory), index67429 entries/2157728 B (2,058MiB). During multi-source seek sampled private/WS vary substantially with decoder/cache/source changes; no attribution of all memory to measured cache payload.
- Proxy sourceId a164f2be, q5 source-budget at pack537133056 B/limit536870912 B, 46256 frames, lastEnd1541866666us; retry q9 complete470814783 B,56561 frames, lastEnd1885366666us vs sourceDuration1885366667us, build185394ms (~3m5s). Existing quality retry successful. Other 5 distinct ready: e2e1fdf9 928 frames43458682 B; e819e394 1972/33918496; 127f6d8b 2639/99196094; aa5ffa88 3732/209848313; 6fc51892 1597/66097052. Failed unique 25b83be3,954431f8,4146393c, each twice across reopen; all unsupported-timing-or-format, first failure ages76/55/56ms, reopen56/159/54ms. These return before encode at inspect(metadata) in timelineproxystore.cpp, not source-budget or encode failure. Log stream summaries HEVC Main 1920x1080 29.97fps yuv420p bt709, container start0, but insufficient ffprobe per-stream start/duration/SAR/rotation/etc to identify failed condition; do not guess or loosen guards. 127f6d8b cancelled9 times then Ready after uninterrupted job30.305s, aa5ffa88 cancelled once on reuse before later Ready. Existing serviceProxy busy cancels work (playback/seek/import/audio/gesture/modal/export etc), dirty queue label "Updating media queue when idle" is a scheduling state, not another encode error. Need differentiate compatibility rejection, deliberate idle-only cancellation/retry, and queue state. Log contains1918 WFS-PROXY hit,2427 frame-cache events,22 begin-new-source,186 waiting,102 committed-preview-image-ready (event counts not unique seek sessions, not proof seek latency distribution by source). Do not conflate all seek problems with proxy eligibility; original decoder fallback retained.
- L3 first blank seq401–411 t2000–2050s: frame cache/ready PCM/registered proxy/waveforms/history refs clear, history states1, media/clip0, private542,9MiB seq400→~237,3MiB settled; old planEnd1447174ms remains in inactive playback until seq407 t2030s plan0. Reopen seq412–421 t2055–2100s: max private984,55MiB, ready Source Analyzer PCM23216128 B (22,14MiB) for65805ms source, capacity33554414 B (~32MiB). Second blank seq422–433 t2105–2156,457s: frame cache/registered proxy/TimelineAudio/regions/waveform/history refs0, history1, but inactive planEnd1447174ms/8 segments/position21640ms remains and SourceAnalyzer.ready=true/PCM23216128 B/capacity33554414 B/duration65805ms remains through stop. Private seq421 ~959MiB→212,1MiB seq423 t2110s→217,3MiB at stop; no proof progressive leak, most resources released. Persistent actual disk proxy files intentionally not deleted by reset; ready pack metadata0 only.
- Static cross-check at fa11663: ProjectController::applyDocument calls playback leave(false), resetProxyPreparation, originalNew_ action, then restore project. OriginalNew_ action stops player, clears source, calls spectrumAnalyzer->stop() but stop() doesn't explicitly clear ready/duration/pcmData. SpectrumDisplay videoFrameChanged handler ignores invalid frame; setTimelineBlank(true,reason,true) clears CPU videoImage/cachedGpuBackground and PTS state, leave() currently calls setTimelinePreviewBlank(false,...). Plausible stale image path, not runtime-proven exact backend culprit; investigate generation/sink/native child lifecycle, explicit reset on project replacement without disrupting normal pause/leave. leave(false) returns immediately if inactive and does not reset plan_ or effectPlan_ or position_, explains sampled stale metadata; avoid interpreting retained plan as entire memory leak. ProjectController::applyDocument restore preview source calls analyzeFile() — matches source PCM appearing after reopen.
- TimelineWidget::zoomBy clamps scale12..240px/s, projectrules::validate enforces same on saved project, 1447,174s×12=17366,088px content excluding label and extra padding. setPlayhead repaints old/new narrow rect only; TimelinePlayback::updateUi calls setPlayhead but no horizontal viewport follow. Confirmed source explanation of both UX limitations. Need adaptive ruler tick intervals/zoom bounds, saved project validation and geometry/hit-testing consistency; don't just lower minimum without handling these. Follow only running Timeline playback (not Source, paused seek, drag/edit or forced jump on manual scroll unless user chooses), avoid unnecessary scroll per tick.
- Scope: this session no exportRunning=true, no effect/keyframe workload, only modest clip count, no independent memory measurement for long Source Analyzer PCM. No reason to claim OPT-4 final performance PASS or diagnose generic leak. OPT-4.1 diagnostic milestone completed first useful dataset, profiling Build/collection PASS, L1 user PASS, L2/L3 issues, accepted runtime baseline remains ce50d59; diagnostic candidate fa11663 is proposed next development base after approval. No runtime edits in result-analysis turn.

### 16.6. Đề xuất trình tự tiếp theo (OPT-4.2a đã được đồng ý)
1. OPT-4.2a — Project Resource Lifecycle & Preview Reset: targeted project-replacement reset (New/Open), explicitly stop/cancel old callbacks and invalidate old frame presentation/seek/hold, reset Source Analyzer PCM/ready/duration/lines safely incl queued finish handling, clear old plans/positions even inactive, keep persistent proxy packs, avoid changing normal pause/stop semantics or decoder/encoder/effects. Compare L3 two reset cycles with same project, logical PCM size/capacity zero, ready false, plan segments/end0, Preview empty, no stale callback, cache counters0; don't demand WS exact initial. New/Open/Save/restore source, Source and Timeline play/seek, OPT-3 smoke as appropriate.
2. OPT-4.2b — Proxy Eligibility & Idle Preparation: add specific reject reason + relevant sanitized ffprobe metadata/source ID and cancellation reason/elapsed, diagnose three original sources before broadening supported formats. Maintain exact PTS/format validation and fallback; no blind budget increase. Evaluate bounded scheduling changes (e.g. debounce/resume design only if safe), avoid background decode during actual playback or starving import; distinguish queue updating status from error. Test same three sources, 31min quality retry, cancellation/reuse, seek correctness. May need original ffprobe JSON metadata if reason remains unresolved.
3. OPT-4.3a — Long Timeline Navigation: Fit Timeline / Zoom to Fit using actual clip end and viewport width, allow meaningful zoom-out range with safe adaptive ruler and project save/open zoom validation, Follow Playhead toggle/default behavior to be agreed; preserve precision of trim/split/seek and manual scrolling, no scroll during editing. Then OPT-4.3b many-clip/keyframe stress (not shown by current dataset). OPT-4.4 Audio/FFT and OPT-4.5 long playback/export remain; reassess full Source PCM design with bounded I/O based on dedicated test. Keep frame/proxy/audio budgets unchanged until evidence. OPT-4.6 regression after changes.
- Only update documentation now; no branch/runtime change or main merge. Next step request approval for focused OPT-4.2a on fa11663. No need repeat entire 36-minute log now; retain same project for targeted retest. Baseline acceptance remains ce50d59.

## 17. OPT-4.2a — Project Resource Lifecycle & Preview Reset (04/12/2026)

### 17.1. Phạm vi và căn cứ
- Người dùng yêu cầu bắt đầu OPT-4.2a. Căn cứ mục 16.5: project rỗng cuối session vẫn thấy frame cũ theo báo cáo, Source Analyzer ready=true, 23216128 B payload/33554414 B capacity, inactive video plan 8 segments/end1447174ms/position21640ms. Không kết luận generic RAM leak hoặc mọi RAM phải về mức startup.
- Base trực tiếp `fa11663aede91ca86ba71d736c6600780815ddc3` (OPT-4.1 Build/collection PASS, vấn đề runtime đã ghi nhận); baseline nghiệm thu chính thức vẫn `ce50d59f1572edc5d335e9274696955f84a2885c`. Nhánh `delivery/opt4.2a-project-lifecycle`, ứng viên `b7f127c737e3ea0bccc1cb94a596c2e9cc390c40`. Compare direct base ahead10/behind0, merge-base đúng fa11663, 6 runtime files + 2 tests. Compare accepted ce50d59 ahead20/behind0, merge-base đúng. Không merge main.
- Chỉ lifecycle New/Open và an toàn cancellation callback của Source Analyzer; không đổi proxy eligibility/scheduling/budget, zoom/follow, timeline schema, FFT arithmetic, decoder transport, normal clip handoff/pacing, export hoặc renderer algorithms. Giữ resource profiling OPT-4.1.

### 17.2. Thay đổi đã triển khai
- `dc4a672`, `adb8903`, `a00a818`, `b7f127c` — spectrumanalyzer.h/.cpp: thêm resetForProject() riêng, stop() giữ PCM/ready/duration nếu analysis đã hoàn tất (vẫn reset Lines activity như trước); nếu đang phân tích thì bỏ partial PCM, ready=false/duration0. stop() trước khi kill tăng processGeneration_, parsingOutput=false, process=nullptr, disconnect old->this; kill và waitForFinished(1000) như cũ, deleteLater (QObject teardown tiếp tục dừng child nếu chưa kết thúc). Không phát analysisError/analysisFinished cho hủy chủ ý. resetForProject() gọi stop rồi ready=false, duration0, swap null QByteArray để bỏ allocation/capacity. analyzeFile() gọi reset trước validation, mỗi analysis dùng QProcess riêng, capture generation cho finish/error/stdout; guard generation sau analysisStarted (có thể bị cancel đồng bộ) và sau progress trước finish. FFmpeg đường dẫn, args, sample rate/channels, FFT giữ nguyên. Exact byte-identical toàn bộ phần từ spectrumAt() tới cuối file so base, kể cả line endings; tránh diff CRLF/LF không liên quan. Không giới hạn PCM source mới (OPT-4.4). Nếu child kill quá 1s có thể còn pending deletion tới event loop, không hứa mọi transient process memory/OS handles về0 tức thì.
- `14aa3b9`, `988cb59` — timelineplayback.h/.cpp: resetForProject() unconditional kể cả inactive; tăng projectGeneration_, gọi leave(false) cũ cho mode/audio compensation/mute/effects restoration, stop timers & seek gate, disconnect frame trace, cancelPreload(false default) để release standby/retained image, clear frame cache/decoder identity, plan/effectPlan/videoAnimations/segment/position/target/gap/analyzedPath/retry/clock/pending-refresh, resetProxyPreparation. Proxy reset hủy work và clear desired/ready/attempted/failed/resident metadata nhưng không xóa pack trên đĩa; worker có thể vẫn jobActive lúc marker reset, poll sau đó discard canceled result. Capture project generation trong history singleShot, frame trace, seek image committed callback và singleShot tick. Không sửa normal leave/activate/seek/transport logic khác ngoài guards.
- `85e66cc` — mainwindow.cpp: SpectrumDisplay::resetProjectPresentation uses existing setTimelineBlank(true,...,true) to drop CPU committed image/background/PTS/seek/hold and hide native preview/HUD/disable native presentation; then unblank into Source idle, still=false, clear scheduled layers/overlay/video transform/bands, audio motion energy, Lines sample/gradient/curve phase, effect renderer transient state, callback clock/pending-paint time/source frame rate. Preserve effect parameters for subsequent document restore; GPU singleton reusable resources not all freed. New/Open original action calls playback reset, stops spectrum timer, TimelineAudio::reset (unchanged), Analyzer reset. Detach overlay sink via bindVideoSink(nullptr) (generation increment); create fresh QMediaPlayer parent MainWindow and rebind stable preview signal facade (old token invalid), stop/detach video and audio output/delete old player and its owned sink; reset both SpectrumDisplay presentation states; bind fresh QVideoSink child of new player, attach unchanged QAudioOutput; reset seeking/button/status/slider. Old callback cannot publish to new sink or facade. Only re-create main player at project replacement, not during ordinary pause/play/seek or boundary promotion. This is an implementation decision to isolate backend events rather than rely only on clearing QImage. Windows runtime behavior needs verification.
- `28ee7af` — projectcontroller.cpp: applyDocument already sets applying_/new generation and stops restore timeout; cancel imports/stop spectrumTimer then originalNew_->trigger exactly once. Remove duplicated leave/resetProxyPreparation from outer caller. Restore validated Timeline/media/effects/previewReference/position and scroll using existing logic. No schema changes. Existing canReplaceProject guards active export/import/gesture and save prompt unchanged.
- Diagnostics: `WFS-OPT4.2a project-reset {JSON}` emitted once after resource reset and BEFORE new document restore (not a proof of model clip/media zero at that instant). Contains phase, playerSourcePresent, preview, sourceAnalyzer, playback, timelineAudio. Existing WFS-OPT4.1 version1 periodic log now adds playerSourcePresent and preview: committed/committedPtsUs/videoPayloadBytes/seekPayloadBytes/holdPayloadBytes/backgroundPayloadBytes/sinkFrameValid/timelineBlank/timelineStill and Windows nativeVisible (WS_VISIBLE style, not simply parent visible)/nativeHudVisible. No file paths, no frame map or readback; snapshot fields are logical owned payload sizes, not GPU VRAM. Expected empty Source preview has timelineBlank=false and timelineStill=false (not permanent Loading mode). Marker expected preview committed=false, pts=-1, all four payloads0, sinkFrameValid/nativeVisible/nativeHudVisible=false; playerSourcePresent=false; analyzer ready/parsing=false,durationMs/payload/capacity0; playback active/running=false, positionMs/planEndMs/videoSegments/effectItems/videoAnimationClips/frameCacheImages/frameCachePayloadBytes/preparedBoundaryPayloadBytes0, preloaderBusy=false; proxy desired/ready/failed/attempted/readyPackDiskBytes/index0, jobActive may be true while canceled worker finishing; timelineAudio sources/ready/failed/regions/readyPcmDiskBytes/readAhead/peak/pending0, not decoding/scanning, sinkActive=false. Following periodic samples for new blank model should show clips/media0, historyStates1, no stale frame/source/PCM/plan; on restored nonempty project legitimate new audio/proxy work/preview data are allowed.

### 17.3. Bàn giao và xác minh
- 6 file runtime: [mainwindow.cpp](https://github.com/Huytrhg/WaveformStudio/raw/b7f127c737e3ea0bccc1cb94a596c2e9cc390c40/mainwindow.cpp) (e81d4f89fe8a0cf98f07dc0fa1faad8b57a94835), [projectcontroller.cpp](https://github.com/Huytrhg/WaveformStudio/raw/b7f127c737e3ea0bccc1cb94a596c2e9cc390c40/projectcontroller.cpp) (e6324594eacc361232119669b5572afac3d5140e), [spectrumanalyzer.cpp](https://github.com/Huytrhg/WaveformStudio/raw/b7f127c737e3ea0bccc1cb94a596c2e9cc390c40/spectrumanalyzer.cpp) (f7ff2b036ff4cb7ffd122fe0e5bfbc03f1d7e807), [spectrumanalyzer.h](https://github.com/Huytrhg/WaveformStudio/raw/b7f127c737e3ea0bccc1cb94a596c2e9cc390c40/spectrumanalyzer.h) (f54ace5881584256c302288125a5d80d47cd38d4), [timelineplayback.cpp](https://github.com/Huytrhg/WaveformStudio/raw/b7f127c737e3ea0bccc1cb94a596c2e9cc390c40/timelineplayback.cpp) (453c91e3d0a43602f8dc5230d32f28dd2f185567), [timelineplayback.h](https://github.com/Huytrhg/WaveformStudio/raw/b7f127c737e3ea0bccc1cb94a596c2e9cc390c40/timelineplayback.h) (e032731930689244dcc38ff63b54e3a9c5e10080). All re-fetched at exact commit. Root CMakeLists.txt unchanged from fa11663. Rebuild on current OPT-4.1. If starting from ce50d59, must apply cumulative OPT-4.1 9-file overlay then 4.2a 6-file overlay or checkout full candidate, not 6-file overlay alone.
- [ZIP 6 runtime files](https://github.com/Huytrhg/WaveformStudio/archive/05ee1ae077ca61f380fd431a93b4b9d259332eb9.zip), archive-only commit `05ee1ae077ca61f380fd431a93b4b9d259332eb9` on `delivery/opt4.2a-overlay`, tree 8722ae02062437e7fb6d8d67c462f62c69c1e921 verified exactly 6 matching blobs. ZIP tree verified, binary ZIP not downloaded/tested; unpack overlay onto current fa11663, not full repo or merge base.
- `a83c0dd` added tests/project/tst_spectrum_analyzer_lifecycle.cpp: QtCore/QTest fixture spawns same test executable producing 65536 zero PCM bytes or waiting; test ordinary stop retains ready PCM vs reset empties capacity/duration/ready and idempotence; cancellation while process producing output then fresh generation (no error/stale finish, old process destroyed, exact new payload); cancellation synchronously on analysisStarted. `67a1cf4` registers target/test spectrum_analyzer_lifecycle in tests/project/CMakeLists.txt. Test files not in runtime ZIP. No production FFmpeg path change; fixture friend access private process start. Written but NOT RUN. Container currently g++ available, qmake6/Qt6Core/Widgets/Test pkg-config unavailable. No Qt app compile, Windows backend test, or new automated test execution; standalone C++ profiler from prior stages not rerun in this turn (old temp directory absent). No GitHub Actions push workflow run for head. Static source compare/FFT equality/blob/tree verification PASS only. Do not claim runtime reset fixed until user verifies.
- If user runs existing Qt test suite, use test build at tests/project with Qt6 kit and BUILD_QT_PROJECT_TESTS=ON, target tst_spectrum_analyzer_lifecycle, ctest -R spectrum_analyzer_lifecycle --output-on-failure. Do not require installing SDK beyond user's kit.

### 17.4. Kiểm thử runtime (đã nhận báo cáo R1–R5)
- Giữ project 24m7s và media hiện có, cùng kit/build Debug/driver, env OPT-3 Final default, profiling bật Help > Long Project Profiling (5 s). Backup project copy. Overlay 6 file vào fa11663 và Rebuild; không đổi CMakeLists root, không thêm env. Không lặp toàn bộ L1/L2/36 phút. Nếu build FAIL gửi lỗi compile đầu tiên.
- R1 — New từ Timeline đang có frame: mở project dài, chờ source/audio ổn định, play/seek video một đoạn, pause (frame phải còn đúng trước reset); New Project (save/discard bản sao theo ý), để idle30s. Preview trống/placeholder, không ảnh cũ, không Loading treo; minimize/restore nếu thuận tiện; clip/media0, plan/cache/analyzer zero như marker và periodic samples. Proxy disk packs giữ lại; nếu jobActive ở reset, chờ cancel hoàn tất.
- R2 — Open lại project dài, kiểm tra restored Preview source/position, Timeline/Effects/Audio đúng project; Play/Seek vài lần. Thoát Timeline mode về Source (để có Source Analyzer ready/PCM>0 nếu có thể), pause rồi New Project; idle30s. So với R1 logical reset, không ép WS về đúng startup, so private commit/handles/trend.
- R3 — New/Open khi Source Analyzer còn Analyzing, nếu thuận tiện: từ bản project có Preview reference nguồn dài hoặc vào Source mode bắt đầu analysis, ngay khi analyzing (không đang media import/export/drag) chọn New hoặc Open project khác, chấp nhận save/discard. Không thông báo analysis lỗi của project cũ, không xuất hiện ảnh/PCM cũ sau 30s; marker reset zero. Nếu không tạo được trạng thái đang phân tích, ghi NOT RUN, không tự PASS.
- R4 — Restore New/Open project mới có media: mở lại project dài hoặc project test ngắn khác, xác nhận đúng source, không mất Preview, Source Play/Pause/Seek, Timeline Play/Pause/Seek qua cut, hình/audio sync; Save/Open đúng timeline & effects. Không bắt buộc fix 3 proxy unsupported, Fit/Follow ở scope này. Nếu R3 không thử, ít nhất lặp R1/R2 để quan sát.
- R5 — Smoke OPT-3: project benchmark ngắn QSV+Bars hoặc project ngắn quen thuộc, profiler off, export một lượt, marker Final selection default/contiguous default và accounting PASS, file mở đúng, Cancel/re-export nếu thuận tiện; không yêu cầu 12 lượt benchmark. Không dùng project dài 24min để đo export vòng này.
- Gửi Build PASS/FAIL, R1–R5 PASS/FAIL/NOT RUN và ghi chú, các dòng WFS-OPT4.2a project-reset + WFS-OPT4.1 của R1–R4, full export profile R5. Nếu ảnh cũ còn hiện hoặc lỗi restore, ghi source/timeline mode và thời điểm. Không cần gửi lại toàn bộ log 36 phút. Chờ runtime verification, không tự chuyển OPT-4.2b trước quyết định. Baseline nghiệm thu vẫn ce50d59.

### 17.5. Báo cáo kiểm thử OPT-4.2a — 04/12/2026
- User báo runtime b7f127c, R1 (New từ Timeline), R2 (New từ Source Preview), R3 (đang phân tích Audio), R4 (restore/playback), R5 (Export smoke) tất cả PASS, không ghi chú lỗi. Dòng Build vẫn nguyên "PASS / FAIL" từ mẫu, chưa chọn rõ; không tự ghi Build PASS độc lập. Ghi nhận manual functional PASS do người dùng báo, chưa nghiệm thu toàn bộ do thiếu log mới.
- Đọc trực tiếp file OPT-4.2a.txt: 2264275 bytes, 15154 dòng, SHA256 3ab1a17a08b3103555282c5f664abc89e15744c81f2fe9cb771ce4019d1da19c. Phần dòng 1–15081 có 2244877 ký tự tính LF cuối, 433 JSON WFS-OPT4.1 seq1..433, start0/stop2156457ms, trùng số dòng, độ dài, thời lượng và các mốc cụ thể của log OPT-4.1 đã phân tích mục 16.5; không có file cũ trực tiếp để hash-compare byte-for-byte. Dòng15083 "R5 Profile", từ15084 là profile export. Không có WFS-OPT4.2a project-reset, không có preview hoặc playerSourcePresent trong bất kỳ mẫu nào. Mẫu cuối media/clip0, source ready=true, duration65805ms, PCM23216128 B/capacity33554414 B, planEnd1447174ms, segments8, position21640ms, WS228864000/private227819520 B, handles3170, giống đúng OPT-4.1. Dữ liệu phần tài nguyên có dấu hiệu rất rõ là log cũ gắn thêm profile R5; không dùng để kết luận bản b7f127c reset FAIL, cũng không suy ra PASS/giảm RAM. Khả năng nhầm log hoặc chạy binary cũ cần phân biệt bằng marker mới; commit SHA chưa embedded.
- R5 profile riêng hợp lệ: Intel QSV 1920x1080@30fps, Qt6.12.0 Win11 26H2 x86_64, AV1 yuv420p source30/1, RGBA input/nv12 requested/quality23. Total25.35s, overall33.73fps,1.12x; probe.07 audio.09 mix.15 render24.93 finalize.10 save.02. Detailed render24927.701ms/frame29.138ms P9534 max359.160. Frame input8172.653ms mean9.559, decoder-read8138.371 mean9.552, wait5962.718 copy1673.029; current-bands982.043 mean1.149, pcm110.006 mean.129 FFT795.919 mean.931; compose8972.654 mean10.494, effect-state162.422 mean.190, canvas-setup4046.156 mean4.732, storage8.079 mean.009, canvas-copy3790.748 mean4.434 P956 self8.176, contiguous3782.573 mean4.424, painter-begin244.733 mean.286, spectrum-state459.321 mean.537, bars4213.489 mean4.928, painter-end3.873 mean.005; send6726.988 mean7.868, write6221.952 mean7.277. Summary compose10.506/FFT1.152/send7.869 vs detailed nested metrics above; do not conflate. 855 scheduled/video/fast, direct/reference/gap0, raw851/held4/recovery0, decoder starts1, fresh2/reused849, decoder7058534400 B/encoder7091712000 B, PCM855 calls7002496 B, alloc/reuse1/854. OPT-3 Final Canvas copy selection default; contiguous default855/row0/fallback0, contiguous bytes7091712000, logical memcpy855; analysis off eligible/selected/valid/skipped0. Canvas/copy/Profile accounting all PASS; MP4 output5061951 B matches historical QSV Bars size, not proof pixel/hash. R5 smoke PASS for expected export path; one run not performance benchmark or proof of exact runtime SHA. No new source modifications.
- Next: do not repeat full long-project test or R5. Ask user to verify build result (Build PASS if successful), clear Qt Creator Application Output, enable Help > Long Project Profiling (5 s), open project with saved Source Preview and wait Analyzer Ready (PCM>0 if possible), seek/play/pause then New Project; idle ~30s; copy fresh WFS-OPT4.2a project-reset marker and a few periodic WFS-OPT4.1 samples before and after. If convenient include New from Timeline mode too; no need all R1–R5 repeated. Check marker phase, PCM/capacity/duration0 ready/parsing false; planEnd/segments/position0; preview payloads0 committed/sinkFrameValid/nativeVisible false; empty model stays empty. If marker absent after New, check correct six files/build executable, not assume failure. After valid fresh reset data, conclude targeted acceptance and proceed only with user approval to OPT-4.2b. Baseline nghiệm thu chính thức ce50d59; no merge main, no runtime changes, Qt fixture still not independently run.

### 17.6. Xác minh log bổ sung và nghiệm thu OPT-4.2a — 04/12/2026
- Đã đọc trực tiếp Pasted text.txt (44463 bytes, 91 dòng, SHA256 a418e3fc7f931d7969c43d1a19ff04a80af03714da27da2851cb82d673eca1e6). Log Qt Creator restart executable Desktop_Qt_6_12_0_MSVC2022_64bit_Debug; 20 JSON WFS-OPT4.1 seq1..20 liên tục, t0..95000ms (start +19 samples, chưa có stop trong đoạn gửi), 2 marker WFS-OPT4.2a project-reset (dòng11 và76), tất cả samples có preview/playerSourcePresent. Xác nhận đúng tính năng mới của ứng viên, không embedded SHA để chứng minh binary bit-exact. Runtime chạy được, build sử dụng được theo log và báo cáo R1–R5; dòng Build PASS / FAIL ban đầu chưa chọn, không có compile log độc lập. GitHub compare delivery/opt4.2a-project-lifecycle với b7f127c737e3ea0bccc1cb94a596c2e9cc390c40: identical ahead0 behind0.
- Marker1 trước khi restore project dài (giữa seq2 và3), marker2 khi New Project (giữa seq6 và7). Hai JSON marker giống nhau, phase before-document-restore. Cả hai: playerSourcePresent=false; preview committed=false, committedPtsUs=-1, video/seek/hold/backgroundPayloadBytes=0, sinkFrameValid/nativeVisible/nativeHudVisible/timelineBlank/timelineStill=false; analyzer ready/parsing=false, durationMs/pcmPayloadBytes/pcmCapacityBytes=0; playback active/running/preloaderBusy=false, positionMs/planEndMs/videoSegments/effectItems/videoAnimationClips/frameCacheImages/frameCachePayloadBytes/preparedBoundaryPayloadBytes=0; proxy attempted/desired/ready/failed/readyPackDiskBytes/residentIndexEntries/residentIndexPayloadBytes=0, jobActive=false; TimelineAudio sources/ready/failed/queued/regions/readyPcmDiskBytes/peak/readAhead/pending payload=0, decodingOrScanning/scanning/sinkActive/deviceFailed=false. Retained disk proxy packs not deleted.
- Loaded project seq3–6: media9, tracks4, clip records16, clipEnd1447174ms, duration1896223ms, playhead75000ms, zoom12, historyStates1, historyClipRefs16, keyframes0; Source Analyzer ready=true/parsing=false/duration65805ms, PCM23216128 B (22,14MiB), capacity33554414 B (~32MiB); preview committed=true/PTS0/sinkFrameValid=true/videoPayload2073600 B (1,98MiB), playerSourcePresent=true. Playback inactive and planEnd/segments already0 before reset, so this log independently verifies reset target zero but does NOT exercise nonempty Playback Plan/Frame Cache or in-flight analyzer cancellation. Those scenarios covered by user's manual R1/R3 PASS, not new telemetry or automated Qt results.
- Before New at seq6 (24998ms): audio ready8/failed0/sources8, ready PCM disk277877116 B (265,00MiB), peaks/waveforms57908 B, proxy desired/attempted9, ready6/failed3, registered pack923333420 B (880,56MiB), index67429 entries/2157728 B. After New seq7–20: all 14 samples remain blank media/clip/PCM/capacity/plan/preview/frame/cache/audio/proxy counters zero, historyStates1/index0/clipRefs0, playhead0, UI duration60000ms and zoom48 expected for blank template. Analyzer/preview source false and no stale payload reappearance. Independent Source reset verification PASS, no need repeat 36min log or R5.
- Process at seq1 WS178970624 B (170,68MiB), private88711168 B (84,60MiB), handles2683. Seq6 before reset WS432513024 B (412,48MiB), private343310336 B (327,41MiB), handles3179, system available2291994624 B (2185,82MiB). Seq7 t29997ms after reset WS296529920/private203055104 B (282,79/193,65MiB), seq8 t34998ms WS246185984/private138272768 B (234,78/131,87MiB). Seq20 t95000ms WS187891712/private138055680 B (179,19/131,66MiB), handles3072, available2785042432 B (2656,02MiB). Before→end WS down233,29MiB (56,56%), private down195,75MiB (59,79%), available up470,21MiB. Private stable ~131–132MiB after seq8. Windows peakWorkingSet450334720 B (~429,47MiB). Mean snapshot build2,585135ms/max3,7013ms. These are within-session lifecycle observations, not controlled speed benchmark or causal quantification of each optimization; no proof all leaks absent, no requirement WS/handles return exact startup, no FFmpeg/GPU aggregate memory claim.
- Warnings: two QIODevice::read (QProcess): device not open before first reset marker, source call site not established. Also Qt FFmpeg av1_mf/hevc_mf MFT discovery warnings during opening media; Source ready/preview valid and reset pass afterward. Not evidence of crash/failed reset; retain as known observations for diagnosis if repeated. Earlier executable was explicitly stopped by Qt Creator before new run, not established crash. No reported new functional error. Do not suppress warnings blindly.
- Proxy remaining problem confirmed: 6 previously valid packs reused (a164f2be 83ms/56561 frames, e2e1fdf9 16ms/928, e819e394 17ms/1972, 127f6d8b 19ms/2639, aa5ffa88 25ms/3732, 6fc51892 17ms/1597). Three source IDs 954431f8 (57ms),4146393c (54ms),25b83be3 (55ms) remain unavailable unsupported-timing-or-format. Same IDs as 4.1; no reason to weaken guards or assume exact rejected metadata field. Need targeted OPT-4.2b diagnostics before compatibility/scheduling fixes. Do not copy personal path/location metadata into handover.
- **OPT-4.2a ACCEPTED/PASS** on b7f127c737e3ea0bccc1cb94a596c2e9cc390c40, 04/12/2026: user functional R1–R5 PASS, R5 QSV Bars25,35s/33,73fps/1,12x/855 contiguous frames/3 accounting PASS (17.5), fresh reset markers and 14 blank samples PASS (17.6). No separate Qt fixture run, no fresh nonempty plan/cache or cancellation telemetry in this session; document evidence scope. Use b7f127c as accepted development base for next OPT-4 substage, stable completed OPT-3 Final baseline ce50d59 remains rollback/final milestone until OPT-4 Final. No runtime changes, no main merge. Only handover updated in this turn. 
- Next proposal: OPT-4.2b — Proxy Compatibility & Idle Preparation, direct base b7f127c. First distinguish eligibility rejection with sanitized metadata/reason codes, job cancellation and waiting-for-idle status. Keep existing strict validation, decoder fallback and budgets pending evidence. Retest the three same failed sources, valid pack reuse and long-source quality retry; consider bounded idle scheduling improvements only after analysis. Fit Timeline/Follow Playhead remains 4.3a. Await user approval; no new code/branch yet.

## 18. OPT-4.2b — Proxy Compatibility & Idle Preparation (04/12/2026)

### 18.1. Phạm vi và quyết định
- Người dùng yêu cầu bắt đầu OPT-4.2b. Căn cứ mục 16.5/17.6: ba source IDs `954431f8`, `4146393c`, `25b83be3` đều thất bại nhanh ngay metadata inspect (54–57ms ở 4.2a), sáu pack hợp lệ được reuse. 127f6d8b từng bị cancel9 lần trước Ready trong 4.1. Không đủ bằng chứng biết predicate metadata nào gây lỗi, không quy hết seek chậm cho Proxy hoặc nhầm queue waiting với encode failure.
- Base trực tiếp `b7f127c737e3ea0bccc1cb94a596c2e9cc390c40`, 4.2a ACCEPTED/PASS, compare branch identical trước triển khai. Baseline Final đã nghiệm thu toàn giai đoạn trước là `ce50d59`. Chia 4.2b thành 4.2b.1 chẩn đoán rõ lý do reject/cancel/idle state và 4.2b.2 compatibility/scheduling fixes theo log. Quyết định giữ tất cả eligibility và idle-only cancellation/start permissions ở vòng đầu, không tự nới PTS hoặc tăng budget; không yêu cầu user xóa cache/encode lại nguồn hợp lệ. Chưa khắc phục ba nguồn thất bại, chưa tối ưu lịch thực sự, chưa nghiệm thu 4.2b. Fit Timeline/Follow Playhead ở 4.3a; không đổi lifecycle/Export/Preview đang được nghiệm thu.

### 18.2. Bản 4.2b.1 diagnostic đã triển khai
- Branch `delivery/opt4.2b-proxy-diagnostics`, runtime `321a846a97f06b7689c981d500670329a2476322`. GitHub compare direct base ahead11/behind0 merge-base chính xác b7f127c; 8 runtime/build files + 3 test files. Branch compare head identical, đã fetch cả 8 file theo SHA. Không merge main.
- `721038a`: new timelineproxymetadatapolicy.h (QtCore inline). Inspection result reason/durationUs/verifySourceSar/evidence; di chuyển inspect cũ và tách first rejected condition. Giữ nguyên string parsing zero-based format/stream start, one video stream/no attached picture, SAR1:1 hoặc unspecified với frame verification, dimensions>=2, bảy pix_fmt cũ, field_order, HDR transfer/BT2020 primaries/color space, reject mọi rotate tag/rotation side data/display matrix (kể cả zero), duration >0 hữu hạn <=3600s và rounded microseconds>0. Không đổi quyết định eligible; tiny positive duration rounding zero vẫn reject như worker cũ. Lý do: metadata-invalid-json, metadata-format-start-invalid/nonzero, metadata-sar-type, metadata-video-count, metadata-attached-picture, metadata-sar-unsupported, metadata-dimensions, metadata-pixel-format, metadata-field-order, metadata-hdr-transfer, metadata-bt2020-primaries, metadata-color-space, metadata-rotation-tag/rotation-side-data/display-matrix, metadata-stream-start-invalid/nonzero, metadata-duration-invalid/limit/rounds-zero; eligible nếu pass. Reason phân loại đầu tiên, có thể nhiều điều kiện cùng vi phạm; side-data rotation có ưu tiên hơn matrix nếu cả hai có mặt, không đổi quyết định reject.
- Evidence allowlist: videoStreams, formatStart/formatDuration, streamStart/streamDuration, timeBase, averageFrameRate/realFrameRate, codec, sar, attachedPic, width/height, pixelFormat, fieldOrder, transfer/colorSpace/primaries, rotationTagPresent/rotationSideDataPresent/displayMatrixPresent và sanitized rotationTag/rotationSideData nếu có. Token max64 chars, identifier/number/ratio allowlist, missing/non-string/empty/redacted markers; không dump raw JSON, filename, GPS/location, tags, creation date, FFmpeg stderr. Đây là chẩn đoán các trường kỹ thuật, không sửa dữ liệu input hoặc logic gate. Không dùng log metadata riêng tư cũ để suy ra reject.
- `81da805`: timelineproxyjobpolicy.h thêm Blockers 13 booleans và busyReason() chọn lý do ưu tiên cố định (timeline-export, source-export, media-import, timeline-playback, player-playing, timeline-frame-wait, timeline-seek, source-seek, timeline-gesture, source-analysis, audio-cache, foreground-process, modal-dialog). Khi ít nhất một blocker true thì busy. MayStart/mayPublish/state/residentFiles và constants idleDelay750/poll250/validate2000ms unchanged.
- `cc726b9` + `8c533d2`: timelineproxystore.h/.cpp. probe dùng nguyên args/timeout30s/cap262144 bytes, thêm RunReport; log `WFS-OPT4.2b probe-failed` sourceId/jobId/stop/exitCode/exitStatus/metadataBytes/probeMs (stopReason dùng chung run nên có token encode-timeout/encode-log-invalid dù đang probe; stage prefix phân biệt). Sau successful probe log `WFS-OPT4.2b metadata sourceId= ... jobId= ... {JSON}` with evidence + eligible/reason/durationUs/verifySourceSar/metadataBytes/probeMs; on reject return exact metadata reason, visible in existing Unavailable selected status. Cache reuse return trước probe như cũ (không có metadata log cho cached sources). Worker prepare jobId monotonic theo store, không reset khi New/Open, log prepare trước launch; ready/unavailable thêm jobId. cancelWork(reason) giữ atomic exchange, erase attempted và capture first reason, jobAgeMs from submission; log cancel-request. Harvest cancelled log same jobId/reason/jobAgeMs/cancelToHarvestMs/retryable (source still wanted)/workerReason. cancelToHarvest includes cooperative stop + poll delay, not pure kill latency; cancelled không vào failed_ và không publish stale result. reset(reason project-reset default), source-left-queue, shutdown; no pause/resume or retry backoff change. hasPendingWork only diagnostic from active/counts, not scheduler permission. No raw source paths.
- `6ab171e`: root CMakeLists adds one new metadata header to source list, no dependencies changed. `29f4652` + `e9e7a72`: timelineplayback.h/.cpp propagates foreground reason, splits main QProcess busy/property source export and analyzer child busy, other busy flags equivalent OR. Explicit playback signal/play-request/Timeline export pause reasons. Service still cancels if busy and invalidates idle clock, rebuilds queue/refreshReady only idle, poll uses same mayStart. WFS-OPT4.2b idle-state emits only on state transitions (settled, blocked:<reason>, queue-update, idle-debounce, idle-permitted) with queueDirty/idleMs/allowStart. settled means no pending queue work, not all sources supported. UI label shows paused: reason or waiting for idle window and Media queue update deferred until idle; selected Unavailable reason precise. Paused label means work deferred/cancelled and may restart, not suspend/resume same process. No changing desired source order/budgets or changing media identity. Reset clears diagnostic state.
- `a4e4019`: mainwindow.cpp changes only five existing cancelProxyWork calls to tag source-export, timeline-export, media-import, media-import-video, media-import-audio. Lifecycle reset/Preview/renderer unchanged. No extra per-frame logging, no new threads; periodic service classification at existing250ms and state transition logs only.
- Preservation checked by exact source equality: timelineproxystore.cpp run() body, index/cache helpers loadIndex through prepare, encode/validation/publish block after eligibility, find() reader all byte-identical with base. Original FFmpeg filter, SAR check, PTS validation, index/JPEG, disk identity and cache reuse, adaptive quality remain. No gate relaxations, no budget changes (512MiB/source, 2GiB/disk, max120000 frames/16 resident sources/3600s). Fallback original media retained. Actual Windows integration behavior still needs test.

### 18.3. Kiểm thử và bàn giao
- `16e6b8b`: tests/previewseek/test_proxy_job_policy.cpp extends prior state/matrix tests; all 8192 combinations of 13 flags check old OR equivalence/reason precedence/mayStart, plus previous 50000 randomized cases. Ran exact fetched source copies at /tmp/wfs-opt42b, git hash-object matched header d55dab7a88880df1fcba94b9d4e13d5f16bf3618 and test 7c2ec3069460b391fbd2bf7686d250ce677b99e1, command g++ -std=c++17 -O2 -Wall -Wextra -pedantic tests/previewseek/test_proxy_job_policy.cpp -o test_proxy_job_policy then execute: **PASS 174661 proxy job policy checks**. This tests policy, not actual Qt worker cancellation/metadata parser.
- `29ef352` + `321a846`: tests/project/tst_proxy_metadata.cpp (blob1b2bcfbbea0ba8cf44c4afa3187e66ffd6afb90a) Qt fixture and tests/project/CMakeLists target tst_proxy_metadata/ctest proxy_metadata. Frozen original inspect code confirmed exact match except function name; data fixtures valid/invalid JSON, timing/type/missing/nonzero/negative-zero, SAR/stream/dimensions/formats/field/color/rotation/duration limits, eligible duration and SAR parity with old inspect, redaction check. Written NOT RUN. Linux container g++/cmake present, qmake6 and Qt6Core/Test pkg-config unavailable. No full Windows/Qt build or new Qt test execution. No GitHub Actions push run. Existing 4.2a Qt fixture still not independently run. No claim full metadata parity verified at runtime.
- [8-file ZIP overlay](https://github.com/Huytrhg/WaveformStudio/archive/7970b783c160f13e9f21072a9a271ddc8320d56f.zip), archive-only commit `7970b783c160f13e9f21072a9a271ddc8320d56f` on delivery/opt4.2b-overlay, tree `79e7c531285a89becd796fd01b74e8d2e536cd99` verified exactly 8 matching blobs. Binary ZIP not downloaded/inspected; Git tree verified. Overlay only onto current b7f127c, not standalone full repo and never merge archive branch. Runtime links pinned at head:
  - [CMakeLists.txt](https://github.com/Huytrhg/WaveformStudio/raw/321a846a97f06b7689c981d500670329a2476322/CMakeLists.txt) 5b9b28c5396c91b74a62b09827e638f60eb4ee36
  - [mainwindow.cpp](https://github.com/Huytrhg/WaveformStudio/raw/321a846a97f06b7689c981d500670329a2476322/mainwindow.cpp) e3756bc8efd8506727d5539c495fa8144c3c2e30
  - [timelineplayback.cpp](https://github.com/Huytrhg/WaveformStudio/raw/321a846a97f06b7689c981d500670329a2476322/timelineplayback.cpp) d807efe716d81fa42626849831b6cac901f456aa
  - [timelineplayback.h](https://github.com/Huytrhg/WaveformStudio/raw/321a846a97f06b7689c981d500670329a2476322/timelineplayback.h) 54aa22732d7c20d8a1ea63907b0f23fcbeff7d43
  - [timelineproxyjobpolicy.h](https://github.com/Huytrhg/WaveformStudio/raw/321a846a97f06b7689c981d500670329a2476322/timelineproxyjobpolicy.h) d55dab7a88880df1fcba94b9d4e13d5f16bf3618
  - [timelineproxymetadatapolicy.h](https://github.com/Huytrhg/WaveformStudio/raw/321a846a97f06b7689c981d500670329a2476322/timelineproxymetadatapolicy.h) 24ca55f94bd9c2e5769600f06ff5c68a1b1ba6ed (new)
  - [timelineproxystore.cpp](https://github.com/Huytrhg/WaveformStudio/raw/321a846a97f06b7689c981d500670329a2476322/timelineproxystore.cpp) c94c83fe8ab281a4346c1724819291346af2ec59
  - [timelineproxystore.h](https://github.com/Huytrhg/WaveformStudio/raw/321a846a97f06b7689c981d500670329a2476322/timelineproxystore.h) a2fbd26c2f0790c799c3c024417dd953220124c3
- Reconfigure CMake and Rebuild in same Qt6.12.0 MSVC2022 Debug kit, no new env. Test files not in overlay; optional Qt fixture via existing tests/project with BUILD_QT_PROJECT_TESTS=ON, target tst_proxy_metadata, ctest -R proxy_metadata --output-on-failure. If compile fails send first diagnostic. Rollback all eight changes to b7f127c (restore seven modified files, remove new header; reconfigure/rebuild) if necessary; no changes to source media or cache directory format.

### 18.4. Kiểm thử Windows — vòng diagnostic đang chờ
- P1 mandatory: clear Application Output, restart fresh runtime 321a846, open saved 24m7s project with same 9 video sources; let Source/Timeline Audio preparation finish, stay idle until queue settled. Do NOT delete cache, change source file, force rebuild 31min proxy. Expected six valid packs reused if still resident and three original rejects get precise new metadata reason. Copy ALL `WFS-OPT4.2b metadata`, `WFS-OPT4.2b probe-failed` if any, `WFS-OPT4.2b idle-state`, `WFS-PROXY prepare/ready/unavailable/cancel-request/cancelled` lines. Existing reused Ready entries may have no metadata lines, expected. Do not assume 9/9 Ready required for diagnostic success. Note selected status for each failed ID, compare identities (if source changed ID can differ).
- P2 optional cancellation scenario: only if an uncached video available (prefer moderate 1–3min, use copy of test project; don't create disk pressure or delete six good packs). Wait until Preparing, initiate Play or Seek while job running; verify cancel-request and matching cancelled jobId/reason, source remains queued/retryable if wanted, no Unavailable caused by deliberate cancel, no impact on playback; Pause then leave idle until retry/settled. If all jobs too fast or no uncached source, NOT RUN and report, do not force costly re-encode. Actual scheduling improvement remains next round.
- P3 regression: Seek/Scrub one known Ready and three failed sources, verify right frame/source and no stuck loading/crash, original decoder fallback works; speed on unsupported may still be slower, do not expect compatibility fix yet. Save/Open or New from Preview once, confirm 4.2a reset and reused packs as before. Optional short QSV Bars smoke if convenient, no rerun 12 benchmark/36min log or long export. Profiling timer optional; new diagnostics always emitted independently, no environment variable needed. Record Build PASS/FAIL, P1/P2/P3 status/observations and fresh log. Keep only technical log lines, avoid raw ffprobe personal metadata.
- After data, analyze actual first reject predicates; if multiple reasons or further metadata needed, inspect those fields safely. Design 4.2b.2 narrowly with original playback parity/timestamp/color/orientation validation and bounded scheduling changes supported by cancellation evidence. No blind normalize timestamps/accept display matrix, no background decode during real playback, no budget increase without evidence. User approval before further changes. 4.2b.1 candidate not yet accepted; accepted development base b7f127c, stable OPT-3 Final ce50d59, no merge main.

## 19. Tiếp nhận khi mở chat mới
**OPT-4.2b.1 diagnostic đang chờ Windows validation — 04/12/2026:** user approved start; candidate `321a846a97f06b7689c981d500670329a2476322` (delivery/opt4.2b-proxy-diagnostics), direct base accepted b7f127c, 8-file overlay archive-only `7970b783c160f13e9f21072a9a271ddc8320d56f`. Exact metadata reason + allowlisted evidence WFS-OPT4.2b metadata/probe-failed, idle-state transitions, WFS-PROXY jobId/cancel reason/age, no eligibility/scheduler/budget/encode/index changes. C++ job policy PASS174661 checks; Qt metadata fixture written NOT RUN, Windows build pending. P1 same9 sources fresh logs (6 reused/3 rejected expected), P2 optional live cancellation, P3 fallback/preview reset regression. No need to delete cache or repeat long project benchmarks. See section18; no compatibility/scheduling fix yet, wait logs then propose 4.2b.2. OPT-4.2a ACCEPTED/PASS b7f127c, R1–R5 user PASS, R5 25,35s all accounting PASS, fresh reset 20 samples/95s/2 markers/14 blank samples stable, PCM22,14MiB/capacity32MiB→0, private327,41→131,66MiB, WS412,48→179,19MiB. Qt fixture not run. Three old proxy IDs 954431f8,4146393c,25b83be3, see17.5–17.6. OPT-3 Final ce50d59 stable completed-stage baseline/rollback; no main merge. Fit/Follow remains4.3a.
**ĐỌC TRƯỚC:** OPT-3 đã hoàn thành, baseline hiện tại `ce50d59f1572edc5d335e9274696955f84a2885c` trên `delivery/opt3-final`, xem mục 15.3–15.4. Các trạng thái baseline cũ trong lịch sử dưới đây đã được thay thế bởi mốc Final. Không dùng nhánh tài liệu để build.
Đọc hồ sơ tại https://github.com/Huytrhg/WaveformStudio/blob/docs/project-handover/HANDOVER.md và đối chiếu nhánh/commit runtime. OPT-3.2 ACCEPTED/PASS: A/B/C, D1–D3, E1–E3, F1–F3, G1–G2, fallback và accounting đã PASS qua kiểm tra runtime; test pixel parity tự động chưa có kết quả xác nhận riêng. OPT-3.3 ACCEPTED/PASS: A/B/C, D1–D3, E, F1–F2, G1–G2 và accounting đã PASS qua runtime; test tự động chưa có xác nhận riêng. Baseline nghiệm thu mới `50c6db8` trên `delivery/opt3.3-frame-transport`. Đọc mục 7 trước khi tiếp tục. OPT-3.4a `41539b6` trên `delivery/opt3.4-encoder-pipeline` đã đo A/B/C: accounting PASS, tốc độ không đạt mục tiêu, không nghiệm thu; D–G chưa báo cáo. Baseline vẫn `50c6db8`. OPT-3.4b `c8c8972` trên `delivery/opt3.4b-dedicated-encoder-worker` đã đo A/B/C: accounting PASS nhưng không đạt hiệu năng, không nghiệm thu; D–G chưa báo cáo. Xem mục 8.7–8.8. Baseline nghiệm thu vẫn `50c6db8`, đề xuất khôi phục đúng ba file runtime từ baseline (đã xác minh link), không trộn với 3.4a/b. OPT-3.5a đã rà soát mã nguồn, OPT-3.5b đã triển khai ứng viên riêng. Người dùng xác nhận driver Intel UHD 32.0.101.7092 và 4/4 kiểm tra nhanh PASS; đủ profile A/B/C sau cập nhật: 21,92/25,58/27,77 s, 39,00/33,42/30,79 FPS, accounting PASS; A/B QSV ổn định, C chậm hơn 8,14% trong mẫu đo. Giữ driver mới, xem mục 9. Mốc tham chiếu môi trường mới là tạm thời (một lượt đo mỗi bài). OPT-3.5a rà soát tĩnh đã hoàn thành, mục 10: khả thi về API/geometry nhưng hiệu năng/chất lượng chưa đo. OPT-3.5b `4a27882` trên `delivery/opt3.5b-gpu-bars-prototype` đã bàn giao 5 file runtime (mục 11), CPU mặc định, GPU opt-in qua WFS_EXPORT_GPU_BARS=1, validation tùy chọn qua WFS_EXPORT_GPU_VALIDATE=1. B1/C1/B2/C2 đã đo thành công: B CPU/GPU 27,20/26,74 s, C CPU/GPU 27,10/28,10 s; UHD 730 GPU 855/855, accounting PASS, compose chậm hơn CPU, truyền/đồng bộ/row-copy >96% gpu-compose. Không đạt tốc độ, không nghiệm thu; validation/A bypass/D–G chưa báo cáo. Xem mục 11.4–11.5. Khuyến nghị CPU mode và khôi phục đúng baseline 50c6db8, OPT-3.5c `915e218` trên `delivery/opt3.5c-cpu-canvas-analysis` đã bàn giao 5 file runtime, giữ production RGBA và tách Canvas stages; WFS_EXPORT_CANVAS_ANALYSIS=1 opt-in probe 4 formats trên tối đa 8 frame Bars thực, không thay output. Test Recorder C++ PASS 30014 checks (verified blob hashes), Qt test tự động chưa chạy; runtime 3 profile thành công, B1/C1 theo nhãn đều QSV OFF 25,44/25,47 s, B2 QSV ON 25,74 s (probe overhead 328,156 ms). Canvas/Profile accounting PASS, row copy ~96,3–96,4% Canvas, 4 formats exact trên 8 mẫu; tốt nhất RGBA premult tiết kiệm 0,711 ms/frame trong probe, chưa đạt ngưỡng 2 ms. C libx264 bổ sung đã nhận (Analysis ON 29,15 s, overhead 360,448 ms, row copy 6,126 ms/frame, 4 format exact trên 8 mẫu, RGBA premult chỉ tiết kiệm 0,373 ms). Không dùng Total ON làm mốc OFF. Giữ RGBA. OPT-3.5d `9ec8d0f` trên `delivery/opt3.5d-contiguous-canvas-copy` từ 915e218 đã bàn giao 3 file runtime, row reference mặc định, WFS_EXPORT_CANVAS_CONTIGUOUS_COPY=1 opt-in, analysis OFF khi benchmark. Profiler C++ PASS 30016 checks; Qt test tự động chưa chạy, người dùng đã xuất thành công 4 profile Analysis OFF. B row/contiguous 25,50/24,80 s; C 26,54/25,77 s; canvas-copy 5,576/4,534 và 5,386/4,539 ms/frame; accounting PASS, 855/855 contiguous khi opt-in; cải thiện copy 18,69/15,72%, total 2,75/2,90%, chưa đạt khoảng 2 ms/frame. Đã nhận 8 lượt bổ sung, đủ 12/12 accounting PASS, median QSV row/contiguous 25,50/24,77 s (-2,86%), x264 26,37/25,09 s (-4,85%), copy giảm 1,102/1,209 ms/frame (19,55%/21,88%), mọi lượt contiguous nhanh hơn mọi lượt row cùng encoder. Chưa đạt mục tiêu ~2 ms/frame; người dùng đã đồng ý giữ 9ec8d0f và bắt đầu OPT-3.6 final regression. Không cần benchmark B/C thêm, chưa nghiệm thu/chưa đổi default. Runtime 9ec8d0f, WFS_EXPORT_CANVAS_ANALYSIS=0, WFS_EXPORT_CANVAS_CONTIGUOUS_COPY=1. A QSV Direct đã PASS routing/accounting và hiệu năng trong lượt đo: 21,74 s, 39,33 FPS, 855 direct, 0 Canvas Copy, 3 accounting PASS (mục 14.3). Người dùng đã xác nhận D1–D3/E1–E3/F1–F2/G1–G2/H 11/11 PASS trên 9ec8d0f. Checklist runtime A–H 14/14 PASS (mục 14.4), không cần đo lại. Test Qt tự động chưa chạy xác nhận, không suy diễn padded/parity PASS. Người dùng đã đồng ý và đã đóng gói OPT-3 Final `ce50d59` trên `delivery/opt3-final` từ 9ec8d0f; chỉ timelineexport.cpp thay đổi, default contiguous khi env copy không tồn tại, 0 row reference, 1 opt-in, analysis off. Marker OPT-3 Final selection default. Diff PASS, profiler độc lập chạy lại PASS 30016 checks. Đã nhận Final A/B/C 21,80/24,79/25,74 s, cả 3 default/contiguous default, Analysis OFF, routing/accounting PASS. Freeze OPT-3 FINAL ACCEPTED/PASS tại ce50d59 trên delivery/opt3-final (mục 15.3–15.4); baseline lịch sử 50c6db8. D–H đã PASS trên 9ec8d0f; Qt parity/padded/ownership và Final override R chưa chạy xác nhận riêng, chưa có đánh giá chất lượng độc lập trên Final. Không merge main, không tạo tag/release, không sửa runtime trong lượt Freeze. Chú ý khác biệt OS 25H2 → 26H2, canvas-setup/encoder-send tăng dù tổng thời gian giảm. Giữ quy trình chỉ bàn giao file runtime thay đổi, cập nhật hồ sơ GitHub sau mỗi bước, không bắt đầu sửa OPT-3.4 trên baseline cũ hoặc nhánh chưa xác minh.

# Đặc tả thuật toán waveform 2 đường cong 2 màu đối xứng

Nov 30, 2026 · @Huytr

## 1. Điểm cần hiểu trước

Hình dạng đường cong **không** lấy từ phổ tần số: nó là các "gò" (bump) di chuyển ngẫu nhiên nhưng xác định theo thời gian `t`, còn âm thanh chỉ nhân biên độ và làm tăng độ sáng neon.

- Mỗi khung hình chỉ phụ thuộc `(t, L)` và các tham số, nên kết quả tái lập được.
- Vẽ bằng nét (stroke) 2D có làm mờ phát sáng, không tô vùng giữa 2 đường.
- Dùng số thực 64-bit. Toạ độ y hướng xuống như canvas.

## 2. Đầu vào mỗi khung

Mỗi khung cần hai giá trị: `t` (giây) và `L` ∈ \[0,1\] (mức âm lượng trung bình).

- `t`: khi xem trực tiếp là vị trí phát của audio; khi xuất offline là `i / fps`.
- `L`: lấy mảng phổ `freq[0..1023]` (byte 0..255), đặt `usableLen = floor(1024 × 0.75) = 768`, rồi `L` = trung bình của `freq[floor(k / n × usableLen)] / 255` với `k = 0..n-1`. Chưa có audio thì `L = 0.05`.

Cách có `freq`: FFT cỡ 2048 trên PCM mono, cửa sổ Hann.

```
mag = |X_k| / 1024
db  = 20 * log10(mag * 6 + 1e-8)
v   = clamp((db + 100) / 70, 0, 1)
s_k = s_k_truoc * 0.82 + v * 255 * 0.18     // làm mượt theo thời gian, đặt lại s về 0 khi bắt đầu xuất
freq[k] = round(s_k),  k = 0..1023
```

Cách này khớp với `AnalyserNode` của Web Audio (fftSize 2048, smoothing 0.82, dải −100..−30 dB).

## 3. Tham số và giá trị mặc định

| Tên | Mặc định | Ghi chú |
| --- | --- | --- |
| `n` (số điểm mẫu dọc đường cong) | 64 | 16..160 |
| `posX`, `posY` (%) | 50, 85 | tâm trên canvas |
| `size` (%) | 70 | chiều rộng so với canvas |
| `amp` (%) | 100 | 10..250 |
| `colorA` | `#ffffff` | màu đường "hiện tại" |
| `colorB` | `#ffe600` | màu đường "trễ pha" |
| `numBumps` | 2 | 1 hoặc 2 |
| `moveSpeed` | 1.0 | thanh trượt chia 10 |
| `shapeSpeed` | 1.0 | thanh trượt chia 10 |
| `lag` | 0.12 | thanh trượt chia 100, đơn vị giây |
| `glow` | 1.0 | thanh trượt chia 10 |

## 4. Hình học

`CW`, `CH` là kích thước canvas tính bằng pixel.

```
cx = CW * posX / 100;   cy = CH * posY / 100
totalW = CW * size / 100;   startX = cx - totalW / 2
maxH = CH * 0.20 * amp / 100
step = totalW / (n - 1)
lineWidth = max(2, (totalW / n) * 0.16)
```

## 5. Hàm gò `bumpHeight(f, t, L)`

`f` ∈ \[0,1\] là vị trí ngang chuẩn hoá dọc đường cong. Mỗi gò có tâm trượt mượt sang một đích ngẫu nhiên mới ở mỗi chu kỳ, biên độ bật nhanh rồi tắt dần.

```
prand(s): x = sin(s * 127.1 + 311.7) * 43758.5453123;  return x - floor(x)   // floor về -∞
smoothstep(x) = x*x*(3 - 2*x)
AMP = [1.0, 0.62]

total = 0
for k in 0 .. numBumps-1:
    cycleLen = (1.1 + 0.6*k) / moveSpeed
    cp    = t / cycleLen;  idx = floor(cp);  phase = cp - idx      // phase ∈ [0,1)
    p0 = 0.12 + 0.76 * prand(k*97.13 + idx)
    p1 = 0.12 + 0.76 * prand(k*97.13 + idx + 1)
    pos = p0 + (p1 - p0) * smoothstep(phase)      // tâm gò trượt mượt sang đích mới
    env = min(1, phase / (0.09 / shapeSpeed))^1.5 * exp(-phase * 4.2 * shapeSpeed)   // bật nhanh, tắt dần
    total += env * exp(-0.5 * ((f - pos) / 0.16)^2) * AMP[k]       // gò hình Gauss, sigma = 0.16
return min(1.4, total) * (0.35 + 1.1 * L)
```

## 6. Năng lượng gò và độ sáng neon

`bumpEnergy` là bản của mục 5 không có hệ số Gauss theo `f`; nó điều khiển độ sáng của nét vẽ.

```
với mỗi k:  phase_k tính như mục 5
    e_k = min(1, phase_k / (0.09 / shapeSpeed))^1.5 * exp(-phase_k * 4.2 * shapeSpeed) * AMP[k]
bumpEnergy(t, L) = min(1.5, max_k(e_k) * (0.35 + 1.1 * L))
glowBoost = 1 + bumpEnergy(t, L) * 1.6 * glow
```

## 7. Dựng 4 đường gấp khúc

Hai đầu đường cong thu về đường nền nhờ `edge = sin(π·f)`. Đường B dùng cùng công thức nhưng dịch thêm `lag` giây; phần dưới là ảnh đối xứng qua `y = cy`.

```
với i = 0 .. n-1:
    x = startX + i * step;  f = i / (n - 1);  edge = sin(PI * f)
    h1 = edge * maxH * bumpHeight(f, t,       L)
    h2 = edge * maxH * bumpHeight(f, t + lag, L)
    line1Top = (x, cy - h1)    line2Top = (x, cy - h2)
    line1Bot = (x, cy + h1)    line2Bot = (x, cy + h2)
```

## 8. Thứ tự vẽ và nét neon

Nền (ảnh/video) và các hiệu ứng khác vẽ trước, rồi vẽ 4 nét theo đúng thứ tự:

1. `stroke(line1Top, colorA)`
2. `stroke(line2Top, colorB)`
3. `stroke(line1Bot, colorA)`
4. `stroke(line2Bot, colorB)`

**Dựng đường mượt** qua danh sách điểm `p[0..m-1]`:

```
moveTo(p0)
với i = 1 .. m-2:  quadraticCurveTo(control = p[i], end = trung điểm(p[i], p[i+1]))
lineTo(p[m-1])
```

**`stroke(pts, color)` gồm 3 lượt**, `lineCap = round`:

- **Lượt A:** nét màu `color`, độ dày `lineWidth`, đổ bóng cùng màu với `shadowBlur = lineWidth * 2.2 * glowBoost`.
- **Lượt B:** chỉ chạy khi `glowBoost > 1.05`. Nét màu `color`, độ dày `lineWidth * 1.05`, `shadowBlur = lineWidth * 3.4 * glowBoost`.
- **Lượt C (lõi sáng):** tắt đổ bóng, độ dày `max(1, lineWidth * 0.4)`. Màu là `lighten(color, min(0.85, (glowBoost - 1) * 0.7))` nếu `glowBoost > 1.05`, ngược lại giữ `color`. Trong đó `lighten` làm mỗi kênh `c' = c + (255 - c) * amt`.

`shadowBlur` của canvas là độ mờ Gauss với sigma = shadowBlur / 2. Nếu engine khác không có sẵn, hãy vẽ lại nét với blur Gauss sigma = shadowBlur / 2 bên dưới nét sắc rồi cộng gộp. Dạng này không dùng thanh "Glow neon" chung của các waveform khác, mà dùng `glow` riêng ở mục 3.

## 9. Số kiểm tra

Dùng `numBumps=2, moveSpeed=1, shapeSpeed=1, lag=0.12, glow=1`. Nếu ngôn ngữ đích cho `prand` lệch chút ít do sai số hàm `sin`, hình vẫn đúng về mặt thị giác; chỉ vị trí ngẫu nhiên của gò có thể khác.

| Hàm | Đầu vào | Kết quả |
| --- | --- | --- |
| `prand` | 0 | 0.8193039737561776 |
| `prand` | 1 | 0.10467192550277105 |
| `prand` | 97.13 | 0.6760770340297313 |
| `prand` | 98.13 | 0.1985683987295488 |
| `bumpHeight` | f=0.5, t=0.1, L=0.5 | 0.383977 |
| `bumpHeight` | f=0.3, t=0.5, L=0.5 | 0.101446 |
| `bumpHeight` | f=0.7, t=2.0, L=0.2 | 0.024356 |
| `bumpHeight` | f=0.5, t=5.0, L=0.8 | 0.100724 |
| `bumpEnergy` | t=0.1, L=0.5 | 0.614357 (glowBoost = 1.982972) |
| `bumpEnergy` | t=0.5, L=0.5 | 0.162238 (glowBoost = 1.259581) |
| `bumpEnergy` | t=2.0, L=0.2 | 0.168414 (glowBoost = 1.269462) |

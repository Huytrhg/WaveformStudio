"""WFS Virtual Test Lab: real FFmpeg fixtures, no private/user media.
Usage: python lab_proxy_portrait.py ORIENTATION_TEST INDEX_TEST
Both helpers are built from the repository's C++17 headers/tests.
Requires FFmpeg with display_rotation and showinfo frame-duration support.
"""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

orientation, indexer = (str(Path(p).resolve()) for p in sys.argv[1:3])
SCALE = "scale=w='min(640,iw)':h='min(360,ih)':force_original_aspect_ratio=decrease:force_divisible_by=2:out_color_matrix=bt601:out_range=full,setsar=1,settb=1/1000000,showinfo"


def run(*args, **kwargs):
    return subprocess.run(args, check=True, capture_output=True, **kwargs)


def probe(path):
    return json.loads(run("ffprobe", "-v", "error", "-show_streams", "-show_format", "-of", "json", str(path)).stdout)


def make_source(path, size, sar, vfr=False):
    filters = "drawbox=x=0:y=0:w=60:h=40:color=red:t=fill,drawbox=x=iw-80:y=ih-50:w=70:h=40:color=blue:t=fill,setsar=" + str(sar)
    if vfr:
        filters += ",select='not(eq(mod(n,3),1))'"
    run("ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "lavfi", "-i", f"testsrc2=size={size}:rate=30:duration=3.2", "-vf", filters, "-fps_mode", "vfr", "-c:v", "libx264", "-preset", "ultrafast", "-threads", "1", "-pix_fmt", "yuv420p", "-color_range", "tv", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", str(path))


def encode(source, dest, explicit, transform, check_sar):
    filters = (["showinfo@wfs_source=checksum=0"] if check_sar and explicit else []) + ([transform] if explicit and transform else []) + [SCALE]
    args = ["ffmpeg", "-hide_banner", "-nostdin", "-nostats", "-y", "-loglevel", "info", "-xerror", "-threads", "1", "-filter_threads", "1", "-copyts"]
    if explicit:
        args += ["-noautorotate"]
    args += ["-i", str(source), "-map", "0:0", "-an", "-sn", "-dn", "-vf", ",".join(filters), "-fps_mode", "passthrough", "-enc_time_base:v", "1:1000000", "-c:v", "mjpeg", "-threads", "1", "-q:v", "5", "-pix_fmt", "yuvj420p", "-fs", "536870913", "-f", "mjpeg", str(dest)]
    result = run(*args)
    return result.stderr.decode(errors="replace")


def stamps(log):
    return [(int(n), int(p), int(d), int(w), int(h)) for n, p, d, w, h in re.findall(r"Parsed_showinfo_.*? n:\s*(\d+) pts:\s*(-?\d+).*? duration:\s*(\d+).*? s:(\d+)x(\d+) i:P", log)]


with tempfile.TemporaryDirectory(prefix="wfs-portrait-") as tmp:
    root = Path(tmp)
    for name, size, sar, rotation, vfr in [
        ("legacy-landscape", "320x180", 1, 0, False),
        ("legacy-180", "320x180", 1, 180, False),
        ("clockwise", "320x180", 1, -90, False),
        ("counter-clockwise", "320x180", 1, 90, False),
        ("reported-shape-missing-sar", "1280x720", 0, -90, False),
        ("vfr-missing-sar", "320x180", 0, 90, True),
        ("native-portrait", "180x320", 1, 0, False),
    ]:
        source = root / (name + "-base.mp4")
        make_source(source, size, sar, vfr)
        transform = ""
        if rotation:
            rotated = root / (name + ".mp4")
            run("ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-display_rotation:v:0", str(rotation), "-i", str(source), "-c", "copy", str(rotated))
            source = rotated
        info = probe(source)["streams"][0]
        if rotation:
            side = next(x for x in info["side_data_list"] if x["side_data_type"] == "Display Matrix")
            transform = run(orientation, str(info["width"]), str(info["height"]), str(side["rotation"]), input=side["displaymatrix"].encode()).stdout.decode().strip()
        check_sar = info.get("sample_aspect_ratio", "") in ("", "N/A", "0:1")
        assert check_sar == (sar == 0), info
        manual, auto = root / "manual.mjpg", root / "auto.mjpg"
        mlog = encode(source, manual, True, transform, check_sar)
        alog = encode(source, auto, False, "", False)
        assert manual.read_bytes() == auto.read_bytes(), name + " JPEG parity"
        frames = stamps(mlog)
        assert frames and frames == stamps(alog), name + " timestamp/layout parity"
        assert len(frames) == int(info["nb_frames"]), name + " frame count"
        assert all(w <= 640 and h <= 360 for _, _, _, w, h in frames)
        if rotation in (-90, 90):
            assert all(h > w for _, _, _, w, h in frames)
        if vfr:
            deltas = [b[1]-a[1] for a,b in zip(frames, frames[1:])]
            assert max(deltas) > 1.5*min(deltas)
        log, csv = root / "manual.log", root / "pack.csv"
        log.write_text(mlog)
        csv.write_bytes(run("ffprobe", "-v", "error", "-f", "mjpeg", "-show_packets", "-show_entries", "packet=pos,size", "-of", "csv=p=0", str(manual)).stdout)
        result = run(indexer, str(log), str(csv), str(manual), str(round(float(info["duration"])*1_000_000)), str(int(check_sar)))
        print(name, f"rotation={rotation}", f"filter={transform or 'none'}", f"size={frames[0][3]}x{frames[0][4]}", f"sar={info.get('sample_aspect_ratio','missing')}", result.stdout.decode().strip(), "sha256=" + hashlib.sha256(manual.read_bytes()).hexdigest(), flush=True)
        # A truncated packet list and corrupted source SAR must fail closed.
        original = csv.read_bytes()
        csv.write_bytes(b"\n".join(original.splitlines()[:-1])+b"\n")
        assert subprocess.run([indexer, str(log), str(csv), str(manual), str(round(float(info["duration"])*1_000_000)), str(int(check_sar))], capture_output=True).returncode != 0
        csv.write_bytes(original)
        if check_sar:
            log.write_text(mlog.replace(" sar:0/1 ", " sar:4/3 ", 1))
            assert subprocess.run([indexer, str(log), str(csv), str(manual), str(round(float(info["duration"])*1_000_000)), "1"], capture_output=True).returncode != 0
print("PASS all seven FFmpeg proxy fixtures, exact JPEG and PTS parity, native index and SAR validation")

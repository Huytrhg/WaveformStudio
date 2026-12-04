"""Run with Python 3, FFmpeg/ffprobe 7.1+ (libx264), and test_proxy_policy.

    python test_proxy_timestamp_ffmpeg.py --index-test /path/to/test_proxy_policy

Temporary synthetic clips only; no application cache or user media is touched.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile
from fractions import Fraction


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--ffmpeg", default="ffmpeg")
parser.add_argument("--ffprobe", default="ffprobe")
parser.add_argument("--index-test", required=True, type=Path)
args = parser.parse_args()
index_test = args.index_test.resolve(strict=True)


def run(cmd, check=True):
    return subprocess.run([str(x) for x in cmd], capture_output=True, text=True,
                          encoding="utf-8", errors="replace", timeout=60, check=check)


def us(value):
    # Positive timestamps; nearest integer with ties away from zero.
    return int(value * 1000000 + Fraction(1, 2))


vf = ("scale=w='min(640,iw)':h='min(360,ih)':force_original_aspect_ratio=decrease:"
      "force_divisible_by=2:out_color_matrix=bt601:out_range=full,"
      "setsar=1,settb=1/1000000,showinfo")

with tempfile.TemporaryDirectory(prefix="wfs-proxy-pts-") as tmp:
    root = Path(tmp)
    for irregular in (True, False):
        kind = "vfr" if irregular else "cfr"
        src = root / (kind + ".mp4")
        # Keep nominal 30fps, but place frame 10 just one 1/600s tick
        # after frame 9, rather than one nominal frame interval later.
        pts = r"20*N-if(eq(N\,10)\,19\,0)" if irregular else "20*N"
        run([args.ffmpeg, "-hide_banner", "-v", "error", "-f", "lavfi", "-i",
             "testsrc2=size=320x180:rate=30:duration=1", "-vf", "settb=1/600,setpts=" + pts,
             "-c:v", "libx264", "-threads", "1", "-bf", "0", "-pix_fmt", "yuv420p",
             "-fps_mode", "passthrough", "-enc_time_base:v", "1:600",
             "-video_track_timescale", "600", src])
        probe = json.loads(run([args.ffprobe, "-v", "error", "-select_streams", "v:0",
                               "-show_frames", "-show_streams", "-of", "json", src]).stdout)
        tb = Fraction(probe["streams"][0]["time_base"])
        source_pts = [us(int(f["pts"]) * tb) for f in probe["frames"]]
        duration = us(Fraction(probe["streams"][0]["duration"]))
        assert len(source_pts) == 30 and source_pts[0] == 0
        if irregular:
            assert source_pts[9:11] == [300000, 301667], source_pts
        for rotate in (False, True):
            # Exercise the exact existing orientation filter as well as
            # the unrotated path. The matrix parser has separate tests.
            label = kind + ("-flip" if rotate else "-plain")
            filters = "showinfo@wfs_source=checksum=0," + ("hflip,vflip," if rotate else "") + vf
            packs = {}
            for mode, tb_args, quality in (("default", [], 5),
                                           ("coarse", ["-enc_time_base:v", "1:30"], 5),
                                           ("fine", ["-enc_time_base:v", "1:1000000"], 5),
                                           ("fine-q20", ["-enc_time_base:v", "1:1000000"], 20)):
                pack = root / (label + "-" + mode + ".mjpg")
                log = root / (label + "-" + mode + ".log")
                result = run([args.ffmpeg, "-hide_banner", "-nostdin", "-nostats", "-y",
                              "-loglevel", "info", "-xerror", "-threads", "1", "-filter_threads", "1",
                              "-copyts", "-noautorotate", "-i", src, "-map", "0:v:0", "-an", "-sn", "-dn",
                              "-vf", filters, "-fps_mode", "passthrough", *tb_args,
                              "-c:v", "mjpeg", "-threads", "1", "-q:v", str(quality), "-pix_fmt", "yuvj420p",
                              "-fs", "536870913", "-f", "mjpeg", pack], check=False)
                log.write_text(result.stderr, encoding="utf-8")
                if irregular and mode == "coarse":
                    assert result.returncode != 0 and "Invalid pts" in result.stderr, result.stderr
                    print(label, mode, "expected PTS rejection")
                    continue
                if irregular and mode == "default" and result.returncode:
                    assert "Invalid pts" in result.stderr, result.stderr
                    print(label, mode, "reproduced default encoder PTS collision")
                    continue
                assert result.returncode == 0, result.stderr
                stamps = re.findall(r"Parsed_showinfo_.*? n:\s*(\d+) pts:\s*(\d+).*? duration:\s*(\d+)", result.stderr)
                assert [int(n) for n, _, _ in stamps] == list(range(30)), stamps
                assert [int(p) for _, p, _ in stamps] == source_pts, stamps
                assert all(int(d) > 0 for _, _, d in stamps), stamps
                packets = run([args.ffprobe, "-v", "error", "-f", "mjpeg", "-show_packets",
                               "-show_entries", "packet=pos,size", "-of", "csv=p=0", pack]).stdout
                csv = root / (label + "-" + mode + ".csv")
                csv.write_text(packets, encoding="utf-8")
                assert len(packets.splitlines()) == 30
                # Use the real C++ index/parser/JPEG fixture checks.
                print(label, mode, run([index_test, log, csv, pack, duration]).stdout.strip())
                packs[mode] = pack.read_bytes()
            if not irregular:
                assert packs["fine"] == packs["default"] == packs["coarse"], label
            # Q20 is a bounded additional quantizer, not a timing change.
            # The same source PTS and strict index checks above must pass.
            assert len(packs["fine-q20"]) <= len(packs["fine"]), label
print("PASS FFmpeg timestamp regression (VFR collision, Q20 index, CFR byte parity)")

#!/usr/bin/env python3
"""FFmpeg/TCP contract tests, NOT tests of the Qt C++ implementation.
Run the adjacent CMake/CTest suite with Qt 6.5+ for the actual C++ helper.
"""
import argparse
import hashlib
import json
import shutil
import socket
import subprocess as sp
import tempfile
import time
from pathlib import Path


def source(w, h, n):
    return ['-hide_banner','-loglevel','error','-nostdin','-f','lavfi','-i',
            f'testsrc2=size={w}x{h}:rate=30','-frames:v',str(n),
            '-pix_fmt','rgba','-threads:v','1','-f','rawvideo']


def finish(proc, log):
    rc = proc.wait(timeout=30)
    log.seek(0)
    if rc:
        raise RuntimeError(f'FFmpeg exit {rc}: {log.read().decode(errors="replace")}')


def stream(ffmpeg, args, frame_bytes, count, tcp, consume=None):
    digest, total = hashlib.sha256(), 0
    with socket.socket() as server, tempfile.TemporaryFile() as log:
        server.bind(('127.0.0.1', 0))
        server.listen(1)
        server.settimeout(15)
        endpoint = f'tcp://127.0.0.1:{server.getsockname()[1]}?tcp_nodelay=1' if tcp else 'pipe:1'
        proc = sp.Popen([ffmpeg, *args, endpoint], stdout=sp.DEVNULL if tcp else sp.PIPE, stderr=log)
        conn = None
        try:
            if tcp:
                conn, _ = server.accept()
                conn.settimeout(15)
                conn.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 256*1024)
                time.sleep(0.3)  # deliberately stall the consumer
            frame = bytearray(frame_bytes)
            view = memoryview(frame)
            for index in range(count):
                received = 0
                while received < frame_bytes:
                    target = view[received:min(frame_bytes, received+256*1024)]
                    n = conn.recv_into(target) if tcp else proc.stdout.readinto(target)
                    if not n:
                        raise AssertionError(f'Early/partial EOF at {index}: {received}/{frame_bytes}')
                    received += n
                digest.update(view)
                total += received
                if consume:
                    consume(view)
                if tcp and index % 30 == 0:
                    time.sleep(0.002)
            extra = conn.recv(1) if tcp else proc.stdout.read(1)
            assert extra == b'', 'Extra raw bytes'
            finish(proc, log)
            return total, digest.hexdigest()
        finally:
            if conn:
                conn.close()
            if proc.poll() is None:
                proc.kill()
                proc.wait()
            if proc.stdout:
                proc.stdout.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--long', action='store_true')
    opt = parser.parse_args()
    ffmpeg, ffprobe = shutil.which('ffmpeg'), shutil.which('ffprobe')
    if not ffmpeg or not ffprobe:
        raise SystemExit('FFmpeg and FFprobe must be on PATH')
    start = time.monotonic()
    b = 1920*1080*4
    assert divmod((851*b) % (1 << 32), b) == (333, 1531904)
    print('PASS: 851 full-HD RGBA frames minus 4 GiB = 333 frames + 1,531,904 bytes', flush=True)
    args = source(320, 180, 90)
    reference = stream(ffmpeg, args, 320*180*4, 90, False)
    assert stream(ffmpeg, args, 320*180*4, 90, True) == reference
    print('PASS: 90 raw frames, TCP bytes and SHA-256 identical to stdout reference', flush=True)
    with tempfile.TemporaryDirectory() as directory, tempfile.TemporaryFile() as log:
        output = Path(directory)/'cpu.mp4'
        encoder = sp.Popen([ffmpeg,'-hide_banner','-loglevel','error','-y','-f','rawvideo',
            '-pixel_format','rgba','-video_size','320x180','-framerate','30','-i','pipe:0',
            '-c:v','libx264','-preset','medium','-crf','23','-pix_fmt','yuv420p',str(output)],
            stdin=sp.PIPE,stdout=sp.DEVNULL,stderr=log)
        try:
            assert stream(ffmpeg,args,320*180*4,90,True,encoder.stdin.write) == reference
            encoder.stdin.close()
            finish(encoder,log)
            result = json.loads(sp.check_output([ffprobe,'-v','error','-count_frames','-show_streams','-of','json',str(output)]))['streams'][0]
            assert result['codec_name']=='h264' and result['nb_read_frames']=='90'
            assert (result['width'], result['height']) == (320,180)
            assert abs(float(result['duration'])-3.0) < .002
            sp.run([ffmpeg,'-v','error','-xerror','-i',str(output),'-f','null','-'],check=True)
            print('PASS: TCP decoder -> CPU libx264 medium -> MP4; 90 frames / 3 s; full decode verified',flush=True)
        finally:
            if encoder.poll() is None:
                encoder.kill()
                encoder.wait()
    if opt.long:
        args = source(1920,1080,855)
        reference = stream(ffmpeg,args,b,855,False)
        actual = stream(ffmpeg,args,b,855,True)
        assert actual == reference and actual[0] == b*855 > (1 << 32)
        print(f'PASS: 855 full-HD frames, {actual[0]:,} raw bytes (>4 GiB), identical SHA-256',flush=True)
        print('SHA256:',actual[1],flush=True)
    print(f'Elapsed: {time.monotonic()-start:.2f} s',flush=True)
    print('Scope: protocol tests only. The Qt/Windows application was not compiled or run here.',flush=True)


if __name__=='__main__':
    main()

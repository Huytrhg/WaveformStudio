"""Isolated FFmpeg RGBA transport experiment. NOT a Qt/QSV benchmark.
Run: python lab_export_transport.py [pairs] [frames]
Synthetic H264 source, 24->30 fps, 1080p RGBA, one reusable input and
one copied output frame, libx264/medium. All routes use identical codecs.
"""
import hashlib
import json
import os
from pathlib import Path
import socket
import statistics
import subprocess
import sys
import tempfile
import time

PAIRS=int(sys.argv[1]) if len(sys.argv)>1 else 3
FRAMES=int(sys.argv[2]) if len(sys.argv)>2 else 60
W,H=1920,1080
SIZE=W*H*4


def listener():
    s=socket.socket(socket.AF_INET,socket.SOCK_STREAM)
    s.bind(('127.0.0.1',0));s.listen(1);s.settimeout(20)
    return s


def url(s,opts=''):
    return 'tcp://127.0.0.1:'+str(s.getsockname()[1])+opts


def stop(p):
    if p is not None and p.poll() is None:
        p.kill();p.wait(timeout=10)


def run(source,root,route):
    dec=enc=ds=es=None
    dl=listener();el=listener() if route in ('encoder-tcp','encoder-tcp-bounded') else None
    opts={'reference':'?tcp_nodelay=1','decoder-buffer':'?tcp_nodelay=1&send_buffer_size=1048576','decoder-nagle':'?tcp_nodelay=0','encoder-tcp':'?tcp_nodelay=1','encoder-tcp-bounded':'?tcp_nodelay=1'}[route]
    raw=bytearray(SIZE);canvas=bytearray(SIZE);view=memoryview(raw)
    inhash=hashlib.sha256();output=root/'out.mp4'
    read_calls=send_calls=read_bytes=0;read_ns=copy_ns=send_ns=0
    start=time.perf_counter_ns()
    try:
        with open(root/'decoder.err','wb') as de,open(root/'encoder.err','wb') as ee:
            enc=subprocess.Popen(['ffmpeg','-hide_banner','-loglevel','error','-nostdin','-y','-f','rawvideo','-pixel_format','rgba','-video_size',f'{W}x{H}','-framerate','30','-i',url(el,'?tcp_nodelay=1') if el else 'pipe:0','-an','-c:v','libx264','-threads','2','-preset','medium','-crf','23','-pix_fmt','yuv420p','-movflags','+faststart','-f','mp4',str(output)],stdin=subprocess.DEVNULL if el else subprocess.PIPE,stdout=subprocess.DEVNULL,stderr=ee,bufsize=0)
            if el:
                es,_=el.accept();es.settimeout(20);el.close();el=None
            dec=subprocess.Popen(['ffmpeg','-hide_banner','-loglevel','error','-nostdin','-xerror','-threads','1','-ss','0','-i',str(source),'-map','0:v:0','-an','-sn','-dn','-filter_threads','1','-vf',f'fps=30:start_time=0:round=near:eof_action=pass,scale={W}:{H}:flags=bicubic,setsar=1','-frames:v',str(FRAMES),'-pix_fmt','rgba','-threads:v','1','-f','rawvideo',url(dl,opts)],stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,stderr=de)
            ds,_=dl.accept();ds.settimeout(20);dl.close();dl=None
            for i in range(FRAMES):
                start_read=time.perf_counter_ns();pos=0
                while pos<SIZE:
                    n=ds.recv_into(view[pos:],SIZE-pos)
                    if not n:raise RuntimeError('partial decoder frame')
                    pos+=n;read_calls+=1;read_bytes+=n
                read_ns+=time.perf_counter_ns()-start_read
                t=time.perf_counter_ns();canvas[:]=raw;copy_ns+=time.perf_counter_ns()-t
                # Same raw bytes for all routes. Hash outside individual I/O timing.
                inhash.update(canvas)
                cv=memoryview(canvas);pos=0;t=time.perf_counter_ns()
                while pos<SIZE:
                    n=es.send(cv[pos:pos+1048576] if route=='encoder-tcp-bounded' else cv[pos:]) if es else os.write(enc.stdin.fileno(),cv[pos:])
                    if n<=0:raise RuntimeError('encoder send failed')
                    pos+=n;send_calls+=1
                send_ns+=time.perf_counter_ns()-t
            if ds.recv(1)!=b'':raise RuntimeError('extra decoder bytes')
            if dec.wait(timeout=20)!=0:raise RuntimeError('decoder failed')
            if es:es.shutdown(socket.SHUT_WR);es.close();es=None
            else:enc.stdin.close()
            if enc.wait(timeout=30)!=0:raise RuntimeError('encoder failed')
    finally:
        for s in (dl,el,ds,es):
            if s is not None:s.close()
        stop(dec);stop(enc)
    wall=(time.perf_counter_ns()-start)/1e6
    assert read_bytes==FRAMES*SIZE
    p=json.loads(subprocess.check_output(['ffprobe','-v','error','-count_frames','-select_streams','v:0','-show_entries','stream=nb_read_frames,width,height','-of','json',str(output)]))['streams'][0]
    assert int(p['nb_read_frames'])==FRAMES and p['width']==W and p['height']==H,p
    return dict(route=route,wall_ms=wall,read_ms=read_ns/1e6,copy_ms=copy_ns/1e6,send_ms=send_ns/1e6,reads=read_calls,writes=send_calls,bytes=read_bytes,raw_sha=inhash.hexdigest(),mp4_sha=hashlib.sha256(output.read_bytes()).hexdigest())


def main():
    with tempfile.TemporaryDirectory(prefix='wfs-export-lab-') as d:
        root=Path(d);source=root/'source.mp4'
        subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-y','-f','lavfi','-i',f'testsrc2=size=1280x720:rate=24:duration={FRAMES/30+1}', '-c:v','libx264','-threads','2','-preset','ultrafast','-pix_fmt','yuv420p',str(source)],check=True)
        cases=sys.argv[4].split(',') if len(sys.argv)>4 else ['reference','decoder-buffer','decoder-nagle','encoder-tcp']
        assert cases and 'reference' in cases
        results={k:[] for k in cases};expected=None
        for j in range(PAIRS):
            order=cases if (j+(1 if len(sys.argv)>3 and sys.argv[3]=='reverse' else 0))%2==0 else cases[::-1]
            for k in order:
                r=run(source,root,k)
                identity=(r['raw_sha'],r['mp4_sha'])
                if expected is None:expected=identity
                assert identity==expected,(k,identity,expected)
                results[k].append(r)
                print(json.dumps(dict(round=j+1,**r)),flush=True)
        med={k:{metric:statistics.median(r[metric] for r in v) for metric in ('wall_ms','read_ms','copy_ms','send_ms','reads','writes')} for k,v in results.items()}
        print(json.dumps({'summary':med,'frames':FRAMES,'rounds':PAIRS,'raw_sha':expected[0],'mp4_sha':expected[1]},indent=2),flush=True)

if __name__=='__main__':main()

#!/usr/bin/env python3
"""Resident FP32 trained MLP inference on Xbox plus Mac NumPy baseline."""
import argparse
import base64
import concurrent.futures
import hmac
import json
import secrets
import socket
import statistics
import struct
import sys
import time
import zlib
from pathlib import Path
import numpy as np
from lan_probe import PORT, private_ipv4, recv_exact, send_exact

HEADER=struct.Struct('<4sIIQQQ')
WEIGHTS=301066

def load_model(path=None):
    data=json.loads(Path(path or Path(__file__).with_name('digits_large_model.json')).read_text())
    if data['architecture']!=[64,512,512,10] or data['test_count']!=360:
        raise ValueError('unsupported model')
    decode=lambda k:zlib.decompress(base64.b64decode(data[k],validate=True))
    w=np.frombuffer(decode('weights_f32le_zlib_b64'),dtype='<f4').copy()
    pixels=np.frombuffer(decode('test_pixels_u8_zlib_b64'),dtype='u1')
    y=np.frombuffer(decode('test_labels_u8_zlib_b64'),dtype='u1').copy()
    if w.size!=WEIGHTS or pixels.size!=360*64 or y.size!=360 or not np.isfinite(w).all() or np.max(np.abs(w))>100 or pixels.max()>16 or y.max()>9:
        raise ValueError('invalid model/test data')
    return w,pixels.astype(np.float32).reshape(-1,64)/16,y

def model(w):
    w1=np.ascontiguousarray(w[:32768].reshape(512,64).T)
    b1=w[32768:33280]
    w2=np.ascontiguousarray(w[33280:295424].reshape(512,512).T)
    b2=w[295424:295936]
    w3=np.ascontiguousarray(w[295936:301056].reshape(10,512).T)
    b3=w[301056:301066]
    def infer(x):
        h=np.maximum(x@w1+b1,np.float32(0))
        h=np.maximum(h@w2+b2,np.float32(0))
        return h@w3+b3
    return infer

def verify(actual,expected):
    if actual.shape!=expected.shape or not np.isfinite(actual).all() or not np.allclose(actual,expected,rtol=1e-4,atol=1e-3):
        raise ValueError('inference logit mismatch')
    if not np.array_equal(actual.argmax(axis=1),expected.argmax(axis=1)):
        raise ValueError('inference prediction mismatch')
    return float(np.max(np.abs(actual-expected))) if actual.size else 0.0

def pair(conn,code):
    end=time.monotonic()+10
    hello=recv_exact(conn,12,end)
    if hello[:4]!=b'CGI2':
        send_exact(conn,b'BADM',end)
        raise PermissionError('Select Run digits AI inference on Xbox')
    if not hmac.compare_digest(hello[4:],code.encode('ascii')):
        send_exact(conn,b'BADC',end)
        raise PermissionError('Incorrect one-time code')
    send_exact(conn,b'OKAY',end)

def setup(conn,w,x,rounds):
    end=time.monotonic()+45
    wb=w.astype('<f4',copy=False).tobytes();xb=x.astype('<f4',copy=False).tobytes()
    t=time.perf_counter()
    send_exact(conn,struct.pack('<II',len(x),rounds),end)
    send_exact(conn,wb,end);send_exact(conn,xb,end)
    magic,us=struct.unpack('<4sQ',recv_exact(conn,12,end))
    if magic!=b'IRD1' or not 0<us<=40_000_000:raise ValueError('invalid setup reply')
    return time.perf_counter()-t,us/1e6,len(wb)+len(xb)+8

def remote(conn,first,n):
    if not 0<=first<8192 or not 1<=n<=8192-first:raise ValueError('invalid inference request')
    end=time.monotonic()+45
    t=time.perf_counter()
    send_exact(conn,struct.pack('<II',first,n),end)
    magic,f,r,dispatch,total,gpu=HEADER.unpack(recv_exact(conn,HEADER.size,end))
    if (magic,f,r)!=(b'INF1',first,n) or not 0<dispatch<=total<=40_000_000 or gpu>total:
        raise ValueError('invalid inference reply')
    result=np.frombuffer(recv_exact(conn,n*10*4,end),dtype='<f4').reshape(n,10)
    return result,time.perf_counter()-t,dispatch/1e6,total/1e6,gpu/1e6

def baseline(infer,x,expected):
    times=[]
    for _ in range(7):
        t=time.perf_counter();v=infer(x);times.append(time.perf_counter()-t)
        verify(v,expected)
    return times

def session(conn,w,x,infer,expected,remote_n,trials):
    init=setup(conn,w,x,2+2*trials)
    metrics={'xbox':[],'hybrid':[]}
    with concurrent.futures.ThreadPoolExecutor(max_workers=1) as pool:
        def run(n):
            t=time.perf_counter()
            future=pool.submit(remote,conn,0,n)
            local=infer(x[n:]) if n<len(x) else None
            gpu,rt,submit,total,gt=future.result()
            combined=np.concatenate((gpu,local),axis=0) if local is not None else gpu
            wall=time.perf_counter()-t
            try:err=verify(combined,expected)
            except ValueError:
                send_exact(conn,b'FAIL',time.monotonic()+5);raise
            send_exact(conn,b'PASS',time.monotonic()+5)
            return wall,rt,submit,total,gt,err
        cold=run(len(x));run(remote_n)
        for i in range(trials):
            order=[('xbox',len(x)),('hybrid',remote_n)]
            if i%2:order.reverse()
            for mode,n in order:metrics[mode].append(run(n))
    return init,cold,metrics

def report(x,y,expected,before,after,remote_n,trials,results):
    init,cold,metrics=results
    base=statistics.median(before+after)
    med=lambda values,i:statistics.median(v[i] for v in values)
    ms=lambda t:f'{1000*t:.3f}'
    accuracy=float(np.mean(expected[:len(y)].argmax(axis=1)==y))
    lines=['ConsoleGrid v0.12.0 trained digits MLP: PASS',
           'Model: 64 input -> 512 ReLU -> 512 ReLU -> 10 logits | 301,066 trained parameters | FP32',
           f'Held-out accuracy: {accuracy*100:.2f}% ({int(round(accuracy*len(y)))}/{len(y)})',
           f'Images/trial: {len(x)} ({len(y)} held-out images repeated {len(x)//len(y)}x)',
           f'Mac local backend: NumPy {np.__version__} FP32 matmul + ReLU',
           f'One-time model/data setup wall: {ms(init[0])} ms | Xbox setup: {ms(init[1])} ms | {init[2]} application bytes',
           f'Cold all-Xbox request+result: {ms(cold[1])} ms',
           f'All-Mac median (14 trials): {ms(base)} ms | {len(x)/base:,.0f} images/s',
           f'All-Mac before/after median: {ms(statistics.median(before))} / {ms(statistics.median(after))} ms',
           'All-Mac raw ms: '+', '.join(map(ms,before+after))]
    for mode,n in [('xbox',len(x)),('hybrid',remote_n)]:
        v=metrics[mode];wall=med(v,0);gt=med(v,4)
        lines += [f'{mode.upper()} (Mac {len(x)-n}, Xbox {n}): {trials} warm trials',
                  f'  End-to-end median: {ms(wall)} ms | {len(x)/wall:,.0f} images/s | speedup {base/wall:.4f}x',
                  '  Raw wall ms: '+', '.join(ms(x[0]) for x in v),
                  f'  Remote request+result median: {ms(med(v,1))} ms | GPU submit/wait: {ms(med(v,2))} ms',
                  f'  GPU timestamp (three GPU layers): {ms(gt)} ms'+(f' | {n/gt:,.0f} GPU images/s' if gt else ' (unavailable)'),
                  f'  Full logits max abs error: {max(x[5] for x in v):.6g}; predictions match',
                  f'  Application bytes/request+reply: {8+HEADER.size+40*n} (excludes ACK/TCP)']
    lines += ['Every full output validated, including both warmup requests.',
              'Warm timing excludes initial model/images upload and final verification; includes request/result transport.',
              'Resident dataset benchmark; streaming unseen inputs and LLM inference not measured.',
              'Repeat independently; repeated test images are not extra independent accuracy samples.']
    return '\n'.join(lines)+'\n'

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--bind',required=True)
    p.add_argument('--copies',type=int,choices=range(1,17),default=1)
    p.add_argument('--remote-percent',type=int,choices=(25,50,75),default=75)
    p.add_argument('--trials',type=int,choices=range(3,16),default=7)
    a=p.parse_args()
    try:
        if sys.byteorder!='little':raise ValueError('little-endian host required')
        w,x,y=load_model()
        x=np.tile(x,(a.copies,1))
        infer=model(w);expected=infer(x)
        before=baseline(infer,x,expected)
        host=private_ipv4(a.bind);code=f'{secrets.randbelow(100_000_000):08d}'
        with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
            listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
            listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
            print(f'Mac: {host}:{PORT}\nOne-time code: {code}\nSelect Run digits AI inference on Xbox. Waiting up to 180 seconds...',flush=True)
            conn,peer=listener.accept()
            with conn:
                private_ipv4(peer[0]);conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);pair(conn,code)
                remote_n=len(x)*a.remote_percent//100
                results=session(conn,w,x,infer,expected,remote_n,a.trials)
        after=baseline(infer,x,expected)
        output=report(x,y,expected,before,after,remote_n,a.trials,results)
        print(output,end='');Path('digits-inference-report.txt').write_text(output,encoding='utf-8')
    except (OSError,ValueError,RuntimeError) as exc:print(f'FAIL: {exc}');return 1
    except KeyboardInterrupt:return 130
    return 0
if __name__=='__main__':raise SystemExit(main())

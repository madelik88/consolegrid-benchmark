#!/usr/bin/env python3
"""One bounded chain of resident FP32 dense/ReLU layers on the Xbox GPU."""
import argparse
import array
import ctypes
import hmac
import math
import secrets
import socket
import statistics
import struct
import sys
import time
from lan_probe import PORT, private_ipv4, recv_exact, send_exact
from remote_gemm import verify

SIZES=(128,256,512,1024)
LAYERS=(1,4,8,16,32)
HEADER=struct.Struct('<4sIIQQQ')


def inputs(n):
    if n not in SIZES: raise ValueError('unsupported matrix size')
    x=array.array('f', ((i*17%19-9)/8 for i in range(n*n)))
    # Dense, nonnegative, row-stochastic weights keep repeated layers bounded.
    w=array.array('f')
    for i in range(n):
        for j in range(n):
            w.append((0.5 if i==j else 0.0)+0.25/n+(0.5/n if ((i+j)&1)==0 else 0.0))
    return x,w


def reference(x,w,n,layers):
    if n not in SIZES or layers not in LAYERS or len(x)!=n*n or len(w)!=n*n:
        raise ValueError('invalid chain shape')
    try:
        lib=ctypes.CDLL('/System/Library/Frameworks/Accelerate.framework/Accelerate')
        gemm=lib.cblas_sgemm; relu=lib.vDSP_vthr
    except (OSError,AttributeError):
        if n!=128 or layers>8: raise RuntimeError('Accelerate unavailable: use --size 128 --layers 4')
        cols=[w[j::n] for j in range(n)]; out=x
        start=time.perf_counter()
        for _ in range(layers):
            rows=[out[i*n:(i+1)*n] for i in range(n)]
            out=array.array('f',(max(0.0,sum(a*b for a,b in zip(row,col))) for row in rows for col in cols))
        return out,time.perf_counter()-start,'portable Python (not optimized)'
    fptr=ctypes.POINTER(ctypes.c_float)
    gemm.argtypes=[ctypes.c_int]*6+[ctypes.c_float,fptr,ctypes.c_int,fptr,ctypes.c_int,ctypes.c_float,fptr,ctypes.c_int]
    gemm.restype=None
    relu.argtypes=[fptr,ctypes.c_long,fptr,fptr,ctypes.c_long,ctypes.c_ulong]
    relu.restype=None
    ctype=ctypes.c_float*(n*n); wp=ctype.from_buffer(w); zero=ctypes.c_float(0.0); z=ctypes.pointer(zero)
    durations=[]
    for trial in range(6):
        a=array.array('f',x); b=array.array('f',[0.0])*(n*n); temp=array.array('f',[0.0])*(n*n)
        ap,bp,tp=ctype.from_buffer(a),ctype.from_buffer(b),ctype.from_buffer(temp)
        start=time.perf_counter()
        for _ in range(layers):
            gemm(101,111,111,n,n,n,1.0,ap,n,wp,n,0.0,tp,n)
            relu(tp,1,z,bp,1,n*n)
            a,b=b,a; ap,bp=bp,ap
        dt=time.perf_counter()-start
        if trial: durations.append(dt)
    return a,statistics.median(durations),'Apple Accelerate cblas_sgemm + vDSP_vthr (median 5)'


def job(conn,code,n,layers,x,w,expected,timeout=40,kernel='baseline'):
    if n not in SIZES or layers not in LAYERS or any(len(a)!=n*n for a in (x,w,expected)):
        raise ValueError('invalid chain size')
    if sys.byteorder!='little' or x.itemsize!=4: raise RuntimeError('requires little-endian FP32 host')
    end=time.monotonic()+timeout
    hello=recv_exact(conn,12,end)
    if kernel not in ('baseline','blocked'): raise ValueError('unknown kernel')
    if hello[:4]!=(b'CGT1' if kernel=='blocked' else b'CGR1'):
        send_exact(conn,b'BADM',end); raise PermissionError('pairing rejected: wrong button for selected --kernel')
    if not hmac.compare_digest(hello[4:],code.encode('ascii')):
        send_exact(conn,b'BADC',end); raise PermissionError('pairing rejected: one-time code incorrect')
    send_exact(conn,b'OKAY',end)
    xb,wb=x.tobytes(),w.tobytes()
    start=time.perf_counter()
    send_exact(conn,struct.pack('<II',n,layers),end);send_exact(conn,xb,end);send_exact(conn,wb,end)
    magic,rn,rl,submit_us,total_us,gpu_us=HEADER.unpack(recv_exact(conn,HEADER.size,end))
    if magic!=b'RSL1' or rn!=n or rl!=layers or not 0<submit_us<=total_us<=40_000_000 or gpu_us>total_us:
        raise ValueError('invalid result header')
    raw=recv_exact(conn,n*n*4,end); wall=time.perf_counter()-start
    result=array.array('f');result.frombytes(raw)
    err=verify(result,expected);send_exact(conn,b'PASS',end)
    return wall,submit_us/1e6,total_us/1e6,gpu_us/1e6,err


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--bind',required=True);p.add_argument('--size',type=int,choices=SIZES,default=512);p.add_argument('--layers',type=int,choices=LAYERS,default=16);p.add_argument('--kernel',choices=('baseline','blocked'),default='baseline');args=p.parse_args()
    try:
        host=private_ipv4(args.bind); n,layers=args.size,args.layers
        x,w=inputs(n); expected,local,backend=reference(x,w,n,layers)
        code=f'{secrets.randbelow(100_000_000):08d}'
        with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
            listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
            print(f'ConsoleGrid resident {n} x {n}, {layers} dense/ReLU layers | Mac: {host}:{PORT}\nOne-time code: {code}',flush=True)
            print('Select '+('Run blocked GPU layers' if args.kernel=='blocked' else 'Run resident layers')+' on Xbox. Waiting up to 180 seconds...',flush=True)
            conn,peer=listener.accept()
            with conn:
                private_ipv4(peer[0]);conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
                wall,submit,total,gpu,err=job(conn,code,n,layers,x,w,expected,kernel=args.kernel)
        ops=2*n*n*n*layers; payload=12*n*n
        text=(f'ConsoleGrid resident {n} x {n}, {layers} layers, {args.kernel} kernel: PASS\nMac local backend: {backend}\n'
              f'Mac local chain: {local*1000:.3f} ms\nXbox submit+wait (GPU transfers + chain): {submit*1000:.3f} ms\n'
              f'Xbox setup/submit/readback: {total*1000:.3f} ms\n'
              +(f'Xbox GPU timestamp (resident chain only): {gpu*1000:.3f} ms; {ops/gpu/1e9:.3f} GEMM GFLOP/s\n' if gpu else 'Xbox GPU timestamp: unavailable\n')
              +f'Mac remote request+result: {wall*1000:.3f} ms (excludes pairing, packing, validation)\nRemote/local ratio: {wall/local:.3f}x (lower is better)\n'
              f'Payload: {payload} bytes once; hypothetical full matrix roundtrips per layer: {payload*layers} bytes ({layers}x)\nFull final output validation: max abs error {err:g}\n')
        print(text,end='')
        with open('blocked-gemm-report.txt' if args.kernel=='blocked' else 'resident-gemm-report.txt','w',encoding='utf-8') as f:f.write(text)
    except (OSError,ValueError,RuntimeError) as exc:print(f'FAIL: {exc}');return 1
    except KeyboardInterrupt:return 130
    return 0

if __name__=='__main__':raise SystemExit(main())

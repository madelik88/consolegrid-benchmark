#!/usr/bin/env python3
"""Compact Monte Carlo GPU batch, Mac native C++ baseline and hybrid timing."""
import argparse
import concurrent.futures
import ctypes
import hmac
import pathlib
import secrets
import shutil
import socket
import statistics
import struct
import subprocess
import sys
import tempfile
import time
from lan_probe import PORT, private_ipv4, recv_exact, send_exact

SAMPLES=(1<<20,1<<22,1<<24,1<<26)
HEADER=struct.Struct('<4sIIIQQQ')
MASK=0xffffffff


def seed_at(seed,i):
    return (seed+i*0x10000000)&MASK


def compile_native(directory):
    source=pathlib.Path(__file__).with_name('monte_reference.cpp')
    if sys.platform=='darwin':
        cc=shutil.which('clang++')
        flags=['-dynamiclib']
        target=pathlib.Path(directory)/'monte.dylib'
    elif sys.platform.startswith('linux'):
        cc=shutil.which('g++') or shutil.which('clang++')
        flags=['-shared','-fPIC']
        target=pathlib.Path(directory)/'monte.so'
    else:
        raise RuntimeError('Native reference supports macOS and Linux')
    if not cc:
        raise RuntimeError('C++ compiler unavailable: on Mac install Command Line Tools with xcode-select --install')
    run=subprocess.run([cc,'-O3','-std=c++14','-pthread',*flags,str(source),'-o',str(target)],
                       capture_output=True,text=True,timeout=60)
    if run.returncode:
        raise RuntimeError('Native C++ compilation failed: '+run.stderr[-2000:])
    lib=ctypes.CDLL(str(target))
    fn=lib.cg_monte
    fn.argtypes=[ctypes.c_uint32,ctypes.c_uint32,ctypes.c_uint32,ctypes.POINTER(ctypes.c_uint32)]
    fn.restype=ctypes.c_int
    def count(n,seed,threads):
        out=ctypes.c_uint32()
        if fn(n,seed,threads,ctypes.byref(out)):
            raise RuntimeError('Native Monte Carlo failed')
        return out.value
    return count


def pair(conn,code):
    end=time.monotonic()+10
    hello=recv_exact(conn,12,end)
    if hello[:4]!=b'CGC1':
        send_exact(conn,b'BADM',end)
        raise PermissionError('Select Run Monte Carlo GPU on Xbox 0.8.0')
    if not hmac.compare_digest(hello[4:],code.encode('ascii')):
        send_exact(conn,b'BADC',end)
        raise PermissionError('Incorrect one-time code')
    send_exact(conn,b'OKAY',end)


def remote_batch(conn,n,jobs,seed):
    if n not in SAMPLES or not 1<=jobs<=8 or not 0<=seed<=MASK:
        raise ValueError('unsupported batch shape')
    end=time.monotonic()+45
    start=time.perf_counter()
    send_exact(conn,struct.pack('<III',n,jobs,seed),end)
    magic,rn,rj,rs,submit,total,gpu=HEADER.unpack(recv_exact(conn,HEADER.size,end))
    if (magic,rn,rj,rs)!=(b'MC01',n,jobs,seed) or not 0<submit<=total<=40_000_000 or gpu>total:
        raise ValueError('invalid Monte Carlo result header')
    counts=list(struct.unpack('<'+'I'*jobs,recv_exact(conn,4*jobs,end)))
    wall=time.perf_counter()-start
    if any(v>n for v in counts):raise ValueError('invalid Monte Carlo count')
    return counts,wall,submit/1e6,total/1e6,gpu/1e6


def local_jobs(count,n,jobs,seed,threads,start=0):
    return [count(n,seed_at(seed,i),threads) for i in range(start,jobs)]


def baseline(count,n,jobs,seed,threads):
    count(min(n,1<<20),seed,threads)
    times=[]
    for _ in range(3):
        st=time.perf_counter()
        expected=local_jobs(count,n,jobs,seed,threads)
        times.append(time.perf_counter()-st)
    return expected,statistics.median(times),times


def hybrid(count,n,jobs,rc,seed,threads,conn):
    with concurrent.futures.ThreadPoolExecutor(max_workers=1) as pool:
        st=time.perf_counter()
        future=pool.submit(remote_batch,conn,n,rc,seed)
        ls=time.perf_counter()
        local=local_jobs(count,n,jobs,seed,threads,start=rc)
        lt=time.perf_counter()-ls
        remote,rt,submit,total,gpu=future.result()
        wall=time.perf_counter()-st
    return remote+local,wall,lt,rt,submit,total,gpu


def report(n,jobs,rc,threads,expected,results,base,times,stats):
    if len(expected)!=jobs or len(results)!=jobs or any(a!=b for a,b in zip(expected,results)):
        raise ValueError('exact Monte Carlo batch count mismatch')
    wall,local,remote,submit,total,gpu=stats
    pi=4*sum(results)/(jobs*n)
    lines=['ConsoleGrid 0.8.0 Monte Carlo: PASS',
           f'Samples per job: {n} | jobs: {jobs} | total: {n*jobs}',
           f'Assignment: Mac {jobs-rc} jobs ({threads} C++ threads), Xbox {rc}',
           f'All-Mac median: {base*1000:.3f} ms (3 trials)',
           'All-Mac trials ms: '+', '.join(f'{v*1000:.3f}' for v in times),
           f'Hybrid makespan: {wall*1000:.3f} ms',
           f'Mac concurrent work: {local*1000:.3f} ms',
           f'Xbox request+result: {remote*1000:.3f} ms',
           f'Xbox setup/submit/readback: {total*1000:.3f} ms',
           f'Xbox submit+wait: {submit*1000:.3f} ms',
           f'Xbox GPU batch (includes group count copies): {gpu*1000:.3f} ms (0 unavailable)',
           *( [f'Xbox GPU samples/s: {rc*n/gpu:,.0f}'] if gpu else [] ),
           f'All-Mac samples/s: {jobs*n/base:,.0f}',
           f'Hybrid samples/s: {jobs*n/wall:,.0f}',
           f'Hybrid speedup (all-Mac / hybrid): {base/wall:.4f}x (>1 better)',
           f'Application payload (request + result): {12+HEADER.size+4*rc} bytes; excludes pairing/ACK/TCP',
           f'Exact aggregate counts: {jobs}/{jobs} match native reference',
           f'Pi estimate (discrete grid, deterministic pseudo-random samples): {pi:.9f}',
           'Timings exclude native compilation, pairing, verification; include thread dispatch and batch transport.',
           'Samples/s is workload-specific, NOT FLOP/s; no claim about model inference. Repeat independently.']
    return '\n'.join(lines)+'\n'


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--bind',required=True)
    p.add_argument('--samples',type=int,choices=SAMPLES,default=1<<26)
    p.add_argument('--jobs',type=int,default=8)
    p.add_argument('--remote-jobs',type=int,default=4)
    p.add_argument('--threads',type=int,choices=range(1,9),default=8,metavar='1..8')
    p.add_argument('--seed',type=int,default=12345)
    a=p.parse_args()
    if not 1<=a.jobs<=8 or not 1<=a.remote_jobs<=a.jobs or not 0<=a.seed<=MASK:
        p.error('1..8 jobs, 1..jobs remote jobs, uint32 seed')
    try:
        if sys.byteorder!='little':raise RuntimeError('little-endian host required')
        host=private_ipv4(a.bind);n,jobs,rc,seed,threads=a.samples,a.jobs,a.remote_jobs,a.seed,a.threads
        with tempfile.TemporaryDirectory(prefix='consolegrid-monte-') as td:
            print('Compiling the native C++ reference locally...',flush=True)
            count=compile_native(td)
            print(f'Running all-Mac baseline ({n*jobs:,} samples x 3 trials)...',flush=True)
            expected,base,times=baseline(count,n,jobs,seed,threads)
            code=f'{secrets.randbelow(100_000_000):08d}'
            with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
                listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
                listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
                print(f'Mac: {host}:{PORT}\nOne-time code: {code}',flush=True)
                print('Select Run Monte Carlo GPU on Xbox 0.8.0. Waiting up to 180 seconds...',flush=True)
                conn,peer=listener.accept()
                with conn:
                    private_ipv4(peer[0]);conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);pair(conn,code)
                    results,*stats=hybrid(count,n,jobs,rc,seed,threads,conn)
                    summary=report(n,jobs,rc,threads,expected,results,base,times,stats)
                    send_exact(conn,b'PASS',time.monotonic()+5)
        print(summary,end='')
        with open('monte-carlo-report.txt','w',encoding='utf-8') as f:f.write(summary)
    except (OSError,ValueError,RuntimeError,subprocess.TimeoutExpired) as exc:
        print(f'FAIL: {exc}');return 1
    except KeyboardInterrupt:return 130
    return 0

if __name__=='__main__':raise SystemExit(main())

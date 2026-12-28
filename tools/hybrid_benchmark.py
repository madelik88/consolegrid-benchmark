#!/usr/bin/env python3
"""ConsoleGrid 0.5.0 preview A: independent jobs on Mac and Xbox 0.4.0."""
import argparse
import array
import concurrent.futures
import ctypes
import hmac
import secrets
import socket
import statistics
import struct
import sys
import time

from lan_probe import PORT, private_ipv4, recv_exact, send_exact
from remote_gemm import verify
from resident_gemm import HEADER, inputs, SIZES, LAYERS


class AccelerateChain:
    """One FP32 dense/ReLU chain per call. Same backend for both modes."""
    def __init__(self, n, layers, weights):
        lib = ctypes.CDLL('/System/Library/Frameworks/Accelerate.framework/Accelerate')
        self.gemm, self.relu = lib.cblas_sgemm, lib.vDSP_vthr
        ptr = ctypes.POINTER(ctypes.c_float)
        self.gemm.argtypes = [ctypes.c_int]*6 + [ctypes.c_float, ptr, ctypes.c_int,
                                               ptr, ctypes.c_int, ctypes.c_float, ptr, ctypes.c_int]
        self.gemm.restype = None
        self.relu.argtypes = [ptr, ctypes.c_long, ptr, ptr, ctypes.c_long, ctypes.c_ulong]
        self.relu.restype = None
        self.n, self.layers = n, layers
        self.weights = weights
        self.ctype = ctypes.c_float*(n*n)
        self.wp = self.ctype.from_buffer(weights)
        self.zero = ctypes.c_float(0.0)

    def __call__(self, x):
        n = self.n
        a = array.array('f', x)
        b = array.array('f', [0.0])*(n*n)
        temp = array.array('f', [0.0])*(n*n)
        ap, bp, tp = map(self.ctype.from_buffer, (a, b, temp))
        for _ in range(self.layers):
            self.gemm(101,111,111,n,n,n,1.0,ap,n,self.wp,n,0.0,tp,n)
            self.relu(tp,1,ctypes.byref(self.zero),bp,1,n*n)
            a,b = b,a
            ap,bp = bp,ap
        return a


def job_inputs(n, count):
    if n not in SIZES or not 2 <= count <= 32:
        raise ValueError('unsupported workload')
    x,w = inputs(n)
    # Different deterministic input for every independent job.
    return [array.array('f', (v + i/128 for v in x)) for i in range(count)], w


def local_baseline(engine, jobs, repeats=3):
    engine(jobs[0])  # warmup, excluded
    elapsed = []
    for _ in range(repeats):
        start = time.perf_counter()
        expected = [engine(x) for x in jobs]
        elapsed.append(time.perf_counter()-start)
    return expected, statistics.median(elapsed), elapsed


def pair(conn, code, timeout=10):
    deadline = time.monotonic()+timeout
    hello = recv_exact(conn,12,deadline)
    if hello[:4] != b'CGR1':
        send_exact(conn,b'BADM',deadline)
        raise PermissionError('Select Run resident layers on Xbox')
    if not hmac.compare_digest(hello[4:],code.encode('ascii')):
        send_exact(conn,b'BADC',deadline)
        raise PermissionError('Incorrect one-time code')
    send_exact(conn,b'OKAY',deadline)


def remote_chain(conn, n, layers, xb, wb):
    # Starts after pairing; no validation or packing in this interval.
    if n not in SIZES or layers not in LAYERS or len(xb)!=4*n*n or len(wb)!=4*n*n:
        raise ValueError('invalid remote job')
    start = time.perf_counter()
    deadline = time.monotonic()+40
    send_exact(conn,struct.pack('<II',n,layers),deadline)
    send_exact(conn,xb,deadline)
    send_exact(conn,wb,deadline)
    magic,rn,rl,submit,total,gpu = HEADER.unpack(recv_exact(conn,HEADER.size,deadline))
    if (magic,rn,rl)!=(b'RSL1',n,layers) or not 0<submit<=total<=40_000_000 or gpu>total:
        raise ValueError('invalid Xbox result header')
    raw = recv_exact(conn,n*n*4,deadline)
    result = array.array('f')
    result.frombytes(raw)
    finish = time.perf_counter()
    return result,start,finish,total/1e6,gpu/1e6


def hybrid(engine, jobs, conn, n, layers, xb, wb):
    """Xbox handles job 0; Mac handles the remaining jobs concurrently."""
    with concurrent.futures.ThreadPoolExecutor(max_workers=1) as pool:
        start = time.perf_counter()
        future = pool.submit(remote_chain,conn,n,layers,xb,wb)
        local_start = time.perf_counter()
        local_results = [engine(x) for x in jobs[1:]]
        local_end = time.perf_counter()
        remote,rs,re,total,gpu = future.result()
        end = time.perf_counter()
    overlap = max(0.0,min(re,local_end)-max(rs,local_start))
    return [remote]+local_results,end-start,local_end-local_start,re-rs,overlap,total,gpu


def report(n,layers,expected,results,baseline,samples,metrics):
    if len(results)!=len(expected):
        raise ValueError('incorrect job count')
    err = max(verify(a,b) for a,b in zip(results,expected))
    wall,local,remote,overlap,total,gpu = metrics
    count = len(expected)
    ops = 2*n**3*layers*count
    return (f'ConsoleGrid 0.5.0 preview A: PASS\n'
            f'Independent dense/ReLU chains: {count} | {n} x {n} | {layers} layers\n'
            f'Assignment: Mac {count-1}, Xbox 1 (fixed split)\n'
            f'All-Mac baseline median: {baseline*1000:.3f} ms (3 trials)\n'
            f'Baseline trials ms: {", ".join(f"{s*1000:.3f}" for s in samples)}\n'
            f'Hybrid makespan: {wall*1000:.3f} ms\n'
            f'Mac concurrent work: {local*1000:.3f} ms\n'
            f'Xbox request+result: {remote*1000:.3f} ms\n'
            f'Overlap of work intervals: {overlap*1000:.3f} ms (includes network, not pure simultaneous compute)\n'
            f'Xbox setup/submit/readback: {total*1000:.3f} ms\n'
            f'Xbox GPU timestamp: {gpu*1000:.3f} ms (0 = unavailable)\n'
            f'Hybrid speedup (all-Mac / hybrid): {baseline/wall:.4f}x (>1 better)\n'
            f'All-Mac effective GEMM GFLOP/s: {ops/baseline/1e9:.3f}\n'
            f'Hybrid effective GEMM GFLOP/s: {ops/wall/1e9:.3f}\n'
            f'Full output validation: {count}/{count} jobs, max abs error {err:g}\n'
            'Both timings include output allocation; exclude input generation, pairing, packing, validation.\n'
            'One hybrid trial; repeat independently to quantify variability.\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bind',required=True)
    parser.add_argument('--size',type=int,choices=SIZES,default=1024)
    parser.add_argument('--layers',type=int,choices=LAYERS,default=32)
    parser.add_argument('--jobs',type=int,choices=range(2,33),default=24,
                        metavar='2..32')
    args=parser.parse_args()
    try:
        if sys.byteorder!='little' or array.array('f').itemsize!=4:
            raise RuntimeError('requires little-endian FP32')
        host=private_ipv4(args.bind)
        n,layers,count=args.size,args.layers,args.jobs
        jobs,w=job_inputs(n,count)
        engine=AccelerateChain(n,layers,w)
        print(f'Running all-Mac baseline ({count} jobs x 3 trials)...',flush=True)
        expected,base,samples=local_baseline(engine,jobs)
        xb,wb=jobs[0].tobytes(),w.tobytes()
        code=f'{secrets.randbelow(100_000_000):08d}'
        with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
            listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
            listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
            print(f'Mac: {host}:{PORT}\nOne-time code: {code}',flush=True)
            print('Select Run resident layers on Xbox 0.4.0. Waiting up to 180 seconds...',flush=True)
            conn,peer=listener.accept()
            with conn:
                private_ipv4(peer[0])
                conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
                pair(conn,code)
                results,*metrics=hybrid(engine,jobs,conn,n,layers,xb,wb)
                summary=report(n,layers,expected,results,base,samples,metrics)
                send_exact(conn,b'PASS',time.monotonic()+5)
        print(summary,end='')
        with open('hybrid-benchmark-report.txt','w',encoding='utf-8') as f:f.write(summary)
    except (OSError,ValueError,RuntimeError) as exc:
        print(f'FAIL: {exc}')
        return 1
    except KeyboardInterrupt:
        return 130
    return 0


if __name__=='__main__':
    raise SystemExit(main())

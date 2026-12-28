#!/usr/bin/env python3
"""ConsoleGrid 0.7.0: bounded persistent GPU session + optional Mac work."""
import argparse
import array
import concurrent.futures
import hmac
import secrets
import socket
import statistics
import struct
import sys
import time

from hybrid_benchmark import AccelerateChain, job_inputs, local_baseline
from lan_probe import PORT, private_ipv4, recv_exact, send_exact
from remote_gemm import verify
from resident_gemm import SIZES, LAYERS

READY = struct.Struct('<4sQ')
RESULT = struct.Struct('<4sIQQQ')


def pair(conn, code):
    end = time.monotonic()+10
    hello=recv_exact(conn,12,end)
    if hello[:4]!=b'CGP1':
        send_exact(conn,b'BADM',end)
        raise PermissionError('Select Run persistent GPU session on Xbox 0.7.0')
    if not hmac.compare_digest(hello[4:],code.encode('ascii')):
        send_exact(conn,b'BADC',end)
        raise PermissionError('Incorrect one-time code')
    send_exact(conn,b'OKAY',end)


def remote_session(conn,n,layers,inputs,weights):
    """Fixed number of independent chains, weight transmitted once."""
    if n not in SIZES or layers not in LAYERS or not 1<=len(inputs)<=8:
        raise ValueError('invalid session shape')
    size=4*n*n
    if len(weights)!=size or any(len(x)!=size for x in inputs):
        raise ValueError('invalid session byte count')
    start=time.perf_counter()
    end=time.monotonic()+45
    send_exact(conn,struct.pack('<III',n,layers,len(inputs)),end)
    send_exact(conn,weights,end)
    magic,setup=READY.unpack(recv_exact(conn,READY.size,end))
    if magic!=b'RDY1' or not 0<setup<=40_000_000:
        raise ValueError('invalid GPU setup header')
    ready=time.perf_counter()
    results=[];metrics=[]
    for i,x in enumerate(inputs):
        st=time.perf_counter()
        send_exact(conn,x,end)
        magic,index,submit,total,gpu=RESULT.unpack(recv_exact(conn,RESULT.size,end))
        if (magic,index)!=(b'PJB1',i) or not 0<submit<=total<=40_000_000 or gpu>total:
            raise ValueError('invalid session job header')
        out=array.array('f');out.frombytes(recv_exact(conn,size,end))
        results.append(out)
        metrics.append((time.perf_counter()-st,submit/1e6,total/1e6,gpu/1e6))
    finish=time.perf_counter()
    return results,metrics,setup/1e6,ready-start,finish-start


def hybrid(engine,jobs,n,layers,conn,remote_count,packed,weights):
    with concurrent.futures.ThreadPoolExecutor(max_workers=1) as pool:
        start=time.perf_counter()
        future=pool.submit(remote_session,conn,n,layers,packed,weights)
        loc_start=time.perf_counter()
        local=[engine(x) for x in jobs[remote_count:]]
        local_time=time.perf_counter()-loc_start
        remote,metrics,setup,ready,remote_time=future.result()
        wall=time.perf_counter()-start
    return remote+local,wall,local_time,remote_time,setup,ready,metrics


def report(n,layers,expected,results,baseline,samples,remote_count,stats):
    if len(results)!=len(expected):
        raise ValueError('job count mismatch')
    err=max(verify(a,b) for a,b in zip(results,expected))
    wall,local,remote,setup,ready,metrics=stats
    if len(metrics)!=remote_count: raise ValueError('metric count mismatch')
    ops=2*n**3*layers
    count=len(expected)
    size=4*n*n
    payload=size*(1+2*remote_count)
    prior=size*3*remote_count
    lines=[f'ConsoleGrid 0.7.0 persistent: PASS',
           f'{count} independent jobs | {n} x {n} | {layers} layers | Mac {count-remote_count}, Xbox {remote_count}',
           f'All-Mac median: {baseline*1000:.3f} ms (3 trials)',
           'All-Mac trials ms: '+', '.join(f'{v*1000:.3f}' for v in samples),
           f'Hybrid makespan: {wall*1000:.3f} ms',
           f'Mac concurrent work: {local*1000:.3f} ms',
           f'Xbox session request+results: {remote*1000:.3f} ms',
           f'Initial weight transfer + remote setup wall: {ready*1000:.3f} ms',
           f'Xbox one-time GPU setup/upload: {setup*1000:.3f} ms',
           f'Hybrid speedup (all-Mac / hybrid): {baseline/wall:.4f}x (>1 better)',
           f'Hybrid effective GEMM GFLOP/s: {count*ops/wall/1e9:.3f}',
           f'Payload: {payload} bytes vs {prior} if weights retransmitted ({100*(1-payload/prior):.2f}% fewer matrix bytes)']
    for i,(net,submit,total,gpu) in enumerate(metrics):
        lines.append(f'Xbox job {i+1}: request/result {net*1000:.3f} ms; submit/wait {submit*1000:.3f} ms; host-side job {total*1000:.3f} ms; '+(
            f'GPU {gpu*1000:.3f} ms; {ops/gpu/1e9:.3f} GEMM GFLOP/s' if gpu else 'GPU timestamp unavailable'))
    lines.append(f'Full output validation: {count}/{count}, max abs error {err:g}')
    lines.append('Timing excludes input generation, pairing, packing, validation; includes weight setup, transport and output allocation. Repeat independently.')
    return '\n'.join(lines)+'\n'


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--bind',required=True)
    p.add_argument('--size',type=int,choices=SIZES,default=1024)
    p.add_argument('--layers',type=int,choices=LAYERS,default=32)
    p.add_argument('--jobs',type=int,default=24)
    p.add_argument('--remote-jobs',type=int,default=2)
    a=p.parse_args()
    if not 2<=a.jobs<=32 or not 1<=a.remote_jobs<=min(8,a.jobs):
        p.error('2..32 total jobs and 1..8 remote jobs, no more than total')
    try:
        if sys.byteorder!='little' or array.array('f').itemsize!=4:
            raise RuntimeError('requires little-endian FP32')
        host=private_ipv4(a.bind);n,layers,count,rc=a.size,a.layers,a.jobs,a.remote_jobs
        jobs,w=job_inputs(n,count)
        engine=AccelerateChain(n,layers,w)
        print(f'Running all-Mac baseline ({count} jobs x 3 trials)...',flush=True)
        expected,base,samples=local_baseline(engine,jobs)
        packed=[x.tobytes() for x in jobs[:rc]]
        weights=w.tobytes();code=f'{secrets.randbelow(100_000_000):08d}'
        with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
            listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
            listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
            print(f'Mac: {host}:{PORT}\nOne-time code: {code}',flush=True)
            print('Select Run persistent GPU session on Xbox 0.7.0. Waiting up to 180 seconds...',flush=True)
            conn,peer=listener.accept()
            with conn:
                private_ipv4(peer[0]);conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);pair(conn,code)
                results,*stats=hybrid(engine,jobs,n,layers,conn,rc,packed,weights)
                summary=report(n,layers,expected,results,base,samples,rc,stats)
                send_exact(conn,b'PASS',time.monotonic()+5)
        print(summary,end='')
        with open('persistent-benchmark-report.txt','w',encoding='utf-8') as f:f.write(summary)
    except (OSError,ValueError,RuntimeError) as exc:
        print(f'FAIL: {exc}');return 1
    except KeyboardInterrupt:return 130
    return 0

if __name__=='__main__':raise SystemExit(main())

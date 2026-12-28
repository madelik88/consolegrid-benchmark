#!/usr/bin/env python3
"""Grouped Monte Carlo: multiple batches in one GPU submission and request."""
import argparse
import concurrent.futures
import hmac
import secrets
import socket
import statistics
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path
import monte_benchmark as m
import monte_session as s
from lan_probe import PORT, private_ipv4, recv_exact, send_exact


def pair(conn,code):
    end=time.monotonic()+10
    hello=recv_exact(conn,12,end)
    if hello[:4]!=b'CGC3':
        send_exact(conn,b'BADM',end)
        raise PermissionError('Select Run grouped Monte Carlo on Xbox 0.10.0')
    if not hmac.compare_digest(hello[4:],code.encode('ascii')):
        send_exact(conn,b'BADC',end)
        raise PermissionError('Incorrect one-time code')
    send_exact(conn,b'OKAY',end)


def local(count,n,jobs,seed,threads,batches,start=0):
    return [v for _ in range(batches) for v in m.local_jobs(count,n,jobs,seed,threads,start)]


def local_series(count,n,jobs,seed,threads,batches,expected=None):
    times=[]
    for _ in range(7):
        start=time.perf_counter()
        values=local(count,n,jobs,seed,threads,batches)
        times.append(time.perf_counter()-start)
        if expected is None: expected=values
        if expected!=values: raise ValueError('native reference changed')
    return expected,times


def remote_group(conn,n,rc,seed,batches):
    if n not in m.SAMPLES or not 1<=rc<=8 or not 1<=batches<=8 or not 0<=seed<=m.MASK:
        raise ValueError('unsupported group shape')
    end=time.monotonic()+45
    start=time.perf_counter()
    send_exact(conn,struct.pack('<III',n,rc,seed),end)
    magic,rn,rj,rs,submit,total,gpu=m.HEADER.unpack(recv_exact(conn,m.HEADER.size,end))
    if (magic,rn,rj,rs)!=(b'MC03',n,rc,seed) or not 0<submit<=total<=40_000_000 or gpu>total:
        raise ValueError('invalid grouped result header')
    values=list(struct.unpack('<'+'I'*(rc*batches),recv_exact(conn,4*rc*batches,end)))
    if any(v>n for v in values): raise ValueError('invalid group count')
    return values,time.perf_counter()-start,submit/1e6,total/1e6,gpu/1e6


def combine(remote,local_values,jobs,rc,batches):
    lc=jobs-rc
    if len(remote)!=rc*batches or len(local_values)!=lc*batches:
        raise ValueError('invalid grouped output lengths')
    return [v for i in range(batches) for v in remote[i*rc:(i+1)*rc]+local_values[i*lc:(i+1)*lc]]


def run_session(conn,count,n,jobs,seed,threads,batches,expected,trials,split=None):
    options=[split] if split is not None else s.candidates(jobs)
    rounds=1+2*len(options)+trials
    send_exact(conn,struct.pack('<II',rounds,batches),time.monotonic()+5)
    with concurrent.futures.ThreadPoolExecutor(max_workers=1) as pool:
        def run(rc):
            start=time.perf_counter()
            future=pool.submit(remote_group,conn,n,rc,seed,batches)
            ls=time.perf_counter()
            lv=local(count,n,jobs,seed,threads,batches,rc)
            lt=time.perf_counter()-ls
            rv,rt,submit,total,gpu=future.result()
            wall=time.perf_counter()-start
            if combine(rv,lv,jobs,rc,batches)!=expected:
                send_exact(conn,b'FAIL',time.monotonic()+5)
                raise ValueError('exact grouped Monte Carlo mismatch')
            send_exact(conn,b'PASS',time.monotonic()+5)
            return wall,lt,rt,submit,total,gpu
        cold=run(options[len(options)//2])
        calibration={rc:[] for rc in options}
        for order in (options,list(reversed(options))):
            for rc in order:
                calibration[rc].append(run(rc)[0])
        selected=s.choose(calibration)
        measured=[run(selected) for _ in range(trials)]
    return cold,calibration,selected,measured,rounds


def summary(n,jobs,threads,batches,before,after,session,trials):
    cold,cal,rc,measured,rounds=session
    base=statistics.median(before+after)
    walls=[x[0] for x in measured]
    median=statistics.median(walls)
    ms=lambda t:f'{1000*t:.3f}'
    med=lambda idx:statistics.median(x[idx] for x in measured)
    lines=['ConsoleGrid 0.10.0 grouped Monte Carlo: PASS',
           f'Samples/group: {n*jobs*batches:,} | {batches} repeated batches | {jobs} jobs/batch | {threads} native threads',
           f'Validated {rounds*jobs*batches}/{rounds*jobs*batches} exact aggregate counts across {rounds} groups',
           f'Cold group wall: {ms(cold[0])} ms | Xbox setup/submit/readback: {ms(cold[4])} ms',
           'Calibration (2 warm trials per split, excluded from measured results):']
    lines += [f'  Mac {jobs-k}, Xbox {k}: '+', '.join(ms(x) for x in v)+' ms' for k,v in cal.items()]
    lines += [f'Selected per batch: Mac {jobs-rc}, Xbox {rc}',
           f'All-Mac group median (14 trials): {ms(base)} ms',
           f'All-Mac before/after medians: {ms(statistics.median(before))} / {ms(statistics.median(after))} ms',
           'All-Mac raw ms: '+', '.join(map(ms,before+after)),
           f'Warm hybrid group median ({trials} separate trials): {ms(median)} ms',
           'Hybrid raw ms: '+', '.join(map(ms,walls)),
           f'Hybrid min/max: {ms(min(walls))} / {ms(max(walls))} ms',
           f'Median hybrid amortized per batch: {ms(median/batches)} ms',
           f'Median Mac concurrent: {ms(med(1))} ms | remote request+result: {ms(med(2))} ms',
           f'Median Xbox submit+wait: {ms(med(3))} ms | setup/submit/readback: {ms(med(4))} ms | GPU timestamp: {ms(med(5))} ms',
           f'Warm speedup (median ratio): {base/median:.4f}x',
           f'Warm effective samples/s: {n*jobs*batches/median:,.0f}',
           f'Application bytes/group (request + result): {12+m.HEADER.size+4*rc*batches}; excludes pairing/session header/ACK/TCP',
           'Cold start, calibration, pairing, verification excluded from warm speedup.',
           'Repeated deterministic workload; not independent samples or AI inference.',
           'One GPU submission per group; concurrent Mac work, not GPU/network overlap.',
           'Repeat entire session independently to assess reproducibility.']
    return '\n'.join(lines)+'\n'


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--bind',required=True)
    p.add_argument('--samples',type=int,choices=m.SAMPLES,default=1<<26)
    p.add_argument('--jobs',type=int,choices=range(1,9),default=8)
    p.add_argument('--batches',type=int,choices=range(1,9),default=4)
    p.add_argument('--remote-jobs',type=int,help='fixed split; default auto-calibrates')
    p.add_argument('--threads',type=int,choices=range(1,9),default=8)
    p.add_argument('--trials',type=int,choices=range(3,16),default=7)
    p.add_argument('--seed',type=int,default=12345)
    a=p.parse_args()
    if not 0<=a.seed<=m.MASK or (a.remote_jobs is not None and not 1<=a.remote_jobs<=a.jobs):
        p.error('invalid seed or remote job count')
    try:
        if sys.byteorder!='little': raise ValueError('little-endian host required')
        host=private_ipv4(a.bind)
        with tempfile.TemporaryDirectory(prefix='consolegrid-group-') as td:
            count=m.compile_native(td)
            count(1<<20,a.seed,a.threads)
            print('Running 7 grouped all-Mac baseline trials...',flush=True)
            expected,before=local_series(count,a.samples,a.jobs,a.seed,a.threads,a.batches)
            code=f'{secrets.randbelow(100_000_000):08d}'
            with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
                listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
                listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
                print(f'Mac: {host}:{PORT}\nOne-time code: {code}\nSelect Run grouped Monte Carlo on Xbox. Waiting up to 180 seconds...',flush=True)
                conn,peer=listener.accept()
                with conn:
                    private_ipv4(peer[0]);conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);pair(conn,code)
                    session=run_session(conn,count,a.samples,a.jobs,a.seed,a.threads,a.batches,expected,a.trials,a.remote_jobs)
            _,after=local_series(count,a.samples,a.jobs,a.seed,a.threads,a.batches,expected)
        output=summary(a.samples,a.jobs,a.threads,a.batches,before,after,session,a.trials)
        print(output,end='')
        Path('monte-group-report.txt').write_text(output,encoding='utf-8')
    except (OSError,ValueError,RuntimeError,subprocess.TimeoutExpired) as exc:
        print(f'FAIL: {exc}');return 1
    except KeyboardInterrupt:return 130
    return 0
if __name__=='__main__':raise SystemExit(main())

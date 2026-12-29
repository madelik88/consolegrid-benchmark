#!/usr/bin/env python3
"""Persistent GPU Monte Carlo: calibrated split, separate measured trials."""
import argparse
import hmac
import secrets
import socket
import statistics
import struct
import tempfile
import time
import sys
import subprocess
from pathlib import Path
import monte_benchmark as m
from lan_probe import PORT, private_ipv4, recv_exact, send_exact

def pair(conn,code):
    end=time.monotonic()+10
    hello=recv_exact(conn,12,end)
    if hello[:4]!=b'CGC2':
        send_exact(conn,b'BADM',end)
        raise PermissionError('Select Run persistent Monte Carlo on Xbox 0.9.0')
    if not hmac.compare_digest(hello[4:],code.encode('ascii')):
        send_exact(conn,b'BADC',end)
        raise PermissionError('Incorrect one-time code')
    send_exact(conn,b'OKAY',end)

def candidates(jobs):
    return sorted({max(1,jobs//2),max(1,jobs-3),max(1,jobs-2),max(1,jobs-1),jobs})

def choose(calibration):
    return min(calibration,key=lambda k:(statistics.median(calibration[k]),k))

def local_series(count,n,jobs,seed,threads,expected=None):
    times=[]
    for _ in range(7):
        start=time.perf_counter()
        counts=m.local_jobs(count,n,jobs,seed,threads)
        times.append(time.perf_counter()-start)
        if expected is None: expected=counts
        if expected!=counts: raise ValueError('native reference changed')
    return expected,times

def run_session(conn,count,n,jobs,seed,threads,expected,trials,split=None):
    options=[split] if split is not None else candidates(jobs)
    rounds=1+2*len(options)+trials
    send_exact(conn,struct.pack('<I',rounds),time.monotonic()+5)
    def run(rc):
        results,*stats=m.hybrid(count,n,jobs,rc,seed,threads,conn)
        if results!=expected:
            send_exact(conn,b'FAIL',time.monotonic()+5)
            raise ValueError('exact Monte Carlo batch mismatch')
        send_exact(conn,b'PASS',time.monotonic()+5)
        return stats
    cold=run(options[len(options)//2])
    calibration={rc:[] for rc in options}
    for order in (options,list(reversed(options))):
        for rc in order:
            calibration[rc].append(run(rc)[0])
    selected=choose(calibration)
    measured=[run(selected) for _ in range(trials)]
    return cold,calibration,selected,measured,rounds

def summary(n,jobs,threads,before,after,session,trials):
    cold,cal,rc,measured,rounds=session
    base=statistics.median(before+after)
    walls=[x[0] for x in measured]
    median=statistics.median(walls)
    ms=lambda t:f'{1000*t:.3f}'
    med=lambda idx:statistics.median(x[idx] for x in measured)
    lines=['ConsoleGrid 0.9.0 persistent Monte Carlo: PASS',
           f'Samples/batch: {n*jobs:,} | {jobs} jobs | {threads} native threads',
           f'Validated {rounds*jobs}/{rounds*jobs} exact aggregate counts across {rounds} batches',
           f'Cold batch wall: {ms(cold[0])} ms | Xbox setup/submit/readback: {ms(cold[4])} ms',
           'Calibration (2 warm trials per split, excluded from measured results):']
    lines += [f'  Mac {jobs-k}, Xbox {k}: '+', '.join(ms(x) for x in v)+' ms' for k,v in cal.items()]
    lines += [f'Selected: Mac {jobs-rc}, Xbox {rc}',
           f'All-Mac median (14 trials): {ms(base)} ms',
           f'All-Mac before/after medians: {ms(statistics.median(before))} / {ms(statistics.median(after))} ms',
           'All-Mac raw ms: '+', '.join(map(ms,before+after)),
           f'Warm hybrid median ({trials} separate trials): {ms(median)} ms',
           'Hybrid raw ms: '+', '.join(map(ms,walls)),
           f'Hybrid min/max: {ms(min(walls))} / {ms(max(walls))} ms',
           f'Median Mac concurrent: {ms(med(1))} ms | remote request+result: {ms(med(2))} ms',
           f'Median Xbox submit+wait: {ms(med(3))} ms | setup/submit/readback: {ms(med(4))} ms | GPU timestamp: {ms(med(5))} ms',
           f'Warm speedup (median ratio): {base/median:.4f}x',
           f'Warm effective samples/s: {n*jobs/median:,.0f}',
           'Cold start, calibration, pairing, verification excluded from warm speedup.',
           'Repeated deterministic workload; not independent samples or AI inference.',
           'Repeat entire session independently to assess reproducibility.']
    return '\n'.join(lines)+'\n'

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--bind',required=True)
    p.add_argument('--samples',type=int,choices=m.SAMPLES,default=1<<26)
    p.add_argument('--jobs',type=int,choices=range(1,9),default=8)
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
        with tempfile.TemporaryDirectory(prefix='consolegrid-session-') as td:
            count=m.compile_native(td)
            count(1<<20,a.seed,a.threads)
            print('Running 7 all-Mac baseline trials...',flush=True)
            expected,before=local_series(count,a.samples,a.jobs,a.seed,a.threads)
            code=f'{secrets.randbelow(100_000_000):08d}'
            with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
                listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
                listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
                print(f'Mac: {host}:{PORT}\nOne-time code: {code}\nSelect Run persistent Monte Carlo on Xbox. Waiting up to 180 seconds...',flush=True)
                conn,peer=listener.accept()
                with conn:
                    private_ipv4(peer[0]);conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);pair(conn,code)
                    session=run_session(conn,count,a.samples,a.jobs,a.seed,a.threads,expected,a.trials,a.remote_jobs)
            _,after=local_series(count,a.samples,a.jobs,a.seed,a.threads,expected)
        output=summary(a.samples,a.jobs,a.threads,before,after,session,a.trials)
        print(output,end='')
        Path('monte-session-report.txt').write_text(output,encoding='utf-8')
    except (OSError,ValueError,RuntimeError,subprocess.TimeoutExpired) as exc:
        print(f'FAIL: {exc}');return 1
    except KeyboardInterrupt:return 130
    return 0
if __name__=='__main__':raise SystemExit(main())

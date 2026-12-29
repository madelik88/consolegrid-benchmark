#!/usr/bin/env python3
"""Measure fresh transmitted inputs with persistent weights (not LLM inference)."""
import argparse
from pathlib import Path
import statistics
import time
import numpy as np
from consolegrid import connect
from digits_inference import load_model,model,verify_predictions,verify

SPLITS=(10,20,30,40,50,60,75,100)
def batches(x,rows,count,seed=15):
    """New deterministic intensity perturbations; not independent labeled test data."""
    rng=np.random.default_rng(seed)
    for _ in range(count):
        raw=np.rint(x[np.arange(rows)%len(x)]*16).astype('i2')
        yield np.clip(raw+rng.integers(-1,2,size=raw.shape),0,16).astype('f4')/16

def median(v):return statistics.median(v)

def run(bind,rows,trials,repair=False):
    w,x,_=load_model();infer=model(w)
    data=list(batches(x,rows,2+trials))
    cal=data[:2];fresh=data[2:]
    expected=[infer(a) for a in data]
    classes=[z.argmax(1).astype('u1') for z in expected]
    def mac():
        times=[]
        for a,b in zip(fresh,classes[2:]):
            t=time.perf_counter();v=infer(a).argmax(1).astype('u1');times.append(time.perf_counter()-t)
            verify_predictions(v,b)
        return times
    before=mac()
    with connect(bind,w,capacity=rows,requests=64,repair=repair) as s:
        setup=s.setup_seconds;setup_bytes=s.setup_bytes
        # A non-grid full-logit test confirms arbitrary normalized float32 input path.
        probe=cal[0][:min(32,rows)].copy();probe[0,0]=np.float32(.123)
        out,_=s.predict(probe,100,False,0,True);verify(out,infer(probe))
        # One untimed warm request before comparing routes.
        out,_=s.predict(cal[0],100,True,0,True);verify_predictions(out,classes[0])
        calib={}
        for p in SPLITS:
            values=[]
            for a,b in zip(cal,classes[:2]):
                out,m=s.predict(a,p,True,0,True);verify_predictions(out,b);values.append(m['wall_seconds'])
            calib[p]=values
        best=min(calib,key=lambda p:median(calib[p]))
        hybrid=[];allx=[]
        # Alternate order to reduce systematic warm-up bias.
        for i,(a,b) in enumerate(zip(fresh,classes[2:])):
            for p,target in ([(best,hybrid),(100,allx)] if i%2==0 else [(100,allx),(best,hybrid)]):
                out,m=s.predict(a,p,True,0,True);verify_predictions(out,b);target.append(m)
    after=mac()
    base=median(before+after)
    ms=lambda t:f'{1000*t:.3f}'
    h=median([m['wall_seconds'] for m in hybrid])
    ax=median([m['wall_seconds'] for m in allx])
    lines=['ConsoleGrid v0.15.0 streaming inference: PASS',
           f'Fixed trained FP32 MLP: 1,126,410 weights/bias parameters | {rows} input rows/request',
           f'Model setup wall: {ms(setup)} ms | {setup_bytes} bytes (FP32 and INT8 weights; no dataset upload)',
           'All streamed batches are deterministic intensity perturbations, not new labeled accuracy samples.',
           'FP32 non-grid full-logit probe: PASS; every compact prediction matches independent Mac FP32.',
           'Calibration (2 batches/split, excluded from measured trials):']
    lines += [f'  Xbox {p:3d}%: '+', '.join(map(ms,calib[p]))+' ms' for p in SPLITS]
    lines += [f'Selected nonzero route: Xbox {best}% | Mac {100-best}%',
              f'Mac classification baseline ({2*trials} trials): {ms(base)} ms | {rows/base:,.0f} rows/s',
              f'Mac before/after median: {ms(median(before))} / {ms(median(after))} ms',
              f'All-Xbox streaming median: {ms(ax)} ms | {rows/ax:,.0f} rows/s',
              f'Selected streaming route median: {ms(h)} ms | {rows/h:,.0f} rows/s',
              f'Speedup vs Mac: {base/h:.4f}x',
              'Selected raw ms: '+', '.join(ms(m['wall_seconds']) for m in hybrid),
              f'Remote request/result median: {ms(median([m["remote_seconds"] for m in hybrid]))} ms',
              f'GPU timestamp median: {ms(median([m["gpu_seconds"] for m in hybrid]))} ms',
              f'Application bytes/request+reply: {hybrid[0]["application_bytes"]} | input encoding: {hybrid[0]["encoding"]}',
              'Recommended measured route: '+(('Xbox only' if best==100 else 'hybrid') if h<base else 'Mac only'),
              'Measured wall includes input wire encoding, input upload, inference, output and transport; excludes independent validation.',
              'Warm timing excludes initial weight setup and pairing. ACK is sent after measured output; no generic LLM support.',
              'Repeat independently to assess reproducibility.']
    return '\n'.join(lines)+'\n'

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--bind');p.add_argument('--pair',action='store_true')
    p.add_argument('--rows',type=int,default=5760,choices=range(1,8193),metavar='1..8192')
    p.add_argument('--trials',type=int,default=7,choices=range(3,8))
    a=p.parse_args()
    try:
        report=run(a.bind,a.rows,a.trials,a.pair);print(report,end='');Path('stream-inference-report.txt').write_text(report)
    except (OSError,ValueError,RuntimeError) as exc:print(f'FAIL: {exc}');return 1
    return 0
if __name__=='__main__':raise SystemExit(main())

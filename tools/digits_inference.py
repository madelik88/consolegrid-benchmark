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
ARCH=(64,1024,1024,10)
WEIGHTS=1126410
QWORDS=282624

def load_model(path=None):
    data=json.loads(Path(path or Path(__file__).with_name('digits_large_model.json')).read_text())
    if data['architecture']!=list(ARCH) or data['test_count']!=360:
        raise ValueError('unsupported model')
    decode=lambda k:zlib.decompress(base64.b64decode(data[k],validate=True))
    w=np.frombuffer(decode('weights_f32le_zlib_b64'),dtype='<f4').copy()
    pixels=np.frombuffer(decode('test_pixels_u8_zlib_b64'),dtype='u1')
    y=np.frombuffer(decode('test_labels_u8_zlib_b64'),dtype='u1').copy()
    if w.size!=WEIGHTS or pixels.size!=360*64 or y.size!=360 or not np.isfinite(w).all() or np.max(np.abs(w))>100 or pixels.max()>16 or y.max()>9:
        raise ValueError('invalid model/test data')
    return w,pixels.astype(np.float32).reshape(-1,64)/16,y

def dense_layers(w,architecture=ARCH):
    """Reusable FP32 dense model layout: output-major matrix then bias."""
    if len(architecture)<2 or any(not 1<=n<=4096 for n in architecture):
        raise ValueError('invalid architecture')
    pos=0
    layers=[]
    for k,n in zip(architecture,architecture[1:]):
        matrix=w[pos:pos+n*k].reshape(n,k)
        pos+=n*k
        bias=w[pos:pos+n]
        pos+=n
        layers.append((matrix,bias))
    if pos!=w.size:raise ValueError('unexpected model size')
    return layers

def model(w,architecture=ARCH):
    layers=[(np.ascontiguousarray(m.T),b) for m,b in dense_layers(w,architecture)]
    def infer(x):
        for i,(m,b) in enumerate(layers):
            x=x@m+b
            if i+1<len(layers):x=np.maximum(x,np.float32(0))
        return x
    return infer

def quantize_hidden(w):
    """Symmetric signed INT8 hidden weights, one positive FP32 scale per output.
    Return packed GPU uint32 words and FP32 dequantized reference weights.
    Final logit layer remains FP32, including its biases.
    """
    packed=[];ref=[]
    for i,(m,b) in enumerate(dense_layers(w)):
        if i==2:
            ref.extend((m.ravel(),b));continue
        scales=np.max(np.abs(m),axis=1).astype('<f4')/np.float32(127)
        scales=np.where(scales>0,scales,np.float32(1)).astype('<f4')
        q=np.clip(np.rint(m/scales[:,None]),-127,127).astype(np.int8)
        packed.extend((q.tobytes(),scales.tobytes(),b.astype('<f4').tobytes()))
        ref.extend(((q.astype(np.float32)*scales[:,None]).ravel(),b))
    words=np.frombuffer(b''.join(packed),dtype='<u4')
    if words.size!=QWORDS:raise ValueError('quantized layout mismatch')
    return words,np.concatenate(ref).astype('<f4')

def verify(actual,expected):
    if actual.shape!=expected.shape or not np.isfinite(actual).all() or not np.allclose(actual,expected,rtol=1e-4,atol=1e-3):
        raise ValueError('inference logit mismatch')
    if not np.array_equal(actual.argmax(axis=1),expected.argmax(axis=1)):
        raise ValueError('inference prediction mismatch')
    return float(np.max(np.abs(actual-expected))) if actual.size else 0.0

def pair(conn,code):
    end=time.monotonic()+10
    hello=recv_exact(conn,12,end)
    if hello[:4]!=b'CGI5':
        send_exact(conn,b'BADM',end)
        raise PermissionError('Select Run digits AI inference on Xbox')
    if not hmac.compare_digest(hello[4:],code.encode('ascii')):
        send_exact(conn,b'BADC',end)
        raise PermissionError('Incorrect one-time code')
    send_exact(conn,b'OKAY',end)

def setup(conn,w,q,x,rounds):
    end=time.monotonic()+45
    wb=w.astype('<f4',copy=False).tobytes();xb=x.astype('<f4',copy=False).tobytes()
    t=time.perf_counter()
    send_exact(conn,struct.pack('<III',len(x),rounds,1),end)
    send_exact(conn,wb,end);send_exact(conn,q.astype('<u4',copy=False).tobytes(),end);send_exact(conn,xb,end)
    magic,us=struct.unpack('<4sQ',recv_exact(conn,12,end))
    if magic!=b'IRD1' or not 0<us<=40_000_000:raise ValueError('invalid setup reply')
    return time.perf_counter()-t,us/1e6,len(wb)+q.nbytes+len(xb)+8

def remote(conn,first,n,kernel,compact):
    if not 0<=first<8192 or not 1<=n<=8192-first or kernel not in (0,1):
        raise ValueError('invalid inference request')
    end=time.monotonic()+45
    t=time.perf_counter()
    send_exact(conn,struct.pack('<III',first,n,kernel+2*int(compact)),end)
    magic,f,r,dispatch,total,gpu=HEADER.unpack(recv_exact(conn,HEADER.size,end))
    if (magic,f,r)!=(b'CLS5' if compact else b'INF5',first,n) or not 0<dispatch<=total<=40_000_000 or gpu>total:
        raise ValueError('invalid inference reply')
    if compact:
        result=np.frombuffer(recv_exact(conn,n,end),dtype='u1')
    else:
        result=np.frombuffer(recv_exact(conn,n*40,end),dtype='<f4').reshape(n,10)
    return result,time.perf_counter()-t,dispatch/1e6,total/1e6,gpu/1e6

def verify_predictions(actual,expected):
    if actual.shape!=expected.shape or not np.array_equal(actual,expected):
        raise ValueError('classification mismatch')

def baseline(infer,x,expected):
    times={'logits':[],'classes':[]}
    labels=expected.argmax(axis=1).astype('u1')
    for i in range(7):
        order=['logits','classes'] if i%2==0 else ['classes','logits']
        for mode in order:
            t=time.perf_counter()
            v=infer(x)
            if mode=='classes':v=v.argmax(axis=1).astype('u1')
            times[mode].append(time.perf_counter()-t)
            if mode=='classes':verify_predictions(v,labels)
            else:verify(v,expected)
    return times

def median_metric(values,index):
    return statistics.median(v[index] for v in values)

def choose_kernel(full,allow_quant=True):
    # A/B uses identical weights, inputs, full logits and resident buffers.
    use_gpu=all(v[4]>0 for values in full.values() for v in values)
    metric=4 if use_gpu else 0
    return min(full if allow_quant else (0,),key=lambda k:median_metric(full[k],metric)),use_gpu

def session(conn,w,q,x,infer,expected,quant_expected,trials):
    init=setup(conn,w,q,x,18+3*trials)
    labels=expected.argmax(axis=1).astype('u1')
    qlabels=quant_expected.argmax(axis=1).astype('u1')
    allow_quant=np.array_equal(labels,qlabels)
    full={0:[],1:[]}
    calibration={}
    measured=[]
    with concurrent.futures.ThreadPoolExecutor(max_workers=1) as pool:
        def run(n,kernel,compact):
            t=time.perf_counter()
            future=pool.submit(remote,conn,0,n,kernel,compact)
            local=infer(x[n:]) if n<len(x) else None
            if compact and local is not None:local=local.argmax(axis=1).astype('u1')
            gpu,rt,submit,total,gt=future.result()
            combined=np.concatenate((gpu,local),axis=0) if local is not None else gpu
            wall=time.perf_counter()-t
            try:
                if compact:verify_predictions(combined,labels);err=None
                else:err=verify(combined,quant_expected if kernel else expected)
            except ValueError:
                send_exact(conn,b'FAIL',time.monotonic()+5);raise
            send_exact(conn,b'PASS',time.monotonic()+5)
            return wall,rt,submit,total,gt,err
        cold=[run(len(x),k,False) for k in (0,1)]
        for i in range(trials):
            for k in ((0,1) if i%2==0 else (1,0)):
                full[k].append(run(len(x),k,False))
        kernel,used_gpu=choose_kernel(full,allow_quant)
        for percent in (5,10,20,30,40,50,60,75):
            n=max(1,len(x)*percent//100)
            calibration[percent]=[run(n,kernel,True) for _ in range(2)]
        percent=min(calibration,key=lambda p:median_metric(calibration[p],0))
        remote_n=max(1,len(x)*percent//100)
        for _ in range(trials):measured.append(run(remote_n,kernel,True))
    return init,cold,full,kernel,used_gpu,calibration,percent,measured

def report(x,y,expected,quant_expected,before,after,trials,results):
    init,cold,full,kernel,used_gpu,calibration,percent,measured=results
    base={mode:statistics.median(before[mode]+after[mode]) for mode in before}
    ms=lambda t:f'{1000*t:.3f}'
    accuracy=float(np.mean(expected[:len(y)].argmax(axis=1)==y))
    names={0:'blocked FP32',1:'blocked INT8 weight-only'}
    n=max(1,len(x)*percent//100)
    lines=['ConsoleGrid v0.15.0 trained digits MLP A/B: PASS',
           'Model: 64 -> 1024 ReLU -> 1024 ReLU -> 10 logits | 1,126,410 trained parameters',
           f'Held-out FP32 accuracy: {accuracy*100:.2f}% ({int(round(accuracy*len(y)))}/{len(y)})',
           f'Held-out INT8 weight-only accuracy: {100*np.mean(quant_expected[:len(y)].argmax(axis=1)==y):.2f}%',
           f'Quantized vs FP32 class agreement: {int(np.sum(quant_expected[:len(y)].argmax(axis=1)==expected[:len(y)].argmax(axis=1)))}/{len(y)}',
           f'Quantization max logit delta vs FP32: {np.max(np.abs(quant_expected-expected)):.6g}',
           f'FP32 model bytes: {WEIGHTS*4}; standalone mixed INT8/FP32 bytes: {QWORDS*4+10250*4} ({100*(1-(QWORDS*4+10250*4)/(WEIGHTS*4)):.2f}% fewer)',
           'A/B session uploads and holds both representations; memory saving refers to standalone weight storage only.',
           'INT8 hidden weights unpacked to FP32 accumulation; final layer FP32; no native INT8 TOPS claim.',
           f'Images/trial: {len(x)} ({len(y)} held-out images repeated {len(x)//len(y)}x)',
           f'Mac local backend: NumPy {np.__version__} FP32 matmul + ReLU',
           f'One-time model/data setup wall: {ms(init[0])} ms | Xbox setup: {ms(init[1])} ms | {init[2]} application bytes']
    for mode in ('logits','classes'):
        lines += [f'All-Mac {mode} median (14 trials): {ms(base[mode])} ms | {len(x)/base[mode]:,.0f} images/s',
                  f'  Before/after medians: {ms(statistics.median(before[mode]))} / {ms(statistics.median(after[mode]))} ms',
                  '  Raw ms: '+', '.join(map(ms,before[mode]+after[mode]))]
    for k in (0,1):
        v=full[k];wall=median_metric(v,0);gt=median_metric(v,4)
        lines += [f'All-Xbox {names[k]} (full logits, {trials} warm trials):',
                  f'  End-to-end median: {ms(wall)} ms | {len(x)/wall:,.0f} images/s',
                  f'  GPU timestamp: {ms(gt)} ms'+(f' | {len(x)/gt:,.0f} images/s' if gt else ' (unavailable)'),
                  f'  GPU submit/wait median: {ms(median_metric(v,2))} ms | first request: {ms(cold[k][0])} ms',
                  '  Raw wall ms: '+', '.join(ms(t[0]) for t in v),
                  f'  Full logits max abs error vs matching precision reference: {max(t[5] for t in v):.6g}; predictions match']
    if all(t[4]>0 for v in full.values() for t in v):
        lines += [f'GPU kernel speedup (FP32 / INT8 weight-only): {median_metric(full[0],4)/median_metric(full[1],4):.4f}x']
    lines += ['INT8 eligible for hybrid only if all reference class predictions agree with FP32.', f'Selected kernel: {names[kernel]} (median GPU timestamp)' if used_gpu else f'Selected kernel: {names[kernel]} (median wall time)',
              'Compact hybrid calibration (2 trials/split; excluded from measured hybrid):']
    for p,v in calibration.items():
        lines.append(f'  Xbox {p}%: '+', '.join(ms(t[0]) for t in v)+' ms')
    wall=median_metric(measured,0);gt=median_metric(measured,4)
    compact_bytes=12+HEADER.size+n;full_bytes=12+HEADER.size+40*n
    lines += [f'Best tested nonzero split: Mac {len(x)-n}, Xbox {n} ({percent}%)',
              f'Compact hybrid median ({trials} fresh warm trials): {ms(wall)} ms | {len(x)/wall:,.0f} images/s',
              '  Raw wall ms: '+', '.join(ms(t[0]) for t in measured),
              f'  Remote request+result: {ms(median_metric(measured,1))} ms | GPU submit/wait: {ms(median_metric(measured,2))} ms | GPU timestamp: {ms(gt)} ms',
              f'  Speedup vs classification-only Mac: {base["classes"]/wall:.4f}x',
              f'  Application bytes/request+reply: {compact_bytes} vs {full_bytes} for full logits at same split ({100*(1-compact_bytes/full_bytes):.2f}% fewer)',
              '  Compact mode returns exact uint8 class IDs, not logits; argmax on Xbox CPU after GPU readback.',
              'Recommended measured route: '+('hybrid (warm)' if wall<base['classes'] else 'Mac only (no measured hybrid advantage)'),
              'Full-logit A/B validates every image; compact requests validate all predicted classes.',
              'Warm timing excludes initial upload, pair, calibration and output verification; includes request/result transport.',
              'Resident dataset benchmark; streaming unseen inputs and LLM inference not measured.',
              'Repeat entire session independently; repeated images are not extra independent accuracy samples.']
    return '\n'.join(lines)+'\n'

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--bind',required=True)
    p.add_argument('--copies',type=int,choices=range(1,17),default=16)
    p.add_argument('--trials',type=int,choices=range(3,8),default=7)
    a=p.parse_args()
    try:
        if sys.byteorder!='little':raise ValueError('little-endian host required')
        w,x,y=load_model()
        x=np.tile(x,(a.copies,1))
        q,qref=quantize_hidden(w)
        infer=model(w);expected=infer(x);quant_expected=model(qref)(x)
        before=baseline(infer,x,expected)
        host=private_ipv4(a.bind);code=f'{secrets.randbelow(100_000_000):08d}'
        with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
            listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
            listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
            print(f'Mac: {host}:{PORT}\nOne-time code: {code}\nSelect Run digits AI inference on Xbox. Waiting up to 180 seconds...',flush=True)
            conn,peer=listener.accept()
            with conn:
                private_ipv4(peer[0]);conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);pair(conn,code)
                results=session(conn,w,q,x,infer,expected,quant_expected,a.trials)
        after=baseline(infer,x,expected)
        output=report(x,y,expected,quant_expected,before,after,a.trials,results)
        print(output,end='');Path('digits-inference-report.txt').write_text(output,encoding='utf-8')
    except (OSError,ValueError,RuntimeError) as exc:print(f'FAIL: {exc}');return 1
    except KeyboardInterrupt:return 130
    return 0
if __name__=='__main__':raise SystemExit(main())

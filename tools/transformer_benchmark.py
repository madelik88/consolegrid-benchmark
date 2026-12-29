"""Xbox FP32 transformer operator conformance, not a trained transformer or LLM.
Private LAN, synthetic bounded operands only. Pairing is not encryption.
"""
import argparse
import hmac
import secrets
import socket
import struct
import time
import statistics
from pathlib import Path
import numpy as np
from lan_probe import PORT, private_ipv4, send_exact, recv_exact
from transformer_reference import rms_norm, rotary, causal_attention, swiglu

HEADER=struct.Struct('<4sIQQQ')
SHAPE=struct.Struct('<5I')
CASES=(
    ('RMSNorm', (0,32,8,128,0)),
    ('RoPE', (1,32,4,64,0)),
    ('Causal attention prefill', (2,64,4,64,0)),
    ('Causal attention KV prefix', (2,1,4,64,127)),
    ('Causal attention multi-query prefix', (2,7,3,32,57)),
    ('SwiGLU', (3,32,8,128,0)),
)
TRIALS=4

def counts(shape):
    op,t,h,d,o=shape
    if not (0<=op<=3 and 1<=t<=128 and 1<=h<=8 and 1<=d<=128 and 0<=o<=127 and t+o<=128 and (op==2 or o==0) and (op!=1 or d%2==0)):
        raise ValueError('invalid shape')
    n=t*h*d
    return n,(h*d if op==0 else t if op==1 else 2*(t+o)*h*d if op==2 else n)

def operands(shape,rng):
    op,t,h,d,o=shape
    n,m=counts(shape)
    a=rng.uniform(-2,2,n).astype('<f4')
    b=rng.uniform(-2,2,m).astype('<f4')
    if op==0:
        a[:h*d]=0 # zero-vector path
    if op==1:
        b=np.arange(t,dtype='<f4')*3;b[0]=0
    return a,b

def reference(shape,a,b):
    op,t,h,d,o=shape
    x=a.reshape(t,h,d)
    if op==0:return rms_norm(x.reshape(t,h*d),b).ravel()
    if op==1:return rotary(x,b).ravel()
    if op==2:
        k,v=b.reshape(2,t+o,h,d)
        return causal_attention(x,k,v,o).ravel()
    return swiglu(a,b).ravel()

def pair(conn,code,end):
    hello=recv_exact(conn,12,end)
    if hello[:4]!=b'CGF1':
        send_exact(conn,b'BADM',end);raise PermissionError('Select Run Transformer operators')
    if not hmac.compare_digest(hello[4:],code.encode('ascii')):
        send_exact(conn,b'BADC',end);raise PermissionError('Incorrect one-time code')
    send_exact(conn,b'OKAY',end)

def request(conn,shape,a,b,expected,end):
    n,m=counts(shape)
    if a.size!=n or b.size!=m or expected.size!=n:raise ValueError('invalid operand size')
    start=time.perf_counter()
    send_exact(conn,SHAPE.pack(*shape),end)
    send_exact(conn,a.astype('<f4',copy=False).tobytes(),end)
    send_exact(conn,b.astype('<f4',copy=False).tobytes(),end)
    magic,size,dispatch,total,gpu=HEADER.unpack(recv_exact(conn,HEADER.size,end))
    if magic!=b'FOP1' or size!=n or not 0<dispatch<=total<=15_000_000 or gpu>dispatch:
        raise ValueError('invalid GPU response')
    out=np.frombuffer(recv_exact(conn,n*4,end),dtype='<f4')
    elapsed=time.perf_counter()-start
    # FP32 shader transcendental implementations and reduction order differ.
    if not np.isfinite(out).all() or not np.allclose(out,expected,rtol=3e-4,atol=5e-5):
        raise ValueError(f'operator {shape[0]} mismatch; max abs error {np.max(np.abs(out-expected))}')
    err=float(np.max(np.abs(out-expected)))
    send_exact(conn,b'PASS',end)
    return elapsed*1000,dispatch/1000,total/1000,gpu/1000,err

def run(conn,code,cases=CASES,trials=TRIALS):
    end=time.monotonic()+55
    pair(conn,code,end)
    rng=np.random.default_rng(20261229)
    send_exact(conn,struct.pack('<I',len(cases)*trials),end)
    lines=['ConsoleGrid v0.16.0 Transformer operators: PASS']
    values=0
    for name,shape in cases:
        results=[];locals_=[];errors=[]
        for i in range(trials):
            a,b=operands(shape,rng)
            start=time.perf_counter();expected=reference(shape,a,b);local=(time.perf_counter()-start)*1000
            result=request(conn,shape,a,b,expected,end)
            values+=expected.size;errors.append(result[-1])
            if i:results.append(result);locals_.append(local)
        med=[statistics.median(c) for c in zip(*results)]
        lines.append(f'{name}: PASS | shape {shape[1:]} | max abs error {max(errors):.6g}')
        lines.append(f'  Mac NumPy reference {statistics.median(locals_):.3f} ms | Xbox GPU {med[3]:.3f} ms | submit+wait {med[1]:.3f} ms | Xbox host {med[2]:.3f} ms | remote {med[0]:.3f} ms')
    if recv_exact(conn,4,end)!=b'DONE':raise ValueError('missing completion marker')
    lines.extend([f'Validated {len(cases)*trials} requests, {values:,} FP32 values.',
                  f'Medians: {trials-1} measured requests/case; first request/case excluded. Error includes all requests.',
                  'Remote wall includes upload and result transport; first device setup may affect first request.',
                  'GPU 0 means timestamp unavailable. Mac reference includes its own checks; not an optimized LLM baseline.',
                  'Explicit KV prefix, no persistent KV cache, GQA, trained Transformer, tokens/s or LLM support.',
                  'Repeat independently to assess reproducibility.'])
    return '\n'.join(lines)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bind',required=True)
    args=parser.parse_args()
    try:
        host=private_ipv4(args.bind)
        code=f'{secrets.randbelow(100_000_000):08d}'
        with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
            listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
            listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
            print(f'Mac: {host}:{PORT}\nOne-time code: {code}\nSelect Run Transformer operators on Xbox. Waiting up to 180 seconds...',flush=True)
            conn,peer=listener.accept()
            with conn:
                private_ipv4(peer[0]);conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
                report=run(conn,code)
        print(report);Path('transformer-report.txt').write_text(report+'\n',encoding='utf-8')
    except (OSError,ValueError) as exc:
        print(f'FAIL: {exc}');return 1
    return 0
if __name__=='__main__':raise SystemExit(main())

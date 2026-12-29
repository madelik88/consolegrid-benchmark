"""Bounded synthetic multilayer FP32 Transformer with session KV caches.
Not a trained language model. Trusted private LAN only; pairing is not encryption.
"""
import argparse
import socket
import struct
import time
from pathlib import Path
import numpy as np
from lan_probe import PORT, private_ipv4, send_exact, recv_exact
from paired_lan import authenticate, configure
from transformer_block import D, WEIGHTS, HEADER, weights, Reference, check_shape

MAX=128
MODE=b'CGS1'
DEFAULT_LAYERS=4
CASES=((32,0),(1,32),(31,33),(64,64),(64,0),(1,64),(63,65),(1,0),(1,1))

def stack_weights(layers):
    if not 1<=layers<=8:raise ValueError('layers must be 1..8')
    return np.stack([weights(180+i) for i in range(layers)]).astype('<f4')

class Stack:
    def __init__(self,w):
        w=np.asarray(w,dtype=np.float32)
        if w.ndim!=2 or w.shape[1]!=WEIGHTS or not 1<=len(w)<=8:raise ValueError('stack weight shape')
        self.blocks=[Reference(row,max_context=MAX) for row in w]
        self.cached=0
    def apply(self,x,offset):
        x=np.asarray(x,dtype=np.float32)
        if x.ndim!=2 or x.shape[1]!=D:raise ValueError('stack input shape')
        check_shape(len(x),offset,self.cached,MAX)
        for block in self.blocks:x=block.apply(x,offset)
        self.cached=offset+len(x)
        return x

def run(conn,code,layers=DEFAULT_LAYERS,cases=CASES):
    end=time.monotonic()+55
    authenticate(conn,code,MODE,end)
    if not 1<=len(cases)<=32:raise ValueError('round count')
    w=stack_weights(layers);ref=Stack(w);rng=np.random.default_rng(42)
    start=time.perf_counter();send_exact(conn,struct.pack('<II',len(cases),layers),end)
    send_exact(conn,w.tobytes(),end)
    magic,setup=struct.unpack('<4sQ',recv_exact(conn,12,end))
    if magic!=b'SRD1' or setup>15_000_000:raise ValueError('bad setup response')
    cache_bytes=layers*MAX*D*2*4
    lines=['ConsoleGrid v0.18.0 resident Transformer stack: PASS',
           f'{layers} distinct blocks | D=128 | 4 heads x 32 | FF=256 | {w.size:,} synthetic FP32 weights | context<=128',
           f'One weight upload: {w.nbytes:,} bytes | allocated KV cache: {cache_bytes:,} bytes',
           f'Remote setup {(time.perf_counter()-start)*1000:.3f} ms | Xbox setup {setup/1000:.3f} ms']
    count=0;maxerr=0;history=None
    for tokens,offset in cases:
        check_shape(tokens,offset,ref.cached,MAX)
        x=rng.uniform(-1,1,(tokens,D)).astype('<f4')
        start=time.perf_counter();expected=ref.apply(x,offset);local=(time.perf_counter()-start)*1000
        # Independently recompute every layer on the full prefix, not merely the last token.
        history=np.concatenate((history,x)) if offset else x
        full=Stack(w).apply(history,0)[-tokens:]
        if not np.allclose(expected,full,rtol=5e-4,atol=1e-4):raise ValueError('reference cache mismatch')
        start=time.perf_counter();send_exact(conn,struct.pack('<II',tokens,offset),end);send_exact(conn,x.tobytes(),end)
        magic,n,dispatch,total,gpu=HEADER.unpack(recv_exact(conn,HEADER.size,end))
        if magic!=b'SOP1' or n!=tokens*D or not 0<dispatch<=total<=15_000_000 or gpu>dispatch:raise ValueError('invalid stack response')
        y=np.frombuffer(recv_exact(conn,n*4,end),'<f4').reshape(tokens,D)
        remote=(time.perf_counter()-start)*1000
        err=float(np.max(np.abs(y-full)))
        if not np.isfinite(y).all() or not np.allclose(y,full,rtol=7e-4,atol=2e-4):raise ValueError(f'stack mismatch offset={offset}, max error={err}')
        send_exact(conn,b'PASS',end);count+=n;maxerr=max(maxerr,err)
        lines.append(f'{tokens:3} tokens @ {offset:3}: PASS | Mac reference {local:.3f} ms | GPU {gpu/1000:.3f} ms | submit+wait {dispatch/1000:.3f} ms | remote {remote:.3f} ms | error {err:.6g}')
    if recv_exact(conn,4,end)!=b'DONE':raise ValueError('missing completion marker')
    lines.extend([f'Validated {len(cases)} requests, {count:,} FP32 values; max abs error {maxerr:.6g}.',
                  f'{layers*8} GPU dispatches per request in one command list; one input upload and final readback.',
                  'Distinct per-layer KV caches and weights persist only for this session; offset zero resets logical context.',
                  'Synthetic weights; no tokenizer, trained model, GQA, quantization or LLM generation.',
                  'Per-request timings, not throughput medians; Mac reference is not an optimized LLM baseline.'])
    return '\n'.join(lines)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bind');parser.add_argument('--pair',action='store_true')
    parser.add_argument('--layers',type=int,choices=range(1,9),default=DEFAULT_LAYERS)
    args=parser.parse_args()
    try:
        host,code=configure(args.bind,args.pair)
        with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
            listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
            print(f'Mac: {host}:{PORT}\nOne-time code: {code}\nSelect Run resident Transformer stack on Xbox. Waiting up to 180 seconds...',flush=True)
            conn,peer=listener.accept()
            with conn:
                private_ipv4(peer[0]);conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);report=run(conn,code,args.layers)
        print(report);Path('transformer-stack-report.txt').write_text(report+'\n',encoding='utf-8')
    except (OSError,ValueError) as exc:print(f'FAIL: {exc}');return 1
    return 0
if __name__=='__main__':raise SystemExit(main())

"""Fixed synthetic FP32 decoder block and session-scoped KV cache test.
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
from transformer_reference import rms_norm,rotary,causal_attention,swiglu

D=128
FF=256
MAX=64
WEIGHTS=164096
MODE=b'CGB1'
HEADER=struct.Struct('<4sIQQQ')
# Prefill, incremental decode, chunk append, full-context boundary, reset.
CASES=((16,0),(1,16),(7,17),(40,24),(32,0),(1,32),(31,33),(1,0),(1,1))

def weights(seed=170):
    rng=np.random.default_rng(seed)
    norm=lambda:rng.uniform(.8,1.2,D).astype('<f4')
    matrix=lambda a,b:rng.normal(0,.045,(a,b)).astype('<f4').clip(-.3,.3).ravel()
    return np.concatenate([norm(),*[matrix(D,D) for _ in range(4)],norm(),matrix(D,FF),matrix(D,FF),matrix(FF,D)]).astype('<f4')

def unpack(w):
    w=np.asarray(w,dtype=np.float32)
    if w.shape!=(WEIGHTS,) or not np.isfinite(w).all() or np.max(np.abs(w))>2:raise ValueError('invalid weights')
    return (w[:128],w[128:16512].reshape(D,D),w[16512:32896].reshape(D,D),
            w[32896:49280].reshape(D,D),w[49280:65664].reshape(D,D),w[65664:65792],
            w[65792:98560].reshape(D,FF),w[98560:131328].reshape(D,FF),w[131328:].reshape(FF,D))

def check_shape(tokens,offset,cached,max_context=MAX):
    if not (1<=tokens<=max_context and 0<=offset<max_context and tokens+offset<=max_context and (offset==0 or offset==cached)):
        raise ValueError('invalid cache append')

class Reference:
    def __init__(self,w,max_context=MAX):
        self.max_context=max_context;self.w=unpack(w);self.k=None;self.v=None;self.cached=0
    def apply(self,x,offset):
        x=np.asarray(x,dtype=np.float32)
        if x.ndim!=2 or x.shape[1]!=D or not np.isfinite(x).all() or np.max(np.abs(x),initial=0)>8:raise ValueError('invalid input')
        t=len(x);check_shape(t,offset,self.cached,self.max_context)
        n1,qw,kw,vw,ow,n2,gw,uw,dw=self.w
        n=rms_norm(x,n1);pos=np.arange(offset,offset+t,dtype=np.float32)
        q=rotary((n@qw).reshape(t,4,32),pos)
        k=rotary((n@kw).reshape(t,4,32),pos);v=(n@vw).reshape(t,4,32)
        self.k=np.concatenate((self.k,k)) if offset else k
        self.v=np.concatenate((self.v,v)) if offset else v
        self.cached=offset+t
        residual=x+causal_attention(q,self.k,self.v,offset).reshape(t,D)@ow
        norm=rms_norm(residual,n2)
        return residual+swiglu(norm@gw,norm@uw)@dw

def run(conn,code,cases=CASES):
    end=time.monotonic()+55
    authenticate(conn,code,MODE,end)
    if not 1<=len(cases)<=32:raise ValueError('round count')
    w=weights();ref=Reference(w);rng=np.random.default_rng(42)
    start=time.perf_counter();send_exact(conn,struct.pack('<I',len(cases)),end)
    send_exact(conn,w.tobytes(),end)
    magic,setup=struct.unpack('<4sQ',recv_exact(conn,12,end))
    if magic!=b'BRD1' or setup>15_000_000:raise ValueError('bad setup response')
    lines=['ConsoleGrid v0.18.0 resident Transformer block: PASS',
           'D=128 | 4 heads x 32 | FF=256 | 164,096 synthetic FP32 weights | context<=64',
           f'One weight upload: {w.nbytes:,} bytes | remote setup {(time.perf_counter()-start)*1000:.3f} ms | Xbox setup {setup/1000:.3f} ms']
    count=0;maxerr=0;history=None
    for tokens,offset in cases:
        check_shape(tokens,offset,ref.cached)
        x=rng.uniform(-1,1,(tokens,D)).astype('<f4')
        start=time.perf_counter();expected=ref.apply(x,offset);local=(time.perf_counter()-start)*1000
        # Independently reprocess full prefix: expose cache indexing/causal errors.
        history=np.concatenate((history,x)) if offset else x
        full=Reference(w).apply(history,0)[-tokens:]
        if not np.allclose(expected,full,rtol=3e-4,atol=5e-5):raise ValueError('reference cache mismatch')
        start=time.perf_counter();send_exact(conn,struct.pack('<II',tokens,offset),end);send_exact(conn,x.tobytes(),end)
        magic,n,dispatch,total,gpu=HEADER.unpack(recv_exact(conn,HEADER.size,end))
        if magic!=b'BOP1' or n!=tokens*D or not 0<dispatch<=total<=15_000_000 or gpu>dispatch:raise ValueError('invalid block response')
        y=np.frombuffer(recv_exact(conn,n*4,end),'<f4').reshape(tokens,D)
        remote=(time.perf_counter()-start)*1000
        err=float(np.max(np.abs(y-full)))
        if not np.isfinite(y).all() or not np.allclose(y,full,rtol=5e-4,atol=1e-4):raise ValueError(f'block mismatch offset={offset}, max error={err}')
        send_exact(conn,b'PASS',end);count+=n;maxerr=max(maxerr,err)
        lines.append(f'{tokens:2} tokens @ {offset:2}: PASS | Mac reference {local:.3f} ms | GPU {gpu/1000:.3f} ms | submit+wait {dispatch/1000:.3f} ms | remote {remote:.3f} ms | error {err:.6g}')
    if recv_exact(conn,4,end)!=b'DONE':raise ValueError('missing completion marker')
    lines.extend([f'Validated {len(cases)} requests, {count:,} FP32 values; max abs error {maxerr:.6g}.',
                  'Each GPU request uses 8 dispatches in one command list, one input upload and final readback.',
                  'KV cache and weights persist only for this session; offset zero resets logical context.',
                  'Synthetic weights; no tokenizer, trained model, GQA, quantization or LLM generation.',
                  'Per-request timings, not throughput medians; Mac reference is not an optimized LLM baseline.'])
    return '\n'.join(lines)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bind');parser.add_argument('--pair',action='store_true')
    args=parser.parse_args()
    try:
        host,code=configure(args.bind,args.pair)
        with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
            listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
            print(f'Mac: {host}:{PORT}\nOne-time code: {code}\nSelect Run resident Transformer block on Xbox. Waiting up to 180 seconds...',flush=True)
            conn,peer=listener.accept()
            with conn:
                private_ipv4(peer[0]);conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);report=run(conn,code)
        print(report);Path('transformer-block-report.txt').write_text(report+'\n',encoding='utf-8')
    except (OSError,ValueError) as exc:print(f'FAIL: {exc}');return 1
    return 0
if __name__=='__main__':raise SystemExit(main())

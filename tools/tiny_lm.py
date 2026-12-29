"""Experimental word-level language generator using Xbox v0.18 resident stack.
Mac: tokenizer, embeddings, final RMSNorm, vocabulary projection, greedy sampling.
Xbox: the two trained Transformer blocks and KV cache. LAN only.
"""
import argparse
import socket
import struct
import time
from pathlib import Path
import numpy as np
from lan_probe import PORT, private_ipv4, send_exact, recv_exact
from paired_lan import authenticate, configure
from transformer_stack import Stack, MODE, MAX, D, WEIGHTS, HEADER
from transformer_reference import rms_norm
from transformer_block import unpack

ROOT=Path(__file__).resolve().parent
class Model:
    def __init__(self,path=ROOT/'tiny_lab_lm.npz'):
        with np.load(path,allow_pickle=False) as data:
            self.w=np.asarray(data['weights'],dtype='<f4')
            self.emb=np.asarray(data['embedding'],dtype='<f4')
            self.head=np.asarray(data['head'],dtype='<f4')
            self.final=np.asarray(data['final'],dtype='<f4')
            self.vocab=data['vocab'].tolist()
        n=len(self.vocab)
        if self.w.ndim!=2 or self.w.shape[1]!=WEIGHTS or not 1<=len(self.w)<=8 or self.emb.shape!=(n,D) or self.head.shape!=(D,n) or self.final.shape!=(D,) or not 4<=n<=4096 or self.vocab[:3]!=['<pad>','<bos>','<eos>'] or len(set(self.vocab))!=n:
            raise ValueError('invalid model')
        for row in self.w:unpack(row)
        if not all(np.isfinite(a).all() for a in (self.emb,self.head,self.final)) or np.max(np.abs(self.emb))>8:raise ValueError('invalid model values')
        self.ids={v:i for i,v in enumerate(self.vocab)}
    def tokenize(self,prompt):
        words=prompt.lower().replace('.',' . ').split()
        if not words or any(w not in self.ids or self.ids[w]<3 for w in words):
            raise ValueError('Prompt outside toy vocabulary; try "il tecnico" or "il chimico"')
        return [1]+[self.ids[w] for w in words]
    def logits(self,hidden):
        return rms_norm(hidden,self.final)@self.head
    def next(self,hidden):
        logits=self.logits(hidden)
        logits[:2]=-np.inf
        return int(np.argmax(logits))
    def decode(self,tokens):
        words=[]
        for t in tokens:
            if t==2:break
            if t>=3:words.append(self.vocab[t])
        return ' '.join(words).replace(' .','.')

def check_rounds(ids,steps):
    if not 1<=steps<=32 or len(ids)+steps-1>MAX:raise ValueError('steps 1..32; total context <=128')

def generate_local(model,ids,steps):
    check_rounds(ids,steps);ref=Stack(model.w);out=[];offset=0;x=model.emb[ids]
    start=time.perf_counter()
    for _ in range(steps):
        h=ref.apply(x,offset);token=model.next(h[-1]);out.append(token);offset+=len(x);x=model.emb[[token]]
    return out,(time.perf_counter()-start)*1000

def run(conn,code,model,ids,steps):
    check_rounds(ids,steps);end=time.monotonic()+55
    authenticate(conn,code,MODE,end)
    start=time.perf_counter();send_exact(conn,struct.pack('<II',steps,len(model.w)),end);send_exact(conn,model.w.tobytes(),end)
    magic,setup=struct.unpack('<4sQ',recv_exact(conn,12,end))
    if magic!=b'SRD1' or setup>15_000_000:raise ValueError('bad setup response')
    setup_wall=(time.perf_counter()-start)*1000
    history=list(ids);offset=0;x=model.emb[ids];out=[];timings=[];gpu_times=[];maxhidden=0.;maxlogit=0.;count=0
    for _ in range(steps):
        start=time.perf_counter();send_exact(conn,struct.pack('<II',len(x),offset),end);send_exact(conn,x.tobytes(),end)
        magic,n,dispatch,total,gpu=HEADER.unpack(recv_exact(conn,HEADER.size,end))
        if magic!=b'SOP1' or n!=len(x)*D or not 0<dispatch<=total<=15_000_000 or gpu>dispatch:raise ValueError('invalid response')
        y=np.frombuffer(recv_exact(conn,n*4,end),'<f4').reshape(len(x),D)
        token=model.next(y[-1]);wall=(time.perf_counter()-start)*1000
        # Compare with a fresh full-prefix reference on the same tokens, including logits.
        ref=Stack(model.w).apply(model.emb[history],0)[-len(x):]
        if not np.isfinite(y).all() or not np.allclose(y,ref,rtol=7e-4,atol=3e-4):raise ValueError('hidden state mismatch')
        local_logits=model.logits(ref);gpu_logits=model.logits(y)
        if not np.allclose(gpu_logits,local_logits,rtol=7e-4,atol=3e-4) or token!=model.next(ref[-1]):raise ValueError('logits/token mismatch')
        maxhidden=max(maxhidden,float(np.max(np.abs(y-ref))));maxlogit=max(maxlogit,float(np.max(np.abs(gpu_logits-local_logits))))
        send_exact(conn,b'PASS',end);out.append(token);timings.append(wall);gpu_times.append(gpu/1000);count+=n
        history.append(token);offset+=len(x);x=model.emb[[token]]
    if recv_exact(conn,4,end)!=b'DONE':raise ValueError('missing completion marker')
    baseline,local_ms=generate_local(model,ids,steps)
    if baseline!=out:raise ValueError('independent cached local generation differs')
    # Fixed request count required by v0.18 protocol; rounds past EOS validate cache but are not displayed text.
    meaningful=out.index(2)+1 if 2 in out else len(out)
    warm=timings[1:meaningful];warm_gpu=gpu_times[1:meaningful]
    return '\n'.join([
        'ConsoleGrid Mac v0.19.0 experimental trained language model: PASS',
        f'Trained blocks (Xbox): {len(model.w)} | block weights: {model.w.size:,} | vocabulary: {len(model.vocab)} words/special tokens',
        f'Model parameters (including Mac embeddings/head/norm): {model.w.size+model.emb.size+model.head.size+model.final.size:,}',
        f'Prompt: {model.decode(ids)}',
        f'Generated text: {model.decode(ids+out)}',
        f'Generated tokens: {meaningful} (including EOS if reached) | validated fixed protocol steps: {steps}',
        f'One weight upload: {model.w.nbytes:,} bytes | setup wall: {setup_wall:.3f} ms | Xbox setup: {setup/1000:.3f} ms',
        f'First generated token after setup: {timings[0]:.3f} ms | GPU {gpu_times[0]:.3f} ms',
        f'Steady decode (excludes first token, post-EOS rounds, verification): {len(warm)} tokens | '+(f'{1000*len(warm)/sum(warm):.3f} tokens/s | median wall {np.median(warm):.3f} ms | GPU {np.median(warm_gpu):.3f} ms' if warm else 'not enough tokens'),
        f'Full validation: {count:,} FP32 hidden values | hidden max abs error {maxhidden:.6g} | logits max abs error {maxlogit:.6g} | greedy tokens match {steps}/{steps}',
        f'Mac cached NumPy generation (all fixed steps): {local_ms:.3f} ms; remote sum (all fixed steps): {sum(timings):.3f} ms; not optimized LLM baseline',
        'Trained on a small original toy corpus; not a chatbot, Qwen, or general reasoning model.',
        'Mac tokenizer/embedding/output projection; Xbox Transformer blocks. Network is authenticated, not encrypted.',
        'Timing excludes initial setup, pairing and independent validation; repeat entire session independently.'
    ])

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bind');parser.add_argument('--pair',action='store_true');parser.add_argument('--prompt',default='la bilancia');parser.add_argument('--steps',type=int,default=10);parser.add_argument('--local',action='store_true')
    args=parser.parse_args()
    try:
        model=Model();ids=model.tokenize(args.prompt);check_rounds(ids,args.steps)
        if args.local:
            out,ms=generate_local(model,ids,args.steps);print('Mac-only:',model.decode(ids+out),f'({ms:.3f} ms; {args.steps} fixed steps)');return 0
        host,code=configure(args.bind,args.pair)
        with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
            listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
            print(f'Mac: {host}:{PORT}\nOne-time code: {code}\nSelect Run resident Transformer stack on Xbox v0.18.0. Waiting up to 180 seconds...',flush=True)
            conn,peer=listener.accept()
            with conn:
                private_ipv4(peer[0]);conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);report=run(conn,code,model,ids,args.steps)
        print(report);Path('tiny-lm-report.txt').write_text(report+'\n',encoding='utf-8')
    except (OSError,ValueError) as exc:print(f'FAIL: {exc}');return 1
    return 0
if __name__=='__main__':raise SystemExit(main())

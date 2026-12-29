"""Stories260K pretrained FP32 decoder on ConsoleGrid Xbox v0.20.0.
Only the legacy llama2.c checkpoint from karpathy/tinyllamas stories260K.
Mac downloads public weights and tokenizer; Xbox executes five resident GQA blocks.
"""
import argparse
import hashlib
import socket
import struct
import time
import urllib.request
from pathlib import Path
import numpy as np
from lan_probe import PORT, private_ipv4, send_exact, recv_exact
from paired_lan import authenticate, configure
from transformer_reference import rms_norm, swiglu

D=64; FF=172; L=5; H=8; KVH=4; HD=8; KVD=32; VOCAB=512; TRAIN_CTX=512; MAX=128; WEIGHTS=45440
MODE=b'CGL1'; HEADER=struct.Struct('<4sIQQQ')
ROOT=Path(__file__).resolve().parent
# Pin the repository revision advertised by the model's file listing.
SOURCE='https://huggingface.co/karpathy/tinyllamas/resolve/0bd21da/stories260K/'
NAMES=('stories260K.bin','tok512.model')
DIGESTS={'stories260K.bin':'b0a507e7ad0f626624f17112325e66691f9076d622e1d3274d103d00299f2696','tok512.model':'dfff07d929db979913f166ec94a6f5ecad4c70cfed8eb5c9cbe7e464455e46f5'}
SHAPES=((L,D),(L,D,D),(L,KVD,D),(L,KVD,D),(L,D,D),(L,D),(L,FF,D),(L,D,FF),(L,FF,D))
EXPECTED_SHARED=28+4*(VOCAB*D+L*WEIGHTS+D+TRAIN_CTX*HD)
EXPECTED_UNSHARED=EXPECTED_SHARED+VOCAB*D*4

def download(folder):
    folder.mkdir(parents=True,exist_ok=True)
    for name in NAMES:
        p=folder/name
        if not p.exists():
            tmp=p.with_suffix(p.suffix+'.part')
            print('Downloading',name,'from Hugging Face...',flush=True)
            try:
                req=urllib.request.Request(SOURCE+name,headers={'User-Agent':'ConsoleGrid/0.20.0'})
                with urllib.request.urlopen(req,timeout=60) as r,tmp.open('wb') as f:
                    data=r.read(2_000_001)
                    if len(data)>2_000_000:raise ValueError('download exceeds checkpoint bound')
                    if hashlib.sha256(data).hexdigest()!=DIGESTS[name]:raise ValueError("download SHA256 mismatch")
                    f.write(data)
                tmp.replace(p)
            finally:tmp.unlink(missing_ok=True)
        if p.stat().st_size>2_000_000:raise ValueError('model file too large')
        verify_file(p)

def verify_file(p):
    if p.stat().st_size>2_000_000:raise ValueError('model file too large')
    actual=hashlib.sha256(p.read_bytes()).hexdigest()
    if actual!=DIGESTS[p.name]:raise ValueError(f'SHA256 mismatch: {p}; remove invalid file and retry')
    print(p.name,'SHA256',actual)

def adjacent_rope(x,positions):
    x=np.asarray(x,dtype='f4')
    t=np.asarray(positions,dtype='f4')[:,None,None]*np.power(np.float32(10000),-np.arange(0,HD,2,dtype='f4')/HD)[None,None,:]
    co,si=np.cos(t),np.sin(t);a,b=x[...,::2],x[...,1::2]
    y=np.empty_like(x);y[...,::2]=a*co-b*si;y[...,1::2]=a*si+b*co
    return y

def attention(q,k,v,offset):
    k=np.repeat(k,H//KVH,axis=1);v=np.repeat(v,H//KVH,axis=1)
    scores=(q.transpose(1,0,2)@k.transpose(1,2,0))/np.float32(np.sqrt(HD))
    mask=np.arange(len(k))[None,:]>np.arange(offset,offset+len(q))[:,None]
    scores=np.where(mask[None,:,:],-np.inf,scores)
    p=np.exp(scores-scores.max(axis=-1,keepdims=True));p/=p.sum(axis=-1,keepdims=True)
    return (p@v.transpose(1,0,2)).transpose(1,0,2).reshape(len(q),D)

class Model:
    def __init__(self,path):
        path=Path(path)
        if path.stat().st_size not in (EXPECTED_SHARED,EXPECTED_UNSHARED):raise ValueError('unexpected legacy checkpoint length')
        raw=path.read_bytes()
        d,ff,l,h,kv,vocab,ctx=struct.unpack_from('<7i',raw)
        if (d,ff,l,h,kv,abs(vocab),ctx)!=(D,FF,L,H,KVH,VOCAB,TRAIN_CTX):raise ValueError('unsupported checkpoint header')
        if len(raw)!=(EXPECTED_SHARED if vocab>0 else EXPECTED_UNSHARED):raise ValueError('bad shared-weight marker')
        data=np.frombuffer(raw,'<f4',offset=28);i=0
        if not np.isfinite(data).all() or np.max(np.abs(data))>100:raise ValueError('checkpoint value out of bound')
        def take(shape):
            nonlocal i
            n=int(np.prod(shape));out=data[i:i+n].reshape(shape);i+=n;return out
        self.emb=take((VOCAB,D))
        n1,q,k,v,o,n2,g,dwn,u=(take(shape) for shape in SHAPES)
        self.final=take((D,))
        take((TRAIN_CTX,HD//2));take((TRAIN_CTX,HD//2)) # old RoPE tables, recomputed for positions
        self.head=self.emb if vocab>0 else take((VOCAB,D))
        if i!=len(data):raise ValueError('checkpoint trailing data')
        self.blocks=[(n1[j],q[j].T,k[j].T,v[j].T,o[j].T,n2[j],g[j].T,u[j].T,dwn[j].T) for j in range(L)]
        self.w=np.stack([np.concatenate([a.ravel() for a in b]) for b in self.blocks]).astype('<f4')
        if self.w.shape!=(L,WEIGHTS):raise ValueError('weight packing')
        self.params=VOCAB*D+L*WEIGHTS+D+(0 if vocab>0 else VOCAB*D)
    def logits(self,h):
        return rms_norm(h,self.final,eps=1e-5)@self.head.T

class Cache:
    def __init__(self,model):
        self.model=model;self.k=[None]*L;self.v=[None]*L;self.offset=0
    def apply(self,x,offset):
        x=np.asarray(x,'f4')
        if x.ndim!=2 or x.shape[1]!=D or not 1<=len(x)<=MAX or offset<0 or offset+len(x)>MAX or (offset!=0 and offset!=self.offset):raise ValueError('bad input/cache append')
        t=len(x);pos=np.arange(offset,offset+t)
        for j,(n1,q,k,v,o,n2,g,u,dwn) in enumerate(self.model.blocks):
            n=rms_norm(x,n1,eps=1e-5)
            qq=adjacent_rope((n@q).reshape(t,H,HD),pos);kk=adjacent_rope((n@k).reshape(t,KVH,HD),pos);vv=(n@v).reshape(t,KVH,HD)
            self.k[j]=np.concatenate((self.k[j],kk)) if offset else kk
            self.v[j]=np.concatenate((self.v[j],vv)) if offset else vv
            r=x+attention(qq,self.k[j],self.v[j],offset)@o
            n=rms_norm(r,n2,eps=1e-5);x=r+swiglu(n@g,n@u)@dwn
        self.offset=offset+t
        return x

def token(logits):
    return int(np.argmax(logits))

def check(ids,steps):
    if not ids or not all(isinstance(t,(int,np.integer)) and 0<=t<VOCAB for t in ids) or not 1<=steps<=32 or len(ids)+steps-1>MAX:raise ValueError('invalid token IDs, steps or context')

def local(model,ids,steps):
    check(ids,steps);cache=Cache(model);x=model.emb[ids];o=0;out=[]
    start=time.perf_counter()
    for _ in range(steps):
        y=cache.apply(x,o);t=token(model.logits(y[-1]));out.append(t);o+=len(x);x=model.emb[[t]]
    return out,1000*(time.perf_counter()-start)

def remote(conn,code,model,ids,steps,eos=2):
    check(ids,steps);end=time.monotonic()+55
    authenticate(conn,code,MODE,end)
    start=time.perf_counter();send_exact(conn,struct.pack('<II',steps,L),end);send_exact(conn,model.w.tobytes(),end)
    magic,setup=struct.unpack('<4sQ',recv_exact(conn,12,end))
    if magic!=b'LRD1' or setup>15_000_000:raise ValueError('bad model setup')
    setup_wall=(time.perf_counter()-start)*1000
    x=model.emb[ids];history=list(ids);offset=0;out=[];times=[];gpus=[];herror=0.;lerror=0.;count=0
    for _ in range(steps):
        start=time.perf_counter();send_exact(conn,struct.pack('<II',len(x),offset),end);send_exact(conn,x.astype('<f4').tobytes(),end)
        magic,n,dispatch,total,gpu=HEADER.unpack(recv_exact(conn,HEADER.size,end))
        if magic!=b'LOP1' or n!=len(x)*D or not 0<dispatch<=total<=15_000_000 or gpu>dispatch:raise ValueError('bad model response')
        y=np.frombuffer(recv_exact(conn,n*4,end),'<f4').reshape(len(x),D)
        if not np.isfinite(y).all():raise ValueError('nonfinite output')
        yl=model.logits(y);t=token(yl[-1]);times.append(1000*(time.perf_counter()-start));gpus.append(gpu/1000)
        ref=Cache(model).apply(model.emb[history],0)[-len(x):]
        rl=model.logits(ref);he=float(np.max(np.abs(y-ref)));le=float(np.max(np.abs(yl-rl)))
        if not np.allclose(y,ref,rtol=2e-3,atol=2e-3) or not np.allclose(yl,rl,rtol=2e-3,atol=2e-3) or t!=token(rl[-1]):raise ValueError(f'validation mismatch hidden={he:.6g}, logits={le:.6g}, step={len(out)}')
        herror=max(herror,he);lerror=max(lerror,le)
        send_exact(conn,b'PASS',end);out.append(t);count+=n;history.append(t);offset+=len(x);x=model.emb[[t]]
    if recv_exact(conn,4,end)!=b'DONE':raise ValueError('missing completion')
    baseline,local_ms=local(model,ids,steps)
    if baseline!=out:raise ValueError('cached Mac greedy sequence differs')
    meaningful=out.index(eos)+1 if eos in out else len(out)
    warm=times[1:meaningful]
    return out,[
        'ConsoleGrid v0.20.0 pretrained Stories260K: PASS',
        f'Parameters: {model.params:,} | 5 blocks | 8 Q / 4 KV heads | D=64 FF=172 | vocabulary 512',
        f'GPU weights: {model.w.size:,} | upload: {model.w.nbytes:,} bytes | setup wall: {setup_wall:.3f} ms | Xbox setup: {setup/1000:.3f} ms',
        f'First generated token after setup: {times[0]:.3f} ms | GPU {gpus[0]:.3f} ms',
        f'Useful generated tokens including EOS: {meaningful} | fixed steps validated: {steps}',
        f'Steady decode: {len(warm)} tokens | '+(f'{1000*len(warm)/sum(warm):.3f} tokens/s | median wall {np.median(warm):.3f} ms | GPU {np.median(gpus[1:meaningful]):.3f} ms' if warm else 'insufficient tokens'),
        f'Validated {count:,} FP32 hidden values | hidden max abs error {herror:.6g} | logits max abs error {lerror:.6g} | greedy match {steps}/{steps}',
        f'Mac cached NumPy all fixed steps: {local_ms:.3f} ms | remote sum: {sum(times):.3f} ms (not optimized LLM baseline)',
        'Tokenizer, embeddings, final norm and output head run on Mac. All five trained blocks and GQA KV cache run on Xbox.',
        'Remote timing excludes setup, pairing, verification and post-EOS rounds from useful throughput. No Qwen, INT8/4 or general HF support.'
    ]

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--model-dir',type=Path,default=ROOT/'stories260k-model');p.add_argument('--prompt',default='Once upon a time');p.add_argument('--steps',type=int,default=24);p.add_argument('--local',action='store_true');p.add_argument('--bind');p.add_argument('--pair',action='store_true');p.add_argument('--no-download',action='store_true')
    a=p.parse_args()
    try:
        try:import sentencepiece as spm
        except ImportError:raise ValueError('Install tokenizer first: python3 -m pip install sentencepiece')
        if not a.no_download:download(a.model_dir)
        else:
            for name in NAMES:verify_file(a.model_dir/name)
        m=Model(a.model_dir/NAMES[0]);sp=spm.SentencePieceProcessor(model_file=str(a.model_dir/NAMES[1]))
        if sp.vocab_size()!=VOCAB or sp.bos_id()!=1 or sp.eos_id()!=2:raise ValueError('unexpected tokenizer metadata')
        ids=[sp.bos_id()]+sp.encode(a.prompt,out_type=int);check(ids,a.steps)
        print(f'Prompt: {a.prompt} | {len(ids)} input tokens',flush=True)
        if a.local:
            out,ms=local(m,ids,a.steps);print('Mac-only:',sp.decode(ids+out[:out.index(2)] if 2 in out else ids+out),f'({ms:.3f} ms fixed steps)');return 0
        host,code=configure(a.bind,a.pair)
        with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
            listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
            print(f'Mac: {host}:{PORT}\nOne-time code: {code}\nSelect Run Stories260K pretrained model on Xbox v0.20.0. Waiting up to 180 seconds...',flush=True)
            conn,peer=listener.accept()
            with conn:
                private_ipv4(peer[0]);conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);out,lines=remote(conn,code,m,ids,a.steps,sp.eos_id())
        text=sp.decode(ids+(out[:out.index(2)] if 2 in out else out));lines.insert(1,'Generated text: '+text)
        report='\n'.join(lines);print(report);Path('stories260k-report.txt').write_text(report+'\n',encoding='utf-8')
    except (OSError,ValueError,RuntimeError) as e:print(f'FAIL: {e}');return 1
    return 0
if __name__=='__main__':raise SystemExit(main())

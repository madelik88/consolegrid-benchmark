#!/usr/bin/env python3
"""Bounded GGUF v3 Llama importer. Convert on Mac to ConsoleGrid CGQ03101.
Supported tensor types: F32, F16, Q4_0, Q8_0, Q6_K. No execution of model code.
"""
import argparse, os, struct, tempfile, hashlib
from pathlib import Path
import numpy as np
MiB=1048576
TYPES={0:(1,4),1:(1,2),2:(32,18),8:(32,34),14:(256,210)}
SCALAR={0:'B',1:'b',2:'H',3:'h',4:'I',5:'i',6:'f',7:'?',10:'Q',11:'q',12:'d'}
def need(ok,msg):
    if not ok: raise ValueError(msg)
class GGUF:
    def __init__(self,path):
        self.path=Path(path);self.size=self.path.stat().st_size
        need(24<=self.size<=8*1024*MiB,'GGUF size limit')
        self.meta={};self.tensors={}
        with self.path.open('rb') as f:
            self.f=f
            need(self.read(4)==b'GGUF' and self.num('I')==3,'Only little-endian GGUF v3')
            nt,nm=self.num('Q'),self.num('Q')
            need(0<nt<=4096 and nm<=4096,'GGUF count limit')
            for _ in range(nm):
                name=self.string().decode('utf8');need(name not in self.meta,'Duplicate metadata')
                self.meta[name]=self.value(self.num('I'))
            for _ in range(nt):
                name=self.string().decode('utf8');n=self.num('I')
                need(name not in self.tensors and n in (1,2),'Unsupported tensor rank/duplicate')
                dims=tuple(self.num('Q') for _ in range(n));kind,off=self.num('I'),self.num('Q')
                need(kind in TYPES and all(0<d<=65536 for d in dims),'Unsupported tensor type/dimension: '+name)
                block,bs=TYPES[kind];need(dims[0]%block==0,'Unaligned tensor: '+name)
                rows=dims[1] if n==2 else 1
                self.tensors[name]=(dims,kind,off,rows*(dims[0]//block)*bs)
            align=self.meta.get('general.alignment',32)
            need(isinstance(align,int) and 1<=align<=4096 and not align&(align-1),'Bad alignment')
            self.base=(f.tell()+align-1)//align*align
            ranges=[]
            for name,(dims,kind,off,size) in self.tensors.items():
                need(off%align==0 and self.base+off+size<=self.size,'Bad extent: '+name)
                ranges.append((off,off+size))
            ranges.sort();need(all(a[1]<=b[0] for a,b in zip(ranges,ranges[1:])),'Overlapping tensors')
        self.mm=np.memmap(self.path,mode='r',dtype='u1')
    def read(self,n):
        need(n>=0 and self.f.tell()+n<=min(self.size,64*MiB),'Truncated or oversized GGUF header')
        b=self.f.read(n);need(len(b)==n,'Truncated GGUF');return b
    def num(self,t):return struct.unpack('<'+t,self.read(struct.calcsize('<'+t)))[0]
    def string(self):
        n=self.num('Q');need(n<=4*MiB,'GGUF string cap');return self.read(n)
    def value(self,t):
        if t in SCALAR:return self.num(SCALAR[t])
        if t==8:return self.string()
        if t==9:
            kind,n=self.num('I'),self.num('Q')
            need(kind!=9 and n<=262144,'GGUF array cap')
            return [self.value(kind) for _ in range(n)]
        raise ValueError('Unknown GGUF metadata type')
    def rows(self,name,lo,hi):
        dims,kind,off,size=self.tensors[name];cols=dims[0];block,bs=TYPES[kind];stride=cols//block*bs
        need(0<=lo<=hi<= (dims[1] if len(dims)==2 else 1),'Row extent')
        start=self.base+off+lo*stride;raw=self.mm[start:start+(hi-lo)*stride]
        if kind in (0,1):return raw.view('<f4' if kind==0 else '<f2').astype(np.float32).reshape(hi-lo,cols)
        b=raw.reshape(-1,bs)
        def half(z):return np.ascontiguousarray(z).view('<f2').astype(np.float32)
        if kind==2:
            q=b[:,2:];scale=half(b[:,:2])
            vals=np.concatenate((q&15,q>>4),axis=1).astype(np.float32)-8
            return (vals*scale).reshape(hi-lo,cols)
        if kind==8:return (b[:,2:].view('i1').astype(np.float32)*half(b[:,:2])).reshape(hi-lo,cols)
        # 256-value Q6_K: four groups of 32 for each half of a block.
        vals=np.empty((len(b),256),np.float32)
        for halfidx in range(2):
            low=b[:,halfidx*64:(halfidx+1)*64];high=b[:,128+halfidx*32:128+(halfidx+1)*32]
            for group in range(4):
                ql=(low[:,(group%2)*32:(group%2+1)*32]>>(4*(group//2)))&15
                qh=(high>>(2*group))&3
                vals[:,halfidx*128+group*32:halfidx*128+(group+1)*32]=(ql|(qh<<4)).astype(np.float32)-32
        scales=b[:,192:208].view('i1').astype(np.float32)*half(b[:,208:210])
        return (vals.reshape(-1,16,16)*scales[:,:,None]).reshape(hi-lo,cols)

def convert(source,out,tok,context):
    g=GGUF(source);m=g.meta
    need(m.get('general.architecture')==b'llama','Only standard Llama architecture')
    def val(k):return m['llama.'+k]
    d,h,l,heads,kv=(int(val(k)) for k in ('embedding_length','feed_forward_length','block_count','attention.head_count','attention.head_count_kv'))
    need(32<=d<=4096 and d%32==0 and 32<=h<=12288 and h%32==0 and 1<=l<=48 and 1<=kv<=heads<=64 and d%heads==0 and heads%kv==0 and d//heads%2==0,'Unsupported dimensions')
    hs=d//heads;k=hs*kv;context=min(context,int(val('context_length')))
    need(75<=context<=512,'Context 75..512 required')
    need(m.get('llama.rope.dimension_count',hs)==hs and m.get('llama.attention.key_length',hs)==hs and m.get('llama.attention.value_length',hs)==hs,'Unsupported partial RoPE/head dimensions')
    need(m.get('llama.rope.scaling.type',b'none')==b'none' and m.get('llama.rope.scaling.factor',1)==1 and not m.get('llama.attention.sliding_window',0),'Unsupported scaling or sliding window')
    eps=float(val('attention.layer_norm_rms_epsilon'));rope=float(m.get('llama.rope.freq_base',10000))
    need(0<eps<=.01 and 1000<=rope<=1e7,'Unsupported epsilon/RoPE')
    need(m.get('tokenizer.ggml.model')==b'llama' and m.get('tokenizer.ggml.bos_token_id',1)==1 and m.get('tokenizer.ggml.eos_token_id',2)==2 and m.get('tokenizer.ggml.add_space_prefix',True),'Only classic Llama SentencePiece tokenizer')
    tokens=m['tokenizer.ggml.tokens'];scores=m['tokenizer.ggml.scores'];v=len(tokens)
    need(3<=v<=32000 and len(scores)==v and np.isfinite(scores).all(),'Tokenizer mismatch')
    pieces=[x.replace('▁'.encode(),b' ') for x in tokens]
    need(b' ' in pieces and max(map(len,pieces))<=4096,'Unsupported tokenizer pieces')
    tied='output.weight' not in g.tensors
    norms=[(f'blk.{i}.attn_norm.weight',d) for i in range(l)]+[(f'blk.{i}.ffn_norm.weight',d) for i in range(l)]+[('output_norm.weight',d)]
    mats=[('token_embd.weight',v,d)]
    for i in range(l):
        mats += [(f'blk.{i}.'+n+'.weight',r,c) for n,r,c in [('attn_q',d,d),('attn_k',k,d),('attn_v',k,d),('attn_output',d,d),('ffn_gate',h,d),('ffn_down',d,h),('ffn_up',h,d)]]
    if not tied:mats.append(('output.weight',v,d))
    names={x[0] for x in norms+mats};need(names==set(g.tensors),'Unexpected/missing tensors: '+str(sorted(set(g.tensors)^names)[:12]))
    for n,c in norms:need(g.tensors[n][0]==(c,) and g.tensors[n][1] in (0,1),'Norm shape/type '+n)
    for n,r,c in mats:need(g.tensors[n][0]==(c,r),'Matrix shape '+n)
    expected=44+sum(c*4 for _,c in norms)+sum(r*c*5//8 for _,r,c in mats)
    need(expected<=2304*MiB and l*context*k*8<=192*MiB,'Converted model exceeds memory policy')
    out=Path(out);tok=Path(tok);need(len({Path(source).resolve(),out.resolve(),tok.resolve()})==3,'Distinct input/outputs required')
    ot=out.with_suffix(out.suffix+'.part');tt=tok.with_suffix(tok.suffix+'.part')
    try:
        with ot.open('wb') as f:
            f.write(b'CGQ03101'+struct.pack('<7i2f',d,h,l,heads,kv,v if tied else -v,context,eps,rope))
            for n,c in norms:
                w=g.rows(n,0,1);need(np.isfinite(w).all(),'Nonfinite norm');f.write(w.astype('<f4').tobytes())
            for i,(n,r,c) in enumerate(mats):
                scales=np.empty((r,c//32),dtype='<f4')
                for start in range(0,r,128):
                    stop=min(start+128,r);w=g.rows(n,start,stop).reshape(stop-start,c//32,32)
                    need(np.isfinite(w).all(),'Nonfinite tensor '+n)
                    s=np.max(np.abs(w),axis=2)/np.float32(7);s[s==0]=1;scales[start:stop]=s
                    z=w/s[:,:,None];q=np.clip(np.sign(z)*np.floor(np.abs(z)+np.float32(.5)),-7,7).astype(np.int8).reshape(stop-start,c)
                    f.write(((q[:,0::2]&15)|((q[:,1::2]&15)<<4)).astype('u1').tobytes())
                f.write(scales.tobytes());print(f'{i+1}/{len(mats)} {n}',flush=True)
        need(ot.stat().st_size==expected,'Converted extent differs')
        with tt.open('wb') as f:
            f.write(struct.pack('<I',max(map(len,pieces))))
            for score,piece in zip(scores,pieces):f.write(struct.pack('<fI',score,len(piece))+piece)
        need(tt.stat().st_size<=8*MiB,'Tokenizer exceeds cap')
        ot.replace(out);tt.replace(tok)
    finally:
        for p in (ot,tt):
            if p.exists():p.unlink()
    print(f'OK: {out} {expected/MiB:.2f} MiB + {tok}. GGUF weights dequantized/requantized; quality not identical.')
if __name__=='__main__':
    a=argparse.ArgumentParser(description=__doc__);a.add_argument('source',type=Path);a.add_argument('--output',default='model.cgq');a.add_argument('--tokenizer',default='tokenizer.bin');a.add_argument('--context',type=int,default=128);x=a.parse_args();convert(x.source,x.output,x.tokenizer,x.context)

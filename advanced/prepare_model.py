#!/usr/bin/env python3
"""Convert a trusted llama2.c legacy FP32 checkpoint to CGQ03001, no pickle.
Run on the Mac; only the compressed result and matching tokenizer go to Windows."""
import argparse, hashlib, os, struct, urllib.request
from pathlib import Path
import numpy as np
URLS = {
    '110': ('https://huggingface.co/karpathy/tinyllamas/resolve/cbffbc90324256436c13dc6b4592c82c1e716354/stories110M.bin','515267168726a1ed1317a64a408492e6af3b67c1f71c5bd98c01d9d721803a24'),
    '42': ('https://huggingface.co/karpathy/tinyllamas/resolve/main/stories42M.bin','9f65a1000e17d0bc167dd6332e0ce5119a0222a3d920cead5bce413bfab2ee7b'),
    '15': ('https://huggingface.co/karpathy/tinyllamas/resolve/58e1696980dcbdf80b2dfe876819104a174f5e78/stories15M.bin','cd590644d963867a2b6e5a1107f51fad663c41d79c149fbecbbb1f95fa81f49a')
}
def digest(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for block in iter(lambda:f.read(1024*1024),b''): h.update(block)
    return h.hexdigest()
def download(choice):
    url,sha=URLS[choice];p=Path('stories'+choice+'M.bin')
    if p.exists() and digest(p)==sha:return p
    tmp=p.with_suffix('.bin.part')
    print('Downloading',p,flush=True)
    with urllib.request.urlopen(url,timeout=60) as r,tmp.open('wb') as f:
        total=0
        while True:
            b=r.read(1024*1024)
            if not b:break
            total+=len(b)
            if total>600*1024*1024:raise ValueError('Download too large')
            f.write(b)
    if digest(tmp)!=sha:raise ValueError('SHA256 mismatch')
    tmp.replace(p);return p
def convert(src,dst,context):
    with src.open('rb') as f:raw=f.read(28)
    if len(raw)!=28:raise ValueError('Truncated checkpoint')
    d,h,l,heads,kv,sv,seq=struct.unpack('<7i',raw);v=abs(sv)
    if not (32<=d<=4096 and d%32==0 and 32<=h<=12288 and h%32==0 and 1<=l<=48 and 1<=heads<=64 and 1<=kv<=heads and d%heads==0 and heads%kv==0 and (d//heads)%2==0 and 3<=v<=32000 and 32<=seq<=131072):
        raise ValueError('Unsupported legacy checkpoint dimensions')
    context=min(context,seq)
    if not 75<=context<=512:raise ValueError('Context must be 75..512')
    k=d//heads*kv;p=0
    def take(n):
        nonlocal p
        at=p;p+=n;return at
    emb=take(v*d);an=take(l*d);q=take(l*d*d);key=take(l*k*d);val=take(l*k*d);o=take(l*d*d);fn=take(l*d)
    w1=take(l*h*d);w2=take(l*d*h);w3=take(l*h*d);norm=take(d);take(seq*(d//heads));cls=emb if sv>0 else take(v*d)
    if src.stat().st_size!=28+4*p:raise ValueError('Legacy checkpoint extent mismatch')
    shapes=[(emb,v,d)]
    for i in range(l):
        shapes += [(q+i*d*d,d,d),(key+i*k*d,k,d),(val+i*k*d,k,d),(o+i*d*d,d,d),(w1+i*h*d,h,d),(w2+i*d*h,d,h),(w3+i*h*d,h,d)]
    if sv<0:shapes.append((cls,v,d))
    expected=36+(2*l*d+d)*4+sum(r*c*5//8 for _,r,c in shapes)
    if expected>384*1024*1024 or l*context*k*8>192*1024*1024:raise ValueError('Target exceeds runtime memory caps')
    arr=np.memmap(src,dtype='<f4',mode='r',offset=28,shape=(p,))
    tmp=dst.with_suffix(dst.suffix+'.part')
    if src.resolve()==dst.resolve():raise ValueError('Input and output must differ')
    with tmp.open('wb') as f:
        f.write(b'CGQ03001'+struct.pack('<7i',d,h,l,heads,kv,sv,context))
        for at,n in [(an,l*d),(fn,l*d),(norm,d)]:
            x=arr[at:at+n]
            if not np.isfinite(x).all():raise ValueError('Nonfinite norm')
            f.write(x.tobytes())
        for i,(at,r,c) in enumerate(shapes):
            # A bounded row batch, followed by scales in row-major order.
            scales=np.empty((r,c//32),dtype='<f4')
            for start in range(0,r,128):
                stop=min(start+128,r);w=np.asarray(arr[at+start*c:at+stop*c]).reshape(stop-start,c//32,32)
                if not np.isfinite(w).all():raise ValueError('Nonfinite weight')
                s=np.max(np.abs(w),axis=2)/np.float32(7)
                s[s==0]=1;scales[start:stop]=s
                z=w/s[:,:,None]
                # Round half away from zero, matching ConsoleGrid C++.
                quant=np.clip(np.sign(z)*np.floor(np.abs(z)+np.float32(.5)),-7,7).astype(np.int8).reshape(stop-start,c)
                packed=(quant[:,0::2]&15)|((quant[:,1::2]&15)<<4)
                f.write(packed.astype(np.uint8).tobytes())
            f.write(scales.tobytes());print(f'Matrix {i+1}/{len(shapes)}',flush=True)
    if tmp.stat().st_size!=expected:raise ValueError('Output extent mismatch')
    tmp.replace(dst);print(f'OK: {dst} ({expected/1048576:.2f} MiB) SHA256 {digest(dst)}',flush=True)
def main():
    a=argparse.ArgumentParser();g=a.add_mutually_exclusive_group(required=True);g.add_argument('--download',choices=URLS);g.add_argument('--input',type=Path)
    a.add_argument('--output',type=Path,default=Path('model.cgq'));a.add_argument('--context',type=int,default=256);args=a.parse_args()
    convert(download(args.download) if args.download else args.input,args.output,args.context)
if __name__=='__main__':main()

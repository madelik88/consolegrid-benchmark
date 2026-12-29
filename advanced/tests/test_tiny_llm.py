"""Generate independent NumPy reference and test the C++ implementation.
Requires NumPy and g++ on x86-64 AVX2/FMA Linux. No pretrained file required.
"""
import pathlib, subprocess, tempfile, struct
import numpy as np
root=pathlib.Path(__file__).resolve().parents[1]
rng=np.random.default_rng(42)
d,h,l,heads,kv,vocab,seq=16,24,2,4,2,8,7
hs=d//heads
kvd=hs*kv
def weights(shape): return rng.normal(0,.15,shape).astype('<f4')
emb=weights((vocab,d))
an=1+weights((l,d))
q=weights((l,d,d))
k=weights((l,kvd,d))
v=weights((l,kvd,d))
o=weights((l,d,d))
fn=1+weights((l,d))
w1=weights((l,h,d));w2=weights((l,d,h));w3=weights((l,h,d))
norm=1+weights((d,))
cls=weights((vocab,d))
parts=[emb,an,q,k,v,o,fn,w1,w2,w3,norm,np.zeros((seq,hs),dtype='<f4'),cls]
def rms(x,w): return x/np.sqrt(np.mean(x*x)+1e-5)*w
def rotate(x,p):
    z=x.reshape(-1,hs).copy()
    angle=p/10000**(np.arange(0,hs,2)/hs)
    re=z[:,::2].copy();im=z[:,1::2].copy()
    z[:,::2]=re*np.cos(angle)-im*np.sin(angle);z[:,1::2]=re*np.sin(angle)+im*np.cos(angle)
    return z
K=np.zeros((l,seq,kv,hs)); V=K.copy()
expected=[]
for p,token in enumerate([1,7,5,6]):
    x=emb[token].copy()
    for i in range(l):
        n=rms(x,an[i])
        Q=rotate(q[i]@n,p)
        K[i,p]=rotate(k[i]@n,p); V[i,p]=(v[i]@n).reshape(kv,hs)
        a=[]
        for j in range(heads):
            group=j//(heads//kv)
            scores=K[i,:p+1,group]@Q[j]/np.sqrt(hs)
            probs=np.exp(scores-scores.max());probs/=probs.sum()
            a.extend(probs@V[i,:p+1,group])
        x=x+o[i]@np.array(a)
        n=rms(x,fn[i]);u=w1[i]@n
        x=x+w2[i]@((u/(1+np.exp(-u)))*(w3[i]@n))
    expected.extend(cls@rms(x,norm))
with tempfile.TemporaryDirectory() as t:
    t=pathlib.Path(t)
    (t/'model').write_bytes(struct.pack('<7i',d,h,l,heads,kv,-vocab,seq)+b''.join(x.astype('<f4').tobytes() for x in parts))
    pieces=['<unk>','<s>','</s>',' ','b','a','ab',' ab']
    data=struct.pack('<I',max(map(len,pieces)))
    for i,piece in enumerate(pieces): data+=struct.pack('<fI',float(i),len(piece))+piece.encode()
    (t/'tokenizer').write_bytes(data)
    np.savetxt(t/'logits',expected)
    subprocess.run(['g++','-std=c++14','-O2','-Wall','-Wextra','-Isrc','-mavx2','-mfma','src/tiny_llm.cpp','src/tiny_llm_avx2.cpp','tests/tiny_llm_test.cpp','-o',str(t/'test')],cwd=root,check=True)
    subprocess.run([str(t/'test'),str(t/'model'),str(t/'tokenizer'),str(t/'logits')],check=True)

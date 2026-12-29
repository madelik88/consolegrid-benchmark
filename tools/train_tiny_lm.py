"""Reproducible, entirely local experimental word-level language-model training.
Original toy Italian laboratory corpus. NumPy only; no external model or dataset.
"""
import json
from pathlib import Path
import numpy as np
from transformer_block import D, FF, WEIGHTS, unpack
from transformer_stack import Stack
from transformer_reference import rms_norm

ROOT=Path(__file__).resolve().parent
SEED=190
LAYERS=2
# Deliberately small controlled corpus. Not a benchmark of language ability.
CORPUS=[
 "il tecnico misura il ph del campione .",
 "il tecnico registra il risultato nel quaderno .",
 "il tecnico prepara una soluzione di sale .",
 "il tecnico controlla la temperatura del bagno .",
 "il chimico analizza il campione in laboratorio .",
 "il chimico prepara una soluzione di sodio .",
 "il chimico verifica la purezza del materiale .",
 "il chimico registra la massa del campione .",
 "la bilancia misura la massa del campione .",
 "la pipetta trasferisce un volume di soluzione .",
 "il termometro misura la temperatura del bagno .",
 "il sensore registra la temperatura del sistema .",
 "la soluzione contiene acqua e sale .",
 "il campione contiene una miscela di materiali .",
 "il laboratorio conserva i campioni in sicurezza .",
 "il risultato viene confrontato con il riferimento .",
 "la misura viene ripetuta per verificare il risultato .",
 "la massa viene registrata con attenzione .",
 "il tecnico legge il valore sul display .",
 "il chimico confronta i dati del laboratorio .",
 "la pipetta viene lavata con acqua .",
 "la bilancia viene controllata prima della misura .",
 "il campione viene preparato prima della misura .",
 "il sensore viene controllato prima della misura .",
 "il tecnico annota il valore della temperatura .",
 "il chimico studia le proprieta del materiale .",
 "la soluzione viene mescolata con attenzione .",
 "il laboratorio utilizza strumenti di misura .",
]
HELD_OUT=["il tecnico verifica la massa del campione .","il chimico misura la temperatura del sistema .","la soluzione contiene una miscela di sale .","il sensore misura il valore della temperatura ."]
VOCAB=['<pad>','<bos>','<eos>']+sorted(set(' '.join(CORPUS).split()))
IDX={s:i for i,s in enumerate(VOCAB)}
LEN=12

def examples(sentences):
    arr=np.zeros((len(sentences),LEN+1),np.int64)
    for i,s in enumerate(sentences):
        ids=[1]+[IDX[t] for t in s.split()]+[2]
        arr[i,:len(ids)]=ids
    return arr[:,:-1],arr[:,1:]

def init(rng):
    def mat(a,b):return rng.normal(0,.045,(a,b)).astype('f4')
    p={'emb':mat(len(VOCAB),D),'head':mat(D,len(VOCAB)),'final':np.ones(D,'f4')}
    for l in range(LAYERS):
        for k,a,b in [('q',D,D),('k',D,D),('v',D,D),('o',D,D),('g',D,FF),('u',D,FF),('d',FF,D)]:p[f'{l}{k}']=mat(a,b)
        for k in ('n1','n2'):p[f'{l}{k}']=np.ones(D,'f4')
    return p

def train_step(p,ids,targets,grad=True):
    # Explicit reverse-mode differentiation of the same pre-norm blocks as Xbox.
    tape=[]; grads={}
    class T:
        def __init__(self,a):self.a=a;self.g=None
    def addg(t,g):
        t.g=g if t.g is None else t.g+g
    def op(a,fn):
        t=T(a)
        if grad:tape.append((t,fn))
        return t
    def param(k):
        t=T(p[k])
        if grad:tape.append((t,lambda g:grads.__setitem__(k,g)))
        return t
    def plus(a,b):return op(a.a+b.a,lambda g:(addg(a,g),addg(b,g)))
    def mul(a,b):return op(a.a*b.a,lambda g:(addg(a,g*b.a),addg(b,g*a.a)))
    def mm(a,b):
        aa=a.a;bb=b.a
        return op(aa@bb,lambda g:(addg(a,g@bb.T),addg(b,aa.reshape(-1,aa.shape[-1]).T@g.reshape(-1,g.shape[-1]))))
    def norm(a,w):
        inv=1/np.sqrt(np.mean(a.a*a.a,axis=-1,keepdims=True)+np.float32(1e-6));n=a.a*inv
        def back(g):
            z=g*w.a;addg(a,inv*(z-n*np.mean(z*n,axis=-1,keepdims=True)));addg(w,np.sum(g*n,axis=(0,1)))
        return op(n*w.a,back)
    B,TN=ids.shape
    angle=np.arange(TN,dtype='f4')[:,None]*10000**(-np.arange(16,dtype='f4')/16)
    co=np.cos(angle)[None,None,:,:];si=np.sin(angle)[None,None,:,:]
    def rotate(a,inverse=False):
        u,v=np.split(a,2,axis=-1);s=-si if inverse else si
        return np.concatenate((u*co-v*s,v*co+u*s),axis=-1)
    def heads(a,rot=False):
        v=a.a.reshape(B,TN,4,32).transpose(0,2,1,3)
        return op(rotate(v) if rot else v,lambda g:addg(a,(rotate(g,True) if rot else g).transpose(0,2,1,3).reshape(B,TN,D)))
    def att(q,k,v):
        scale=np.float32(1/np.sqrt(32));s=q.a@k.a.swapaxes(-1,-2)*scale
        s=np.where(np.triu(np.ones((TN,TN),bool),1),-np.inf,s)
        a=np.exp(s-s.max(axis=-1,keepdims=True));a/=a.sum(axis=-1,keepdims=True)
        def back(g):
            g=g.reshape(B,TN,4,32).transpose(0,2,1,3)
            addg(v,a.swapaxes(-1,-2)@g)
            da=g@v.a.swapaxes(-1,-2);ds=a*(da-(da*a).sum(axis=-1,keepdims=True))*scale
            addg(q,ds@k.a);addg(k,ds.swapaxes(-1,-2)@q.a)
        return op((a@v.a).transpose(0,2,1,3).reshape(B,TN,D),back)
    def silu(a):
        s=1/(1+np.exp(-np.clip(a.a,-80,80)))
        return op(a.a*s,lambda g:addg(a,g*s*(1+a.a*(1-s))))
    e=param('emb')
    def embback(g):
        ge=np.zeros_like(e.a);np.add.at(ge,ids,g);addg(e,ge)
    x=op(e.a[ids],embback)
    for l in range(LAYERS):
        f=lambda k:param(f'{l}{k}')
        n=norm(x,f('n1'));c=att(heads(mm(n,f('q')),True),heads(mm(n,f('k')),True),heads(mm(n,f('v'))))
        r=plus(x,mm(c,f('o')));n=norm(r,f('n2'))
        x=plus(r,mm(mul(silu(mm(n,f('g'))),mm(n,f('u'))),f('d')))
    logits=mm(norm(x,param('final')),param('head'))
    z=logits.a-logits.a.max(axis=-1,keepdims=True)
    exp=np.exp(z);prob=exp/exp.sum(axis=-1,keepdims=True)
    mask=targets!=0;count=mask.sum()
    loss=float(-np.log(np.maximum(prob[np.arange(B)[:,None],np.arange(TN)[None,:],targets],1e-30))[mask].mean())
    acc=float((logits.a.argmax(-1)[mask]==targets[mask]).mean())
    if grad:
        prob[np.arange(B)[:,None],np.arange(TN)[None,:],targets]-=1
        logits.g=prob*mask[...,None]/count
        for t,fn in reversed(tape):
            if t.g is not None:fn(t.g)
    return loss,acc,grads,logits.a

def export(p,path):
    w=np.stack([np.concatenate([p[f'{l}{k}'].ravel() for k in ('n1','q','k','v','o','n2','g','u','d')]) for l in range(LAYERS)]).astype('<f4')
    assert w.shape==(LAYERS,WEIGHTS)
    for row in w:unpack(row)
    np.savez_compressed(path,weights=w,embedding=p['emb'],head=p['head'],final=p['final'],vocab=np.array(VOCAB))

def main():
    rng=np.random.default_rng(SEED);p=init(rng);x,y=examples(CORPUS);vx,vy=examples(HELD_OUT)
    before=train_step(p,x,y,False)[:2]
    m={k:np.zeros_like(v) for k,v in p.items()};v={k:np.zeros_like(a) for k,a in p.items()}
    for step in range(1,401):
        ii=rng.integers(len(x),size=8);loss,acc,g,_=train_step(p,x[ii],y[ii])
        for k,a in p.items():
            m[k]=.9*m[k]+.1*g[k];v[k]=.999*v[k]+.001*g[k]**2
            a-=np.float32(.0015 * (1-step/500))* (m[k]/(1-.9**step))/(np.sqrt(v[k]/(1-.999**step))+1e-8)
            np.clip(a,-1.9,1.9,out=a)
        if step%100==0:print(step,loss,acc,flush=True)
    after=train_step(p,x,y,False)[:2];held=train_step(p,vx,vy,False)[:2]
    path=ROOT/'tiny_lab_lm.npz';export(p,path)
    # Independent parity with deployment code.
    with np.load(path,allow_pickle=False) as data:
        w=data['weights'];ref=Stack(w).apply(p['emb'][x[0]],0)
    expected=train_step(p,x[:1],y[:1],False)[3][0]
    np.testing.assert_allclose(rms_norm(ref,p['final'])@p['head'],expected,rtol=3e-4,atol=3e-4)
    info={'seed':SEED,'steps':400,'layers':LAYERS,'vocab':len(VOCAB),'train_sentences':len(x),'held_out_sentences':len(vx),'initial_train_loss':before[0],'final_train_loss':after[0],'train_token_accuracy':after[1],'held_out_loss':held[0],'held_out_token_accuracy':held[1],'parameters':sum(a.size for a in p.values())}
    (ROOT/'tiny_lab_lm_train.json').write_text(json.dumps(info,indent=2)+'\n');print(info,flush=True)
if __name__=='__main__':main()

"""Small bounded NumPy FP32 reference operators for future GPU conformance.
Not a model loader, inference service or Qwen implementation.
"""
import numpy as np

def _array(x):
    x=np.asarray(x,dtype=np.float32)
    if not np.isfinite(x).all():raise ValueError('non-finite operand')
    return x

def rms_norm(x,weight,eps=1e-6):
    x,weight=_array(x),_array(weight)
    if x.ndim<1 or weight.ndim!=1 or not 1<=len(weight)<=4096 or x.shape[-1]!=len(weight) or not np.isfinite(eps) or eps<=0:
        raise ValueError('RMSNorm shape or epsilon')
    return x/np.sqrt(np.mean(x*x,axis=-1,keepdims=True)+np.float32(eps))*weight

def rotary(x,positions,theta=10000.):
    """Split-half RoPE convention, [tokens, heads, head_dim]."""
    x=_array(x);positions=np.asarray(positions)
    if x.ndim!=3 or not 2<=x.shape[-1]<=256 or x.shape[-1]%2 or positions.shape!=(len(x),) or not np.isfinite(positions).all() or np.any(positions<0) or not np.isfinite(theta) or theta<=0:
        raise ValueError('RoPE shape or positions')
    h=x.shape[-1]//2
    freq=np.power(np.float32(theta),-np.arange(h,dtype=np.float32)/h)
    angle=positions.astype('f4')[:,None,None]*freq[None,None,:]
    co,si=np.cos(angle),np.sin(angle)
    a,b=x[...,:h],x[...,h:]
    return np.concatenate((a*co-b*si,b*co+a*si),axis=-1)

def causal_attention(q,k,v,query_offset=0):
    """Equal-head causal attention; KV prefix supplied explicitly.
    [tokens,heads,head_dim]; no GQA, cache management or batching.
    """
    q,k,v=map(_array,(q,k,v))
    if q.ndim!=3 or k.ndim!=3 or k.shape!=v.shape or q.shape[1:]!=k.shape[1:] or not 1<=len(q)<=512 or not 1<=len(k)<=512 or not 1<=q.shape[1]<=32 or not 1<=q.shape[2]<=256 or not isinstance(query_offset,int) or query_offset<0 or query_offset+len(q)>len(k):
        raise ValueError('attention shape or offset')
    scores=(q.transpose(1,0,2)@k.transpose(1,2,0))/np.float32(np.sqrt(q.shape[-1]))
    mask=np.arange(len(k))[None,:] > (np.arange(len(q))+query_offset)[:,None]
    scores=np.where(mask[None,:,:],-np.inf,scores)
    prob=np.exp(scores-np.max(scores,axis=-1,keepdims=True))
    prob/=prob.sum(axis=-1,keepdims=True)
    return (prob@v.transpose(1,0,2)).transpose(1,0,2)

def swiglu(gate,up):
    gate,up=_array(gate),_array(up)
    if gate.shape!=up.shape:raise ValueError('SwiGLU shape')
    return gate/(1+np.exp(-np.clip(gate,-80,80)))*up

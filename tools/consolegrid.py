"""Bounded ConsoleGrid inference client on Mac (fixed 64-1024-1024-10 MLP).
Trusted private LAN only; pairing is not encryption. No arbitrary model execution.
"""
import concurrent.futures
import contextlib
import secrets
from paired_lan import configure
import socket
import struct
import time
import numpy as np
from digits_inference import (HEADER, WEIGHTS, QWORDS, model, quantize_hidden,
                              verify, verify_predictions, pair, load_model)
from lan_probe import PORT, private_ipv4, send_exact, recv_exact

def inputs(x):
    x=np.ascontiguousarray(x,dtype='<f4')
    if x.ndim!=2 or x.shape[1]!=64 or not 1<=len(x)<=8192 or not np.isfinite(x).all() or (x<0).any() or (x>1).any():
        raise ValueError('expected 1..8192 rows of 64 normalized finite input values')
    return x

def encode(x):
    """Use exact 4x smaller uint8 wire encoding only on the /16 grid."""
    grid=x*16
    if np.array_equal(grid,np.rint(grid)):
        return grid.astype('u1').tobytes(),8
    return x.astype('<f4',copy=False).tobytes(),0

class InferenceSession:
    """Sequential requests, at most 64/session. predict() returns output and metrics.
    FP32 is default; optional quantized weights alter numerical semantics.
    With verify=True (default), independently check output on Mac outside measured wall.
    """
    def __init__(self,conn,w,capacity=8192,requests=64):
        if not 1<=capacity<=8192 or not 1<=requests<=64:
            raise ValueError('invalid session bounds')
        w=np.ascontiguousarray(w,dtype='<f4')
        if w.shape!=(WEIGHTS,) or not np.isfinite(w).all() or np.max(np.abs(w))>100:
            raise ValueError('invalid weights')
        self.conn=conn;self.capacity=capacity;self.limit=requests;self.used=0;self.closed=False
        q,qref=quantize_hidden(w)
        self.infer=model(w);self.quant_infer=model(qref)
        self.pool=concurrent.futures.ThreadPoolExecutor(max_workers=1)
        try:
            t=time.perf_counter();end=time.monotonic()+45
            send_exact(conn,struct.pack('<III',capacity,requests,0),end)
            send_exact(conn,w.tobytes(),end);send_exact(conn,q.tobytes(),end)
            magic,us=struct.unpack('<4sQ',recv_exact(conn,12,end))
            if magic!=b'IRD1' or not 0<us<=40_000_000:raise ValueError('invalid session setup')
            self.setup_seconds=time.perf_counter()-t
            self.setup_bytes=12+WEIGHTS*4+QWORDS*4
        except BaseException:
            self.pool.shutdown(wait=True);raise

    def _remote(self,x,kernel,compact):
        n=len(x);end=time.monotonic()+40;t=time.perf_counter()
        data,encoding=encode(x)
        flags=4+encoding+kernel+2*int(compact)
        send_exact(self.conn,struct.pack('<III',0,n,flags),end)
        send_exact(self.conn,data,end)
        magic,f,r,dispatch,total,gpu=HEADER.unpack(recv_exact(self.conn,HEADER.size,end))
        if (magic,f,r)!=(b'CLS5' if compact else b'INF5',0,n) or not 0<dispatch<=total<=40_000_000 or gpu>total:
            raise ValueError('invalid inference response')
        raw=recv_exact(self.conn,n if compact else n*40,end)
        value=np.frombuffer(raw,dtype='u1' if compact else '<f4')
        if not compact:value=value.reshape(n,10)
        if (compact and np.any(value>9)) or not np.isfinite(value).all():raise ValueError('invalid output')
        return value,dict(remote_seconds=time.perf_counter()-t,gpu_seconds=gpu/1e6,
                           submit_seconds=dispatch/1e6,application_bytes=12+len(data)+HEADER.size+len(raw),
                           encoding='uint8/16' if encoding else 'FP32')

    def predict(self,x,remote_percent=100,compact=True,kernel=0,validate=True):
        if self.closed:raise RuntimeError('session closed')
        if not isinstance(remote_percent,int) or not 0<=remote_percent<=100 or kernel not in (0,1):
            raise ValueError('invalid routing or kernel')
        x=inputs(x)
        if len(x)>self.capacity:raise ValueError('batch exceeds capacity')
        n=0 if remote_percent==0 else max(1,len(x)*remote_percent//100)
        infer=self.quant_infer if kernel else self.infer
        if n and self.used>=self.limit:raise RuntimeError('request limit reached')
        t=time.perf_counter()
        if n:
            self.used+=1
            try:
                future=self.pool.submit(self._remote,x[:n],kernel,compact)
                local=infer(x[n:]) if n<len(x) else None
                if compact and local is not None:local=local.argmax(1).astype('u1')
                other,metrics=future.result()
                output=np.concatenate((other,local)) if local is not None else other
                metrics['wall_seconds']=time.perf_counter()-t
                if validate:
                    expected=infer(x)
                    if compact:verify_predictions(output,expected.argmax(1).astype('u1'))
                    else:verify(output,expected)
                send_exact(self.conn,b'PASS',time.monotonic()+5)
            except BaseException:
                # Close on any error, including local exceptions while remote is active.
                self.abort()
                raise
        else:
            output=infer(x)
            if compact:output=output.argmax(1).astype('u1')
            metrics=dict(wall_seconds=time.perf_counter()-t,remote_seconds=0.,gpu_seconds=0.,
                         submit_seconds=0.,application_bytes=0,encoding='local')
        metrics['remote_rows']=n
        return output,metrics

    def abort(self):
        if not self.closed:
            self.closed=True
            try:self.conn.shutdown(socket.SHUT_RDWR)
            except OSError:pass
            self.pool.shutdown(wait=True)
            self.conn.close()

    def close(self):
        if not self.closed:
            try:
                if self.used<self.limit:send_exact(self.conn,bytes(12),time.monotonic()+5)
                if recv_exact(self.conn,4,time.monotonic()+5)!=b'DONE':raise ValueError('invalid session termination')
            finally:self.abort()

@contextlib.contextmanager
def connect(bind=None,w=None,capacity=8192,requests=64,repair=False):
    """Wait for one Xbox connection, then expose serial predict() calls."""
    if w is None:w=load_model()[0]
    host,code=configure(bind,repair)
    with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
        listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
        listener.bind((host,PORT));listener.listen(1);listener.settimeout(180)
        print(f'Mac: {host}:{PORT}\nOne-time code: {code}\nSelect Run digits AI inference on Xbox. Waiting up to 180 seconds...',flush=True)
        conn,peer=listener.accept()
        with conn:
            private_ipv4(peer[0]);conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);pair(conn,code)
            session=InferenceSession(conn,w,capacity,requests)
            try:yield session
            except BaseException:
                session.abort();raise
            else:session.close()

import socket,threading,time,struct,unittest
import numpy as np
from transformer_stack import *

class StackTests(unittest.TestCase):
    def test_weights(self):
        for n in (1,4,8):
            w=stack_weights(n);self.assertEqual(w.shape,(n,WEIGHTS))
            if n>1:self.assertFalse(np.array_equal(w[0],w[1]))
        for n in (0,9):
            with self.assertRaises(ValueError):stack_weights(n)
    def test_cache(self):
        x=np.random.default_rng(1).uniform(-1,1,(128,D)).astype('f4')
        for n in (1,4,8):
            w=stack_weights(n);r=Stack(w)
            y=np.concatenate([r.apply(x[:31],0),r.apply(x[31:32],31),r.apply(x[32:],32)])
            np.testing.assert_allclose(y,Stack(w).apply(x,0),rtol=5e-4,atol=1e-4)
            self.assertTrue(all(b.cached==128 and b.k.shape==(128,4,32) for b in r.blocks))
            np.testing.assert_allclose(r.apply(x[:1],0),Stack(w).apply(x[:1],0))
            self.assertTrue(all(b.cached==1 for b in r.blocks))
            for o in (2,127,128):
                with self.assertRaises(ValueError):r.apply(x[:1],o)
    def test_distinct_layers(self):
        w=stack_weights(2);x=np.ones((4,D),'f4')
        self.assertFalse(np.allclose(Stack(w).apply(x,0),Stack(w[::-1]).apply(x,0)))
    def test_protocol(self):
        a,b=socket.socketpair();errors=[]
        def peer():
            try:
                with b:
                    end=time.monotonic()+30
                    b.sendall(MODE+b'12345678')
                    self.assertEqual(recv_exact(b,4,end),b'OKAY')
                    rounds,layers=struct.unpack('<II',recv_exact(b,8,end))
                    self.assertEqual(layers,4)
                    w=np.frombuffer(recv_exact(b,4*WEIGHTS*layers,end),'<f4').reshape(layers,WEIGHTS);ref=Stack(w)
                    b.sendall(struct.pack('<4sQ',b'SRD1',50))
                    for _ in range(rounds):
                        t,o=struct.unpack('<II',recv_exact(b,8,end))
                        x=np.frombuffer(recv_exact(b,t*D*4,end),'<f4').reshape(t,D)
                        y=ref.apply(x,o)
                        b.sendall(HEADER.pack(b'SOP1',t*D,100,200,50)+y.astype('<f4').tobytes())
                        self.assertEqual(recv_exact(b,4,end),b'PASS')
                    b.sendall(b'DONE')
            except BaseException as e:errors.append(e)
        worker=threading.Thread(target=peer);worker.start()
        with a:report=run(a,'12345678')
        worker.join(31);self.assertFalse(worker.is_alive());self.assertEqual(errors,[])
        self.assertIn('Validated 9 requests, 33,024 FP32 values',report)
        self.assertIn('32 GPU dispatches',report)
    def test_bad_output(self):
        a,b=socket.socketpair()
        def peer():
            with b:
                end=time.monotonic()+10;b.sendall(MODE+b'12345678')
                recv_exact(b,4,end);recv_exact(b,8+WEIGHTS*4,end)
                b.sendall(struct.pack('<4sQ',b'SRD1',50))
                recv_exact(b,8+D*4,end)
                b.sendall(HEADER.pack(b'SOP1',D,100,200,50)+np.full(D,999,'<f4').tobytes())
        worker=threading.Thread(target=peer);worker.start()
        with a,self.assertRaisesRegex(ValueError,'stack mismatch'):run(a,'12345678',1,((1,0),))
        worker.join(11);self.assertFalse(worker.is_alive())
if __name__=='__main__':unittest.main()

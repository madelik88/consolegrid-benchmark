import socket,threading,time,struct,unittest
import numpy as np
from transformer_block import *

class BlockTests(unittest.TestCase):
    def test_layout(self):
        w=weights();self.assertEqual(w.shape,(WEIGHTS,))
        self.assertEqual([x.shape for x in unpack(w)],[(128,),*( [(128,128)]*4 ),(128,),(128,256),(128,256),(256,128)])
        with self.assertRaises(ValueError):unpack(w[:-1])
    def test_cache(self):
        w=weights();r=Reference(w);x=np.random.default_rng(1).normal(0,.3,(64,D)).astype('f4')
        y=np.concatenate([r.apply(x[:31],0),r.apply(x[31:32],31),r.apply(x[32:],32)])
        np.testing.assert_allclose(y,Reference(w).apply(x,0),rtol=3e-4,atol=5e-5)
        np.testing.assert_allclose(r.apply(x[:1],0),Reference(w).apply(x[:1],0))
        for t,o,c in [(0,0,0),(65,0,0),(1,64,64),(1,2,1),(3,62,62)]:
            with self.assertRaises(ValueError):check_shape(t,o,c)
    def test_protocol(self):
        a,b=socket.socketpair();errors=[]
        def peer():
            try:
                with b:
                    end=time.monotonic()+15
                    b.sendall(MODE+b'12345678')
                    self.assertEqual(recv_exact(b,4,end),b'OKAY')
                    rounds,=struct.unpack('<I',recv_exact(b,4,end))
                    w=np.frombuffer(recv_exact(b,4*WEIGHTS,end),'<f4');ref=Reference(w)
                    b.sendall(struct.pack('<4sQ',b'BRD1',50))
                    for _ in range(rounds):
                        t,o=struct.unpack('<II',recv_exact(b,8,end))
                        x=np.frombuffer(recv_exact(b,t*D*4,end),'<f4').reshape(t,D)
                        y=ref.apply(x,o)
                        b.sendall(HEADER.pack(b'BOP1',t*D,100,200,50)+y.astype('<f4').tobytes())
                        self.assertEqual(recv_exact(b,4,end),b'PASS')
                    b.sendall(b'DONE')
            except BaseException as e:errors.append(e)
        worker=threading.Thread(target=peer);worker.start()
        with a:report=run(a,'12345678')
        worker.join(16);self.assertFalse(worker.is_alive());self.assertEqual(errors,[])
        self.assertIn('Validated 9 requests, 16,640 FP32 values',report)
    def test_wrong_output(self):
        a,b=socket.socketpair()
        def peer():
            with b:
                end=time.monotonic()+5;b.sendall(MODE+b'12345678')
                recv_exact(b,4,end);recv_exact(b,4+WEIGHTS*4,end)
                b.sendall(struct.pack('<4sQ',b'BRD1',50))
                recv_exact(b,8+D*4,end)
                b.sendall(HEADER.pack(b'BOP1',D,100,200,50)+np.full(D,999,'<f4').tobytes())
        worker=threading.Thread(target=peer);worker.start()
        with a,self.assertRaisesRegex(ValueError,'block mismatch'):run(a,'12345678',((1,0),))
        worker.join(6);self.assertFalse(worker.is_alive())
if __name__=='__main__':unittest.main()

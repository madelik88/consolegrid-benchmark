import socket,struct,threading,time,unittest
import numpy as np
from transformer_benchmark import *

class TransformerProtocolTests(unittest.TestCase):
    def test_bounds(self):
        for shape in [(4,1,1,1,0),(2,2,1,1,127),(0,1,9,1,0),(1,1,1,3,0),(3,1,1,1,1),(0,0,1,1,0)]:
            with self.assertRaises(ValueError):counts(shape)
        self.assertEqual(counts((2,1,8,128,127)),(1024,262144))
    def test_all_shapes(self):
        rng=np.random.default_rng(1)
        for _,shape in CASES:
            a,b=operands(shape,rng)
            out=reference(shape,a,b)
            self.assertEqual(out.size,counts(shape)[0]);self.assertTrue(np.isfinite(out).all())
    def test_protocol(self):
        host,peer=socket.socketpair();errors=[]
        cases=CASES;trials=2
        def fake():
            try:
                with peer:
                    deadline=time.monotonic()+10
                    peer.sendall(b'CGF112345678')
                    self.assertEqual(recv_exact(peer,4,deadline),b'OKAY')
                    self.assertEqual(struct.unpack('<I',recv_exact(peer,4,deadline))[0],len(cases)*trials)
                    for _,shape in cases:
                        for _ in range(trials):
                            self.assertEqual(SHAPE.unpack(recv_exact(peer,20,deadline)),shape)
                            n,m=counts(shape)
                            a=np.frombuffer(recv_exact(peer,n*4,deadline),'<f4')
                            b=np.frombuffer(recv_exact(peer,m*4,deadline),'<f4')
                            output=reference(shape,a,b)
                            peer.sendall(HEADER.pack(b'FOP1',n,100,200,50)+output.astype('<f4').tobytes())
                            self.assertEqual(recv_exact(peer,4,deadline),b'PASS')
                    peer.sendall(b'DONE')
            except BaseException as e:errors.append(e)
        worker=threading.Thread(target=fake);worker.start()
        with host:report=run(host,'12345678',cases,trials)
        worker.join(11);self.assertFalse(worker.is_alive());self.assertFalse(errors)
        self.assertIn('Validated 12 requests',report)
    def test_bad_output(self):
        host,peer=socket.socketpair()
        with host,peer:
            shape=(0,1,1,1,0);a=b=np.ones(1,'<f4')
            peer.sendall(HEADER.pack(b'FOP1',1,100,200,50)+struct.pack('<f',999))
            with self.assertRaises(ValueError):request(host,shape,a,b,reference(shape,a,b),time.monotonic()+2)
if __name__=='__main__':unittest.main()

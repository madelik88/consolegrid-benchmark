import socket,threading,struct,time,unittest
import numpy as np
from tiny_lm import Model, generate_local, run, Stack, MODE, D, WEIGHTS, HEADER, recv_exact

class TinyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.model=Model()
    def test_local(self):
        m=self.model;ids=m.tokenize('la bilancia');out,ms=generate_local(m,ids,10)
        self.assertEqual(len(out),10);self.assertGreater(ms,0);self.assertTrue(m.decode(ids+out).startswith('la bilancia '))
        self.assertIn(2,out)
        with self.assertRaises(ValueError):m.tokenize('unknown')
        with self.assertRaises(ValueError):generate_local(m,ids,33)
    def protocol(self,bad=False):
        a,b=socket.socketpair();errors=[]
        def peer():
            try:
                with b:
                    end=time.monotonic()+15
                    b.sendall(MODE+b'12345678');self.assertEqual(recv_exact(b,4,end),b'OKAY')
                    rounds,layers=struct.unpack('<II',recv_exact(b,8,end))
                    w=np.frombuffer(recv_exact(b,layers*WEIGHTS*4,end),'<f4').reshape(layers,WEIGHTS)
                    np.testing.assert_array_equal(w,self.model.w)
                    ref=Stack(w);b.sendall(struct.pack('<4sQ',b'SRD1',100))
                    for _ in range(rounds):
                        t,o=struct.unpack('<II',recv_exact(b,8,end));x=np.frombuffer(recv_exact(b,t*D*4,end),'<f4').reshape(t,D)
                        y=ref.apply(x,o)
                        if bad:y=y+100
                        b.sendall(HEADER.pack(b'SOP1',t*D,100,200,50)+y.astype('<f4').tobytes())
                        if bad:return
                        self.assertEqual(recv_exact(b,4,end),b'PASS')
                    b.sendall(b'DONE')
            except BaseException as e:errors.append(e)
        th=threading.Thread(target=peer);th.start()
        with a:
            if bad:
                with self.assertRaisesRegex(ValueError,'hidden state mismatch'):run(a,'12345678',self.model,self.model.tokenize('la bilancia'),10)
            else:
                report=run(a,'12345678',self.model,self.model.tokenize('la bilancia'),10)
                self.assertIn('PASS',report);self.assertIn('greedy tokens match 10/10',report);self.assertIn('Generated text:',report)
        th.join(16);self.assertFalse(th.is_alive());self.assertEqual(errors,[])
    def test_protocol(self):self.protocol()
    def test_reject_bad_output(self):self.protocol(True)

if __name__=='__main__':unittest.main()

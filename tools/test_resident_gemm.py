import array, socket, struct, threading, time, unittest
import resident_gemm as r
from lan_probe import recv_exact

class ResidentTests(unittest.TestCase):
    def test_weights(self):
        x,w=r.inputs(128); self.assertEqual(len(x),128**2)
        for i in range(128):self.assertAlmostEqual(sum(w[i*128:(i+1)*128]),1.0)
        self.assertTrue(all(v>=0 for v in w))
    def test_chain(self):
        x,w=r.inputs(128); out,_,_=r.reference(x,w,128,4)
        self.assertTrue(all(0<=v<=1.125 for v in out)); self.assertGreater(max(out),0.01)
    def test_remote(self):
        n,layers=128,4;x,w=r.inputs(n); ref,_,_=r.reference(x,w,n,layers)
        server,client=socket.socketpair();errors=[]
        def peer():
            try:
                with client:
                    end=time.monotonic()+5;client.sendall(b'CGR101234567')
                    self.assertEqual(recv_exact(client,4,end),b'OKAY')
                    self.assertEqual(struct.unpack('<II',recv_exact(client,8,end)),(n,layers))
                    self.assertEqual(recv_exact(client,4*n*n,end),x.tobytes())
                    self.assertEqual(recv_exact(client,4*n*n,end),w.tobytes())
                    client.sendall(r.HEADER.pack(b'RSL1',n,layers,100,200,75)+ref.tobytes())
                    self.assertEqual(recv_exact(client,4,end),b'PASS')
            except BaseException as e:errors.append(e)
        t=threading.Thread(target=peer);t.start()
        with server: wall,sub,total,gpu,err=r.job(server,'01234567',n,layers,x,w,ref,timeout=5)
        t.join(6);self.assertFalse(t.is_alive());self.assertFalse(errors);self.assertEqual(err,0);self.assertEqual(gpu,0.000075)
    def test_bad_mode(self):
        x,w=r.inputs(128);a,b=socket.socketpair()
        with a,b:
            b.sendall(b'CGM101234567')
            with self.assertRaises(PermissionError):r.job(a,'01234567',128,4,x,w,x,timeout=1)
            self.assertEqual(b.recv(4),b'BADM')
    def test_bounds(self):
        x,w=r.inputs(128);a,b=socket.socketpair()
        with a,b:
            with self.assertRaises(ValueError):r.job(a,'01234567',128,33,x,w,x,timeout=1)

if __name__=='__main__':unittest.main()

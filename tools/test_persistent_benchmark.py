import array,socket,struct,threading,time,unittest
import persistent_benchmark as p
from hybrid_benchmark import job_inputs,local_baseline
from lan_probe import recv_exact

class PersistentTests(unittest.TestCase):
    def test_multi_job_weight_once_and_hybrid(self):
        n=128;layers=4
        jobs,w=job_inputs(n,4)
        def engine(x):
            time.sleep(.005)
            return array.array('f',x)
        expected,base,samples=local_baseline(engine,jobs)
        a,b=socket.socketpair();errors=[]
        def peer():
            try:
                with b:
                    end=time.monotonic()+3
                    b.sendall(b'CGP112345678')
                    self.assertEqual(recv_exact(b,4,end),b'OKAY')
                    self.assertEqual(struct.unpack('<III',recv_exact(b,12,end)),(n,layers,2))
                    self.assertEqual(recv_exact(b,4*n*n,end),w.tobytes())
                    b.sendall(p.READY.pack(b'RDY1',200))
                    for i in range(2):
                        x=recv_exact(b,4*n*n,end)
                        self.assertEqual(x,jobs[i].tobytes())
                        b.sendall(p.RESULT.pack(b'PJB1',i,80,100,70)+x)
                    self.assertEqual(recv_exact(b,4,end),b'PASS')
            except BaseException as exc:errors.append(exc)
        t=threading.Thread(target=peer);t.start()
        with a:
            p.pair(a,'12345678')
            results,*stats=p.hybrid(engine,jobs,n,layers,a,2,[x.tobytes() for x in jobs[:2]],w.tobytes())
            text=p.report(n,layers,expected,results,base,samples,2,stats)
            self.assertIn('4/4, max abs error 0',text)
            self.assertIn('16.67% fewer',text)
            a.sendall(b'PASS')
        t.join(4);self.assertFalse(t.is_alive());self.assertFalse(errors)

    def test_wrong_job_index(self):
        n=128;data=bytes(4*n*n);a,b=socket.socketpair()
        def peer():
            with b:
                end=time.monotonic()+3
                recv_exact(b,12+len(data),end);b.sendall(p.READY.pack(b'RDY1',1))
                recv_exact(b,len(data),end);b.sendall(p.RESULT.pack(b'PJB1',1,1,2,1))
        t=threading.Thread(target=peer);t.start()
        with a:
            with self.assertRaises(ValueError):p.remote_session(a,n,4,[data],data)
        t.join(4);self.assertFalse(t.is_alive())

    def test_bad_pair(self):
        a,b=socket.socketpair()
        with a,b:
            b.sendall(b'CGT112345678')
            with self.assertRaises(PermissionError):p.pair(a,'12345678')
            self.assertEqual(b.recv(4),b'BADM')

    def test_bounds(self):
        a,b=socket.socketpair()
        with a,b:
            with self.assertRaises(ValueError):p.remote_session(a,128,4,[b'']*9,b'')

    def test_corrupt_output(self):
        with self.assertRaises(ValueError):
            p.report(128,4,[array.array('f',[0])],[array.array('f',[1])],1,[1,1,1],1,(1,0,1,.1,.1,[(.1,.1,.1,.1)]))

if __name__=='__main__':unittest.main()

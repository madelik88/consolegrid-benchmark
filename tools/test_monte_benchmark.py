import socket,struct,tempfile,threading,time,unittest
import monte_benchmark as m
from lan_probe import recv_exact

def mix(x):
    x &= 0xffffffff
    x = ((x^(x>>16))*0x7feb352d)&0xffffffff
    x = ((x^(x>>15))*0x846ca68b)&0xffffffff
    return x^(x>>16)

def reference(n,seed):
    return sum((mix(seed+2*i)&32767)**2+(mix(seed+2*i+1)&32767)**2<=1073741824 for i in range(n))

class MonteTests(unittest.TestCase):
    def test_native_matches_scalar_and_threads(self):
        with tempfile.TemporaryDirectory() as td:
            count=m.compile_native(td)
            for seed in (12345,0xffffffff):
                expected=reference(8192,seed)
                self.assertEqual(count(8192,seed,1),expected)
                self.assertEqual(count(8192,seed,8),expected)

    def test_thread_sample_mapping(self):
        samples=[j*128+lane for j in range(64) for lane in range(128)]
        self.assertEqual(samples,list(range(8192)))
        self.assertEqual(len({m.seed_at(0xffffffff,i) for i in range(8)}),8)

    def test_batch_and_hybrid(self):
        n=m.SAMPLES[0];seed=12345;jobs=3;rc=2
        # Simulated protocol peer only; native equivalence tested separately.
        def count(n,s,t):return (s%1000)+n//2
        expected,base,times=m.baseline(count,n,jobs,seed,1)
        a,b=socket.socketpair();errors=[]
        def peer():
            try:
                with b:
                    end=time.monotonic()+3
                    b.sendall(b'CGC112345678')
                    self.assertEqual(recv_exact(b,4,end),b'OKAY')
                    self.assertEqual(struct.unpack('<III',recv_exact(b,12,end)),(n,rc,seed))
                    b.sendall(m.HEADER.pack(b'MC01',n,rc,seed,100,200,90)+struct.pack('<II',*expected[:rc]))
                    self.assertEqual(recv_exact(b,4,end),b'PASS')
            except BaseException as exc:errors.append(exc)
        t=threading.Thread(target=peer);t.start()
        with a:
            m.pair(a,'12345678')
            results,*stats=m.hybrid(count,n,jobs,rc,seed,1,a)
            text=m.report(n,jobs,rc,1,expected,results,base,times,stats)
            self.assertIn('60 bytes',text);self.assertIn('3/3 match',text)
            a.sendall(b'PASS')
        t.join(4);self.assertFalse(t.is_alive());self.assertFalse(errors)

    def test_wrong_mode(self):
        a,b=socket.socketpair()
        with a,b:
            b.sendall(b'CGP112345678')
            with self.assertRaises(PermissionError):m.pair(a,'12345678')
            self.assertEqual(b.recv(4),b'BADM')

    def test_invalid_result(self):
        n=m.SAMPLES[0];a,b=socket.socketpair()
        def peer():
            with b:
                recv_exact(b,12,time.monotonic()+3)
                b.sendall(m.HEADER.pack(b'MC01',n,1,1,1,2,1)+struct.pack('<I',n+1))
        t=threading.Thread(target=peer);t.start()
        with a:
            with self.assertRaises(ValueError):m.remote_batch(a,n,1,1)
        t.join(4);self.assertFalse(t.is_alive())

    def test_reject_mismatch(self):
        with self.assertRaises(ValueError):
            m.report(1<<20,2,1,1,[1,2],[1,3],.1,[.1]*3,(.1,.1,.1,.05,.06,.04))
if __name__=='__main__':unittest.main()

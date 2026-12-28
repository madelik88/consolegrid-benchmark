import socket,struct,threading,time,unittest
import monte_session as s
import monte_benchmark as m
from lan_probe import recv_exact

class SessionTests(unittest.TestCase):
    def test_candidates_and_selection(self):
        self.assertEqual(s.candidates(8),[4,5,6,7,8])
        self.assertEqual(s.candidates(1),[1])
        self.assertEqual(s.choose({4:[.2,.3],6:[.1,.2]}),6)

    def test_session_protocol(self):
        n=m.SAMPLES[0];seed=12345;jobs=8;trials=3
        def count(n,k,t):return n//2+k%1000
        expected=m.local_jobs(count,n,jobs,seed,1)
        a,b=socket.socketpair();errors=[]
        def peer():
            try:
                with b:
                    end=time.monotonic()+5
                    b.sendall(b'CGC212345678')
                    self.assertEqual(recv_exact(b,4,end),b'OKAY')
                    rounds,=struct.unpack('<I',recv_exact(b,4,end))
                    self.assertEqual(rounds,14)
                    for i in range(rounds):
                        nn,rc,rs=struct.unpack('<III',recv_exact(b,12,end))
                        self.assertEqual((nn,rs),(n,seed))
                        b.sendall(m.HEADER.pack(b'MC01',nn,rc,rs,100,200,90)+struct.pack('<'+'I'*rc,*expected[:rc]))
                        self.assertEqual(recv_exact(b,4,end),b'PASS')
            except BaseException as e:errors.append(e)
        t=threading.Thread(target=peer);t.start()
        with a:
            s.pair(a,'12345678')
            r=s.run_session(a,count,n,jobs,seed,1,expected,trials)
            self.assertEqual(len(r[3]),trials)
            self.assertIn('112/112',s.summary(n,jobs,1,[.1]*7,[.1]*7,r,trials))
        t.join(6);self.assertFalse(t.is_alive());self.assertFalse(errors)

    def test_wrong_version(self):
        a,b=socket.socketpair()
        with a,b:
            b.sendall(b'CGC112345678')
            with self.assertRaises(PermissionError):s.pair(a,'12345678')
            self.assertEqual(b.recv(4),b'BADM')

if __name__=='__main__':unittest.main()

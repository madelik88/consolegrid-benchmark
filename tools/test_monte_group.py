import socket,struct,threading,time,unittest
import monte_group as g
import monte_benchmark as m
from lan_probe import recv_exact

class GroupTests(unittest.TestCase):
    def test_combine_order(self):
        self.assertEqual(g.combine([1,2,4,5],[3,6],3,2,2),[1,2,3,4,5,6])
        self.assertEqual(g.combine([1,2],[],1,1,2),[1,2])
        with self.assertRaises(ValueError):g.combine([1],[],1,1,2)

    def test_group_session(self):
        n=m.SAMPLES[0];seed=12345;jobs=8;batches=4;trials=3
        def count(n,k,t):return n//2+k%1000
        expected=g.local(count,n,jobs,seed,1,batches)
        a,b=socket.socketpair();errors=[]
        def peer():
            try:
                with b:
                    end=time.monotonic()+5
                    b.sendall(b'CGC312345678')
                    self.assertEqual(recv_exact(b,4,end),b'OKAY')
                    rounds,nb=struct.unpack('<II',recv_exact(b,8,end))
                    self.assertEqual((rounds,nb),(14,batches))
                    for i in range(rounds):
                        nn,rc,rs=struct.unpack('<III',recv_exact(b,12,end))
                        self.assertEqual((nn,rs),(n,seed))
                        values=expected[:rc]*batches
                        b.sendall(m.HEADER.pack(b'MC03',nn,rc,rs,100,200,90)+struct.pack('<'+'I'*len(values),*values))
                        self.assertEqual(recv_exact(b,4,end),b'PASS')
            except BaseException as e:errors.append(e)
        t=threading.Thread(target=peer);t.start()
        with a:
            g.pair(a,'12345678')
            r=g.run_session(a,count,n,jobs,seed,1,batches,expected,trials)
            self.assertEqual(len(r[3]),trials)
            self.assertIn('448/448',g.summary(n,jobs,1,batches,[.1]*7,[.1]*7,r,trials))
        t.join(6);self.assertFalse(t.is_alive());self.assertFalse(errors)

    def test_wrong_version(self):
        a,b=socket.socketpair()
        with a,b:
            b.sendall(b'CGC212345678')
            with self.assertRaises(PermissionError):g.pair(a,'12345678')
            self.assertEqual(b.recv(4),b'BADM')

if __name__=='__main__':unittest.main()

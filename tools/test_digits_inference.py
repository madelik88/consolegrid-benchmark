import socket,struct,threading,time,unittest
import numpy as np
import digits_inference as d
from lan_probe import recv_exact

class DigitsTests(unittest.TestCase):
    def test_trained_model(self):
        w,x,y=d.load_model()
        logits=d.model(w)(x)
        self.assertEqual(logits.shape,(360,10))
        self.assertGreaterEqual(int((logits.argmax(axis=1)==y).sum()),340)
        # Match shader indexing against independent scalar computation.
        def scalar(v,k,n,w,b,relu):
            out=[float(b[i])+sum(float(v[j])*float(w[i*k+j]) for j in range(k)) for i in range(n)]
            return [max(0.,q) for q in out] if relu else out
        h=scalar(x[0],64,512,w[:32768],w[32768:33280],True)
        h=scalar(h,512,512,w[33280:295424],w[295424:295936],True)
        out=np.array([scalar(h,512,10,w[295936:301056],w[301056:],False)],dtype=np.float32)
        d.verify(out,logits[:1])

    def test_invalid_result(self):
        x=np.ones((1,10),dtype=np.float32)
        with self.assertRaises(ValueError):d.verify(x*2,x)

    def test_class_mismatch(self):
        with self.assertRaises(ValueError):
            d.verify_predictions(np.array([1,2]),np.array([2,1]))

    def test_kernel_without_timestamps(self):
        full={0:[(.01,.01,.01,.01,0,0)],1:[(.02,.02,.02,.02,0,0)]}
        self.assertEqual(d.choose_kernel(full),(0,False))

    def test_blocked_index_coverage(self):
        # Each of 64 lanes produces 4x4 distinct elements of a 32x32 tile.
        coords=[(y+8*r,x+8*c) for y in range(8) for x in range(8)
                for r in range(4) for c in range(4)]
        self.assertEqual(set(coords),{(r,c) for r in range(32) for c in range(32)})
        self.assertEqual(len(coords),1024)
        loads=[(idx//16,idx%16) for tid in range(64) for idx in (tid+j*64 for j in range(8))]
        self.assertEqual(set(loads),{(r,k) for r in range(32) for k in range(16)})
        self.assertEqual(len(loads),512)

    def test_session(self):
        w,x,y=d.load_model();x=x[:8];infer=d.model(w);expected=infer(x)
        a,b=socket.socketpair();errors=[]
        def peer():
            try:
                with b:
                    end=time.monotonic()+5
                    b.sendall(b'CGI312345678')
                    self.assertEqual(recv_exact(b,4,end),b'OKAY')
                    rows,rounds=struct.unpack('<II',recv_exact(b,8,end))
                    self.assertEqual((rows,rounds),(8,19))
                    self.assertEqual(recv_exact(b,d.WEIGHTS*4,end),w.tobytes())
                    self.assertEqual(recv_exact(b,rows*64*4,end),x.tobytes())
                    b.sendall(struct.pack('<4sQ',b'IRD1',100))
                    for _ in range(rounds):
                        first,n,flags=struct.unpack('<III',recv_exact(b,12,end))
                        self.assertEqual(first,0)
                        self.assertIn(flags,range(4))
                        v=expected[first:first+n]
                        compact=flags&2
                        data=v.argmax(axis=1).astype('u1').tobytes() if compact else v.astype('<f4').tobytes()
                        b.sendall(d.HEADER.pack(b'CLS3' if compact else b'INF3',first,n,100,200,90-10*(flags&1))+data)
                        self.assertEqual(recv_exact(b,4,end),b'PASS')
            except BaseException as e:errors.append(e)
        t=threading.Thread(target=peer);t.start()
        with a:
            d.pair(a,'12345678')
            result=d.session(a,w,x,infer,expected,3)
            self.assertEqual(len(result[7]),3)
            self.assertEqual(result[3],1)
            self.assertTrue(result[4])
            self.assertEqual(len(result[5]),4)
        t.join(6);self.assertFalse(t.is_alive());self.assertFalse(errors)

if __name__=='__main__':unittest.main()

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
        h=scalar(x[0],64,1024,w[:65536],w[65536:66560],True)
        h=scalar(h,1024,1024,w[66560:1115136],w[1115136:1116160],True)
        out=np.array([scalar(h,1024,10,w[1116160:1126400],w[1126400:],False)],dtype=np.float32)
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

    def test_packed_int8_layout(self):
        w,x,y=d.load_model()
        q,ref=d.quantize_hidden(w)
        self.assertEqual(q.size,282624)
        # Reconstruct independently from exact GPU byte/word offsets.
        for start,k,scale,bias,ref_start in ((0,64,16384,17408,0),(18432,1024,280576,281600,66560)):
            words=q[start:scale]
            signed=words.view(np.int8).reshape(1024,k)
            scales=q[scale:bias].view('<f4')
            biases=q[bias:bias+1024].view('<f4')
            self.assertTrue((scales>0).all())
            np.testing.assert_array_equal((signed.astype('f4')*scales[:,None]).ravel(),ref[ref_start:ref_start+1024*k])
            np.testing.assert_array_equal(biases,w[ref_start+1024*k:ref_start+1024*k+1024])
            # Decode the HLSL unpack expression for a sample including negatives.
            for pos in (0,1,2,3,1024*k-1):
                u=(int(words[pos//4])>>((pos&3)*8))&255
                self.assertEqual(u-(256 if u>=128 else 0),int(signed.ravel()[pos]))
        np.testing.assert_array_equal(ref[1116160:],w[1116160:])
        f=d.model(w)(x);g=d.model(ref)(x)
        self.assertGreaterEqual(int((g.argmax(1)==y).sum()),340)
        self.assertGreaterEqual(int((f.argmax(1)==g.argmax(1)).sum()),350)

    def test_quantization_gate(self):
        full={0:[(.02,.02,.02,.02,.02,0)],1:[(.01,.01,.01,.01,.01,0)]}
        self.assertEqual(d.choose_kernel(full,False),(0,True))

    def test_generic_dense_reference(self):
        # 2->2->1, identity hidden transform and sum projection
        w=np.array([1,0,0,1,0,0,1,1,0],dtype='f4')
        x=np.array([[-1,3],[2,4]],dtype='f4')
        np.testing.assert_array_equal(d.model(w,(2,2,1))(x),[[3],[6]])

    def test_session(self):
        w,x,y=d.load_model();x=x[:8];infer=d.model(w);expected=infer(x)
        q,qref=d.quantize_hidden(w);qe=d.model(qref)(x)
        a,b=socket.socketpair();errors=[]
        def peer():
            try:
                with b:
                    end=time.monotonic()+5
                    b.sendall(b'CGI512345678')
                    self.assertEqual(recv_exact(b,4,end),b'OKAY')
                    rows,rounds,initial=struct.unpack('<III',recv_exact(b,12,end))
                    self.assertEqual((rows,rounds),(8,27))
                    self.assertEqual(recv_exact(b,d.WEIGHTS*4,end),w.tobytes())
                    self.assertEqual(recv_exact(b,d.QWORDS*4,end),q.tobytes())
                    self.assertEqual(recv_exact(b,rows*64*4,end),x.tobytes())
                    b.sendall(struct.pack('<4sQ',b'IRD1',100))
                    for _ in range(rounds):
                        first,n,flags=struct.unpack('<III',recv_exact(b,12,end))
                        self.assertEqual(first,0)
                        self.assertIn(flags,range(4))
                        v=(qe if flags&1 else expected)[first:first+n]
                        compact=flags&2
                        data=v.argmax(axis=1).astype('u1').tobytes() if compact else v.astype('<f4').tobytes()
                        b.sendall(d.HEADER.pack(b'CLS5' if compact else b'INF5',first,n,100,200,90-10*(flags&1))+data)
                        self.assertEqual(recv_exact(b,4,end),b'PASS')
            except BaseException as e:errors.append(e)
        t=threading.Thread(target=peer);t.start()
        with a:
            d.pair(a,'12345678')
            result=d.session(a,w,q,x,infer,expected,qe,3)
            self.assertEqual(len(result[7]),3)
            self.assertEqual(result[3],int(np.array_equal(qe.argmax(1),expected.argmax(1))))
            self.assertTrue(result[4])
            self.assertEqual(len(result[5]),8)
        t.join(6);self.assertFalse(t.is_alive());self.assertFalse(errors)

if __name__=='__main__':unittest.main()

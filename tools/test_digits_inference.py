import socket,struct,threading,time,unittest
import numpy as np
import digits_inference as d
from lan_probe import recv_exact

class DigitsTests(unittest.TestCase):
    def test_trained_model(self):
        w,x,y=d.load_model()
        logits=d.model(w)(x)
        self.assertEqual(logits.shape,(360,10))
        self.assertEqual(int((logits.argmax(axis=1)==y).sum()),344)
        # Match shader indexing against independent scalar computation.
        h=[max(0.,float(w[4096+i])+sum(float(x[0,j])*float(w[64*i+j]) for j in range(64))) for i in range(64)]
        out=np.array([[float(w[4800+i])+sum(h[j]*float(w[4160+64*i+j]) for j in range(64)) for i in range(10)]],dtype=np.float32)
        d.verify(out,logits[:1])

    def test_invalid_result(self):
        x=np.ones((1,10),dtype=np.float32)
        with self.assertRaises(ValueError):d.verify(x*2,x)

    def test_session(self):
        w,x,y=d.load_model();x=x[:8];infer=d.model(w);expected=infer(x)
        a,b=socket.socketpair();errors=[]
        def peer():
            try:
                with b:
                    end=time.monotonic()+5
                    b.sendall(b'CGI112345678')
                    self.assertEqual(recv_exact(b,4,end),b'OKAY')
                    rows,rounds=struct.unpack('<II',recv_exact(b,8,end))
                    self.assertEqual((rows,rounds),(8,8))
                    self.assertEqual(recv_exact(b,4810*4,end),w.tobytes())
                    self.assertEqual(recv_exact(b,rows*64*4,end),x.tobytes())
                    b.sendall(struct.pack('<4sQ',b'IRD1',100))
                    for _ in range(rounds):
                        first,n=struct.unpack('<II',recv_exact(b,8,end))
                        self.assertEqual(first,0)
                        b.sendall(d.HEADER.pack(b'INF1',first,n,100,200,90)+expected[first:first+n].astype('<f4').tobytes())
                        self.assertEqual(recv_exact(b,4,end),b'PASS')
            except BaseException as e:errors.append(e)
        t=threading.Thread(target=peer);t.start()
        with a:
            d.pair(a,'12345678')
            result=d.session(a,w,x,infer,expected,6,3)
            self.assertEqual(len(result[2]['hybrid']),3)
        t.join(6);self.assertFalse(t.is_alive());self.assertFalse(errors)

if __name__=='__main__':unittest.main()

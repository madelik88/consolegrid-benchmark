import socket,struct,threading,time,unittest
import numpy as np
import consolegrid as c
import digits_inference as d
from lan_probe import recv_exact
from stream_benchmark import batches

class StreamingTests(unittest.TestCase):
    def test_exact_encoding(self):
        x=np.tile(np.arange(64,dtype='f4')%17/16,(2,1))
        data,flag=c.encode(x);self.assertEqual(flag,8)
        np.testing.assert_array_equal(np.frombuffer(data,'u1').reshape(x.shape).astype('f4')/16,x)
        x[0,0]=.123
        data,flag=c.encode(x);self.assertEqual(flag,0)
        np.testing.assert_array_equal(np.frombuffer(data,'<f4').reshape(x.shape),x)
    def test_inputs(self):
        for x in (np.zeros((2,63)),np.empty((0,64)),np.full((1,64),float('nan')),np.full((1,64),1.1)):
            with self.assertRaises(ValueError):c.inputs(x)
    def test_fresh_batches(self):
        _,x,_=d.load_model();a,b=list(batches(x,8,2))
        self.assertFalse(np.array_equal(a,b))
        self.assertEqual(c.encode(a)[1],8)
    def test_stream_and_close(self):
        w,x,y=d.load_model();x=x[:8];q,qref=d.quantize_hidden(w)
        a,b=socket.socketpair();errors=[]
        def peer():
            try:
                with b:
                    end=time.monotonic()+10
                    self.assertEqual(struct.unpack('<III',recv_exact(b,12,end)),(8,4,0))
                    self.assertEqual(recv_exact(b,d.WEIGHTS*4,end),w.tobytes())
                    self.assertEqual(recv_exact(b,d.QWORDS*4,end),q.tobytes())
                    b.sendall(struct.pack('<4sQ',b'IRD1',100))
                    for count in range(2):
                        f,n,flags=struct.unpack('<III',recv_exact(b,12,end))
                        self.assertEqual(f,0)
                        self.assertEqual((n,flags),[(4,14),(8,5)][count])
                        if flags&8:v=np.frombuffer(recv_exact(b,n*64,end),'u1').reshape(n,64).astype('f4')/16
                        else:v=np.frombuffer(recv_exact(b,n*64*4,end),'<f4').reshape(n,64)
                        expected=d.model(qref if flags&1 else w)(v)
                        if flags&2:out=expected.argmax(1).astype('u1').tobytes()
                        else:out=expected.astype('<f4').tobytes()
                        b.sendall(d.HEADER.pack(b'CLS5' if flags&2 else b'INF5',f,n,100,200,90)+out)
                        self.assertEqual(recv_exact(b,4,end),b'PASS')
                    self.assertEqual(recv_exact(b,12,end),bytes(12));b.sendall(b'DONE')
            except BaseException as e:errors.append(e)
        t=threading.Thread(target=peer);t.start()
        with a:
            engine=c.InferenceSession(a,w,8,4)
            classes,metrics=engine.predict(x,50)
            np.testing.assert_array_equal(classes,d.model(w)(x).argmax(1))
            self.assertEqual(metrics['application_bytes'],12+4*64+36+4)
            x=x.copy();x[0,0]=.123
            logits,m=engine.predict(x,100,False,1)
            d.verify(logits,d.model(qref)(x))
            local,m=engine.predict(x,0,False,0)
            d.verify(local,d.model(w)(x));self.assertEqual(m['remote_rows'],0)
            engine.close()
        t.join(11);self.assertFalse(t.is_alive());self.assertFalse(errors)
    def test_request_limit(self):
        with self.assertRaises(ValueError):c.InferenceSession(None,np.zeros(d.WEIGHTS,'f4'),requests=65)

if __name__=='__main__':unittest.main()

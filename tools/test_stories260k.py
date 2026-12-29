import socket,struct,tempfile,threading,time,unittest
from pathlib import Path
import numpy as np
from stories260k import *
from transformer_reference import rms_norm

def fixture(path,shared=True):
    rng=np.random.default_rng(20)
    def rand(shape):return rng.normal(0,.05,shape).astype('<f4')
    fields=[rand((VOCAB,D))]
    for j,shape in enumerate(SHAPES):
        fields.append(np.ones(shape,'<f4') if j in (0,5) else rand(shape))
    fields += [np.ones(D,'<f4'),np.zeros((TRAIN_CTX,HD//2),'<f4'),np.zeros((TRAIN_CTX,HD//2),'<f4')]
    if not shared:fields.append(rand((VOCAB,D)))
    path.write_bytes(struct.pack('<7i',D,FF,L,H,KVH,VOCAB if shared else -VOCAB,TRAIN_CTX)+b''.join(a.tobytes() for a in fields))
    return fields

class StoriesTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.path=Path(self.tmp.name)/'fixture.bin';self.fields=fixture(self.path);self.m=Model(self.path)
    def tearDown(self):self.tmp.cleanup()
    def test_packing(self):
        m=self.m;self.assertEqual(m.w.shape,(5,45440));self.assertEqual(m.params,260032)
        np.testing.assert_array_equal(m.w[0,64:4160],self.fields[2][0].T.ravel())
        np.testing.assert_array_equal(m.w[0,4160:6208],self.fields[3][0].T.ravel())
        np.testing.assert_array_equal(m.w[0,34432:],self.fields[8][0].T.ravel())
        self.assertIs(m.emb,m.head)
        fixture(self.path,False);self.assertEqual(Model(self.path).params,292800)
    def test_bad_checkpoint(self):
        raw=self.path.read_bytes();self.path.write_bytes(raw[:-4])
        with self.assertRaises(ValueError):Model(self.path)
        self.path.write_bytes(struct.pack('<i',128)+raw[4:])
        with self.assertRaises(ValueError):Model(self.path)
    def test_attention(self):
        q=np.zeros((1,H,HD),'f4');k=np.zeros((1,KVH,HD),'f4');v=np.arange(KVD,dtype='f4').reshape(1,KVH,HD)
        np.testing.assert_array_equal(attention(q,k,v,0),np.repeat(v,2,axis=1).reshape(1,D))
        y=adjacent_rope(np.ones((2,H,HD),'f4'),[0,1])
        np.testing.assert_allclose(y[0],1);np.testing.assert_allclose(y[1,0,:2],[np.cos(1)-np.sin(1),np.cos(1)+np.sin(1)],atol=1e-6)
    def test_cache(self):
        x=self.m.emb[np.arange(128)%VOCAB];r=Cache(self.m)
        y=np.concatenate([r.apply(x[:31],0),r.apply(x[31:32],31),r.apply(x[32:],32)])
        np.testing.assert_allclose(y,Cache(self.m).apply(x,0),atol=1e-5,rtol=1e-4)
        self.assertTrue(all(k.shape==(128,4,8) for k in r.k))
        np.testing.assert_allclose(r.apply(x[:1],0),Cache(self.m).apply(x[:1],0))
        with self.assertRaises(ValueError):r.apply(x[:1],2)
    def protocol(self,bad=False):
        a,b=socket.socketpair();errors=[]
        def peer():
            try:
                with b:
                    end=time.monotonic()+15;b.sendall(MODE+b'12345678');self.assertEqual(recv_exact(b,4,end),b'OKAY')
                    rounds,layers=struct.unpack('<II',recv_exact(b,8,end));self.assertEqual(layers,L)
                    w=np.frombuffer(recv_exact(b,L*WEIGHTS*4,end),'<f4').reshape(L,WEIGHTS)
                    np.testing.assert_array_equal(w,self.m.w)
                    cache=Cache(self.m);b.sendall(struct.pack('<4sQ',b'LRD1',50))
                    for _ in range(rounds):
                        t,o=struct.unpack('<II',recv_exact(b,8,end));x=np.frombuffer(recv_exact(b,t*D*4,end),'<f4').reshape(t,D)
                        y=cache.apply(x,o)
                        if bad:y+=10
                        b.sendall(HEADER.pack(b'LOP1',t*D,100,200,50)+y.astype('<f4').tobytes())
                        if bad:return
                        self.assertEqual(recv_exact(b,4,end),b'PASS')
                    b.sendall(b'DONE')
            except BaseException as e:errors.append(e)
        th=threading.Thread(target=peer);th.start()
        with a:
            if bad:
                with self.assertRaisesRegex(ValueError,'validation mismatch'):remote(a,'12345678',self.m,[1,7,10],8)
            else:
                out,report=remote(a,'12345678',self.m,[1,7,10],8);self.assertEqual(len(out),8);self.assertIn('greedy match 8/8',' '.join(report))
        th.join(16);self.assertFalse(th.is_alive());self.assertEqual(errors,[])
    def test_protocol(self):self.protocol()
    def test_corruption(self):self.protocol(True)

if __name__=='__main__':unittest.main()

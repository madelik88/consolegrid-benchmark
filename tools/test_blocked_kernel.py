import array, socket, struct, threading, time, unittest
import resident_gemm as r
from lan_probe import recv_exact

class BlockedKernelTests(unittest.TestCase):
    def test_group_coverage(self):
        lanes=[(x,y) for y in range(8) for x in range(8)]
        loads=[(y*8+x)+j*64 for x,y in lanes for j in range(8)]
        self.assertEqual(sorted(loads),list(range(512)))
        cells=[(y+a*8,x+b*8) for x,y in lanes for a in range(4) for b in range(4)]
        self.assertEqual(sorted(cells),[(y,x) for y in range(32) for x in range(32)])

    def test_simulated_blocked_math(self):
        # Mirrors lane/output mapping and K accumulation; Python is not a GPU.
        n=35
        a=[(i*7%13-6)/8 for i in range(n*n)]
        b=[(i*11%17-8)/8 for i in range(n*n)]
        out=[None]*(n*n)
        for gy in range((n+31)//32):
            for gx in range((n+31)//32):
                for y in range(8):
                    for x in range(8):
                        for ri in range(4):
                            row=gy*32+y+ri*8
                            for ci in range(4):
                                col=gx*32+x+ci*8
                                if row>=n or col>=n: continue
                                acc=0.0
                                for tile in range(0,n,16):
                                    for k in range(tile,min(n,tile+16)):
                                        acc+=a[row*n+k]*b[k*n+col]
                                self.assertIsNone(out[row*n+col])
                                out[row*n+col]=max(acc,0.0)
        ref=[max(sum(a[i*n+k]*b[k*n+j] for k in range(n)),0.0)
             for i in range(n) for j in range(n)]
        self.assertEqual(out,ref)

    def test_blocked_protocol(self):
        n=128;layers=4
        x,w=r.inputs(n)
        ref=array.array('f',[0.25])*(n*n)
        a,b=socket.socketpair();errors=[]
        def peer():
            try:
                with b:
                    end=time.monotonic()+5;b.sendall(b'CGT101234567')
                    self.assertEqual(recv_exact(b,4,end),b'OKAY')
                    self.assertEqual(struct.unpack('<II',recv_exact(b,8,end)),(n,layers))
                    self.assertEqual(recv_exact(b,4*n*n,end),x.tobytes())
                    self.assertEqual(recv_exact(b,4*n*n,end),w.tobytes())
                    b.sendall(r.HEADER.pack(b'RSL1',n,layers,100,200,75)+ref.tobytes())
                    self.assertEqual(recv_exact(b,4,end),b'PASS')
            except BaseException as exc: errors.append(exc)
        t=threading.Thread(target=peer);t.start()
        with a: result=r.job(a,'01234567',n,layers,x,w,ref,timeout=5,kernel='blocked')
        t.join(6);self.assertFalse(t.is_alive());self.assertFalse(errors);self.assertEqual(result[-1],0)

    def test_wrong_button(self):
        n=128;x,w=r.inputs(n);a,b=socket.socketpair()
        with a,b:
            b.sendall(b'CGR101234567')
            with self.assertRaises(PermissionError):r.job(a,'01234567',n,4,x,w,x,timeout=1,kernel='blocked')
            self.assertEqual(b.recv(4),b'BADM')

if __name__=='__main__':unittest.main()

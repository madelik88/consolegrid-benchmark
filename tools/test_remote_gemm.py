import array, socket, struct, threading, time, unittest
import remote_gemm as r
from lan_probe import recv_exact

class RemoteTests(unittest.TestCase):
    def test_roundtrip(self):
        n=128; a,b=r.matrices(n); ref,_,_=r.local_reference(a,b,n)
        server,client=socket.socketpair(); errors=[]
        def peer():
            try:
                with client:
                    client.settimeout(5); end=time.monotonic()+5
                    client.sendall(b'CGM101234567')
                    self.assertEqual(recv_exact(client,4,end),b'OKAY')
                    self.assertEqual(struct.unpack('<I',recv_exact(client,4,end))[0],n)
                    self.assertEqual(recv_exact(client,n*n*4,end),a.tobytes())
                    self.assertEqual(recv_exact(client,n*n*4,end),b.tobytes())
                    client.sendall(r.HEADER.pack(b'RES1',n,100,200)+ref.tobytes())
                    self.assertEqual(recv_exact(client,4,end),b'PASS')
            except BaseException as e: errors.append(e)
        t=threading.Thread(target=peer); t.start()
        with server: wall,dispatch,total,err=r.job(server,'01234567',n,a,b,ref,timeout=5)
        t.join(6); self.assertFalse(t.is_alive()); self.assertFalse(errors); self.assertEqual(err,0); self.assertEqual(dispatch,0.0001); self.assertGreater(wall,0)
    def test_bad_output(self):
        with self.assertRaises(ValueError): r.verify(array.array('f',[2.0]),array.array('f',[1.0]))
        with self.assertRaises(ValueError): r.verify(array.array('f',[float('nan')]),array.array('f',[0.0]))
    def test_shape(self):
        with self.assertRaises(ValueError): r.matrices(2048)
    def test_pairing(self):
        a,b=r.matrices(128); server,client=socket.socketpair()
        with server,client:
            client.sendall(b'CGM199999999')
            with self.assertRaisesRegex(PermissionError,'code incorrect'): r.job(server,'01234567',128,a,b,a,timeout=1)
            self.assertEqual(client.recv(4),b'BADC')
    def test_wrong_mode(self):
        a,b=r.matrices(128); server,client=socket.socketpair()
        with server,client:
            client.sendall(b'CGN101234567')
            with self.assertRaisesRegex(PermissionError,'expected remote GEMM mode'): r.job(server,'01234567',128,a,b,a,timeout=1)
            self.assertEqual(client.recv(4),b'BADM')

if __name__=='__main__': unittest.main()

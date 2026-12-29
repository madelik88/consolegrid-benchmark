import os
import socket
import tempfile
import threading
import time
import unittest
from pathlib import Path
from lan_probe import recv_exact
from paired_lan import authenticate,configure,load_profile,proof

class PairingTests(unittest.TestCase):
    def exchange(self,profile,client,mode=b'CGF1',failure=False):
        a,b=socket.socketpair();errors=[]
        def server():
            try:
                with a:authenticate(a,profile,mode,time.monotonic()+3)
            except BaseException as e:errors.append(e)
        worker=threading.Thread(target=server);worker.start()
        try:
            with b:client(b,time.monotonic()+3)
        finally:worker.join(4)
        self.assertFalse(worker.is_alive())
        if failure:self.assertTrue(errors)
        else:self.assertEqual(errors,[])
    def test_enrollment_then_cross_mode_automatic(self):
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/'credentials'/'pair.json'
            host,profile=configure('192.168.0.79',path=path)
            def enroll(b,end):
                b.sendall(b'CGF1'+profile.code.encode())
                self.assertEqual(recv_exact(b,4,end),b'KEY2')
                self.key=recv_exact(b,32,end)
                b.sendall(b'SAV2')
                self.assertEqual(recv_exact(b,4,end),b'OKAY')
            self.exchange(profile,enroll)
            self.assertEqual(load_profile(path),(host,self.key))
            self.assertEqual(path.stat().st_mode&0o777,0o600)
            host,profile=configure(path=path)
            self.assertIsNone(profile.code)
            def reconnect(b,end):
                mode=b'CGI5';b.sendall(mode+b'AUTO0001')
                self.assertEqual(recv_exact(b,4,end),b'CHL2')
                m=recv_exact(b,32,end);x=os.urandom(32);b.sendall(x)
                self.assertEqual(recv_exact(b,32,end),proof(self.key,mode,x,m,b'M'))
                b.sendall(proof(self.key,mode,x,m,b'X'))
                self.assertEqual(recv_exact(b,4,end),b'OKAY')
            self.exchange(profile,reconnect,b'CGI5')
            self.assertIsNotNone(configure(path=path,repair=True)[1].code)
            self.assertIsNotNone(configure('192.168.0.80',path=path)[1].code)
    def test_wrong_code_does_not_save(self):
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/'creds'/'pair.json'
            _,p=configure('192.168.0.79',path=path)
            def bad(b,end):
                b.sendall(b'CGF1xxxxxxxx')
                self.assertEqual(recv_exact(b,4,end),b'BADC')
            self.exchange(p,bad,failure=True);self.assertFalse(path.exists())
    def test_replay_and_wrong_mode(self):
        from paired_lan import Pairing
        key=b'k'*32;p=Pairing('192.168.0.79',key)
        def replay(b,end):
            b.sendall(b'CGF1AUTO0001');self.assertEqual(recv_exact(b,4,end),b'CHL2')
            m=recv_exact(b,32,end);x=b'x'*32;b.sendall(x)
            recv_exact(b,32,end)
            b.sendall(proof(key,b'CGF1',x,bytes(32),b'X'))
            self.assertEqual(recv_exact(b,4,end),b'BADC')
        self.exchange(p,replay,failure=True)
        def wrong(b,end):
            b.sendall(b'CGI5AUTO0001');self.assertEqual(recv_exact(b,4,end),b'BADM')
        self.exchange(p,wrong,failure=True)
    def test_no_profile_requires_bind(self):
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ValueError):configure(path=Path(tmp)/'missing')
if __name__=='__main__':unittest.main()

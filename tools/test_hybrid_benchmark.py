import array
import socket
import struct
import threading
import time
import unittest

from hybrid_benchmark import hybrid, job_inputs, local_baseline, pair, report, remote_chain
from lan_probe import recv_exact, send_exact
from resident_gemm import HEADER

class HybridTests(unittest.TestCase):
    def test_inputs_distinct(self):
        jobs,w=job_inputs(128,3)
        self.assertEqual(len(w),128**2)
        self.assertNotEqual(jobs[0],jobs[1])
        self.assertNotEqual(jobs[1],jobs[2])

    def test_bad_count(self):
        with self.assertRaises(ValueError):
            job_inputs(128,33)

    def test_pair_rejects_wrong_code(self):
        a,b=socket.socketpair()
        with a,b:
            b.sendall(b'CGR100000000')
            with self.assertRaises(PermissionError):
                pair(a,'12345678')
            self.assertEqual(b.recv(4),b'BADC')

    def test_hybrid_independent_jobs(self):
        n,layers=128,4
        jobs,w=job_inputs(n,3)
        # Simulated identity peer only tests scheduling and wire protocol.
        # It is deliberately not a D3D12 numerical implementation.
        local_started=threading.Event()
        errors=[]
        def engine(x):
            local_started.set()
            time.sleep(.025)
            return array.array('f',x)
        expected,base,samples=local_baseline(engine,jobs)
        local_started.clear()
        a,b=socket.socketpair()
        with a,b:
            def peer():
                try:
                    deadline=time.monotonic()+3
                    send_exact(b,b'CGR112345678',deadline)
                    self.assertEqual(recv_exact(b,4,deadline),b'OKAY')
                    self.assertEqual(struct.unpack('<II',recv_exact(b,8,deadline)),(n,layers))
                    x=recv_exact(b,4*n*n,deadline)
                    self.assertEqual(recv_exact(b,4*n*n,deadline),w.tobytes())
                    self.assertTrue(local_started.wait(1))
                    time.sleep(.025)
                    send_exact(b,HEADER.pack(b'RSL1',n,layers,100,200,90),deadline)
                    send_exact(b,x,deadline)
                    self.assertEqual(recv_exact(b,4,deadline),b'PASS')
                except BaseException as e: errors.append(e)
            t=threading.Thread(target=peer);t.start()
            try:
                pair(a,'12345678')
                results,*metrics=hybrid(engine,jobs,a,n,layers,jobs[0].tobytes(),w.tobytes())
                self.assertGreater(metrics[3],0)
                text=report(n,layers,expected,results,base,samples,metrics)
                self.assertIn('3/3 jobs',text)
                self.assertIn('max abs error 0',text)
                a.sendall(b'PASS')
            finally:
                t.join(4)
            self.assertFalse(t.is_alive())
            self.assertFalse(errors,errors)

    def test_reject_bad_output(self):
        expected=[array.array('f',[0]),array.array('f',[1])]
        actual=[array.array('f',[3]),expected[1]]
        with self.assertRaises(ValueError):
            report(128,4,expected,actual,1,[1,1,1],(1,1,1,1,.1,.1))

    def test_reject_bad_result_header(self):
        n=128
        data=bytes(4*n*n)
        a,b=socket.socketpair()
        with a,b:
            def peer():
                end=time.monotonic()+3
                recv_exact(b,8+len(data)*2,end)
                send_exact(b,HEADER.pack(b'BAD!',n,4,1,2,1),end)
            t=threading.Thread(target=peer);t.start()
            try:
                with self.assertRaises(ValueError):
                    remote_chain(a,n,4,data,data)
            finally: t.join(4)

if __name__=='__main__':
    unittest.main()

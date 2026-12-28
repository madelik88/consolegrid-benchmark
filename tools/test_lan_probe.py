import socket
import threading
import unittest
import lan_probe as p


class ProbeTests(unittest.TestCase):
    def run_session(self, code, expect_ok):
        client, server = socket.socketpair()
        errors = []
        def serve():
            with server:
                try:
                    p.session(server, '01234567', timeout=5)
                except Exception as exc:
                    errors.append(exc)
        t = threading.Thread(target=serve)
        t.start()
        with client:
            client.settimeout(5)
            client.sendall(b'CGN1' + code)
            if expect_ok:
                self.assertEqual(p.recv_exact(client, 4, p.time.monotonic()+5), b'OKAY')
                for n in p.SIZES:
                    data = p.payload(n)
                    client.sendall(data)
                    self.assertEqual(p.recv_exact(client, n, p.time.monotonic()+5), data)
            else:
                self.assertEqual(client.recv(4), b'')
        t.join(6)
        self.assertFalse(t.is_alive())
        if expect_ok:
            self.assertFalse(errors)
        else:
            self.assertIsInstance(errors[0], PermissionError)
    def test_roundtrip(self):
        self.run_session(b'01234567', True)
    def test_wrong_code(self):
        self.run_session(b'99999999', False)
    def test_address(self):
        self.assertEqual(p.private_ipv4('192.168.1.20'), '192.168.1.20')
        for addr in ('8.8.8.8', '0.0.0.0', '127.0.0.1', '172.32.0.1'):
            with self.assertRaises(ValueError):
                p.private_ipv4(addr)
    def test_eof(self):
        a, b = socket.socketpair()
        with a, b:
            b.close()
            with self.assertRaises(ConnectionError):
                p.recv_exact(a, 4, p.time.monotonic()+1)


if __name__ == '__main__':
    unittest.main()

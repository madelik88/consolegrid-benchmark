#!/usr/bin/env python3
"""ConsoleGrid LAN probe: one bounded, authenticated synthetic echo session."""
import argparse
import hmac
import ipaddress
import secrets
import socket
import time

PORT = 38421
SMALL = 64
BLOCK = 1024 * 1024
SIZES = (SMALL,) * 10 + (BLOCK,) * 3
PRIVATE = tuple(ipaddress.ip_network(x) for x in ('10.0.0.0/8', '172.16.0.0/12', '192.168.0.0/16'))


def private_ipv4(value):
    addr = ipaddress.IPv4Address(value)
    if not any(addr in net for net in PRIVATE):
        raise ValueError('Specify a private IPv4 address on your own trusted LAN.')
    return str(addr)


def payload(size):
    return (bytes(range(256)) * ((size + 255) // 256))[:size]


def remaining(conn, end):
    left = end - time.monotonic()
    if left <= 0:
        raise TimeoutError('Session deadline exceeded')
    conn.settimeout(left)


def recv_exact(conn, size, end):
    data = bytearray()
    while len(data) < size:
        remaining(conn, end)
        part = conn.recv(min(size - len(data), 65536))
        if not part:
            raise ConnectionError('Peer disconnected')
        data.extend(part)
    return bytes(data)


def send_exact(conn, data, end):
    remaining(conn, end)
    conn.sendall(data)


def session(conn, code, timeout=30):
    end = time.monotonic() + timeout
    expected = b'CGN1' + code.encode('ascii')
    if not hmac.compare_digest(recv_exact(conn, len(expected), end), expected):
        raise PermissionError('Pairing rejected')
    send_exact(conn, b'OKAY', end)
    for size in SIZES:
        data = recv_exact(conn, size, end)
        if data != payload(size):
            raise ValueError('Unexpected synthetic payload')
        send_exact(conn, data, end)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bind', required=True, help='Mac private IPv4 address (Wi-Fi or Ethernet)')
    args = parser.parse_args()
    try:
        host = private_ipv4(args.bind)
    except ValueError as exc:
        parser.error(str(exc))
    code = f'{secrets.randbelow(100_000_000):08d}'
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
            listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            listener.bind((host, PORT))
            listener.listen(1)
            listener.settimeout(180)
            print(f'ConsoleGrid LAN test | Mac: {host}:{PORT}\nOne-time code: {code}', flush=True)
            print('Enter the address and code on Xbox. Waiting up to 180 seconds...', flush=True)
            conn, peer = listener.accept()
            with conn:
                private_ipv4(peer[0])
                conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                session(conn, code)
            print('PASS: all synthetic blocks verified and echoed. Listener closed.')
    except (OSError, ValueError) as exc:
        print(f'FAIL: {exc}')
        return 1
    except KeyboardInterrupt:
        return 130
    return 0


if __name__ == '__main__':
    raise SystemExit(main())

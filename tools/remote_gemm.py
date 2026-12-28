#!/usr/bin/env python3
"""One fixed, bounded remote FP32 matrix multiplication over a trusted LAN."""
import argparse
import array
import ctypes
import hmac
import math
import secrets
import socket
import statistics
import struct
import sys
import time
from lan_probe import PORT, private_ipv4, recv_exact, send_exact

SIZES = (128, 256, 512, 1024)
HEADER = struct.Struct('<4sIQQ')


def matrices(n):
    if n not in SIZES:
        raise ValueError('unsupported matrix size')
    return (array.array('f', ((i*17 % 19 - 9)/8 for i in range(n*n))),
            array.array('f', ((i*13 % 17 - 8)/8 for i in range(n*n))))


def local_reference(a, b, n):
    """Use macOS Accelerate if present, otherwise a small portable reference."""
    try:
        lib = ctypes.CDLL('/System/Library/Frameworks/Accelerate.framework/Accelerate')
        gemm = lib.cblas_sgemm
    except (OSError, AttributeError):
        if n > 256:
            raise RuntimeError('Accelerate unavailable; choose --size 128 or 256')
        start = time.perf_counter()
        rows = [a[i*n:(i+1)*n] for i in range(n)]
        cols = [b[i::n] for i in range(n)]
        out = array.array('f', (sum(x*y for x,y in zip(row,col)) for row in rows for col in cols))
        return out, time.perf_counter()-start, 'portable Python reference (not optimized)'
    fptr = ctypes.POINTER(ctypes.c_float)
    gemm.argtypes = [ctypes.c_int]*6 + [ctypes.c_float, fptr, ctypes.c_int, fptr, ctypes.c_int, ctypes.c_float, fptr, ctypes.c_int]
    gemm.restype = None
    out = array.array('f', [0.0]) * (n*n)
    ctype = ctypes.c_float * (n*n)
    ap, bp, cp = ctype.from_buffer(a), ctype.from_buffer(b), ctype.from_buffer(out)
    elapsed = []
    for i in range(6):
        start = time.perf_counter()
        gemm(101, 111, 111, n, n, n, 1.0, ap, n, bp, n, 0.0, cp, n)
        duration = time.perf_counter()-start
        if i:
            elapsed.append(duration)
    return out, statistics.median(elapsed), 'Apple Accelerate cblas_sgemm (median 5)'


def verify(result, expected):
    if len(result) != len(expected):
        raise ValueError('output length mismatch')
    maxerr = 0.0
    for x, y in zip(result, expected):
        if not math.isfinite(x) or not math.isfinite(y):
            raise ValueError('non-finite output')
        maxerr = max(maxerr, abs(x-y))
    if maxerr > 0.001:
        raise ValueError(f'GPU result mismatch, max abs error {maxerr:g}')
    return maxerr


def job(conn, code, n, a, b, expected, timeout=40):
    if n not in SIZES or any(len(x) != n*n for x in (a,b,expected)):
        raise ValueError('bad matrix shape')
    if sys.byteorder != 'little' or a.itemsize != 4:
        raise RuntimeError('requires little-endian FP32 host')
    end = time.monotonic() + timeout
    hello = recv_exact(conn, 12, end)
    if hello[:4] != b'CGM1':
        send_exact(conn, b'BADM', end)
        raise PermissionError('pairing rejected: expected remote GEMM mode (not LAN test)')
    if not hmac.compare_digest(hello[4:], code.encode('ascii')):
        send_exact(conn, b'BADC', end)
        raise PermissionError('pairing rejected: one-time code incorrect')
    send_exact(conn, b'OKAY', end)
    ab, bb = a.tobytes(), b.tobytes()
    start = time.perf_counter()
    send_exact(conn, struct.pack('<I', n), end)
    send_exact(conn, ab, end)
    send_exact(conn, bb, end)
    magic, returned_n, dispatch_us, total_us = HEADER.unpack(recv_exact(conn, HEADER.size, end))
    if magic != b'RES1' or returned_n != n or not 0 < dispatch_us <= total_us <= 40_000_000:
        raise ValueError('invalid result header')
    raw = recv_exact(conn, 4*n*n, end)
    wall = time.perf_counter()-start
    result = array.array('f'); result.frombytes(raw)
    maxerr = verify(result, expected)
    send_exact(conn, b'PASS', end)
    return wall, dispatch_us/1e6, total_us/1e6, maxerr


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bind', required=True, help='Mac private IPv4 address')
    parser.add_argument('--size', type=int, choices=SIZES, default=512)
    args=parser.parse_args()
    try:
        host=private_ipv4(args.bind); n=args.size
        a,b=matrices(n); expected, local, backend=local_reference(a,b,n)
        code=f'{secrets.randbelow(100_000_000):08d}'
        with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
            listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
            listener.bind((host,PORT)); listener.listen(1); listener.settimeout(180)
            print(f'ConsoleGrid remote GEMM {n} x {n} | Mac: {host}:{PORT}\nOne-time code: {code}', flush=True)
            print('Select Run remote GEMM on Xbox. Waiting up to 180 seconds...', flush=True)
            conn, peer=listener.accept()
            with conn:
                private_ipv4(peer[0]); conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
                wall,dispatch,total,err=job(conn,code,n,a,b,expected)
        report=(f'ConsoleGrid remote GEMM {n} x {n}: PASS\n'
                f'Mac local backend: {backend}\nMac local compute: {local*1000:.3f} ms\n'
                f'Xbox dispatch+wait: {dispatch*1000:.3f} ms\nXbox GPU setup/upload/dispatch/readback: {total*1000:.3f} ms\n'
                f'Mac remote request+result: {wall*1000:.3f} ms (excludes pairing, packing, validation)\n'
                f'Remote/local time ratio: {wall/local:.3f}x (lower is better)\n'
                f'Full result validation: max abs error {err:g}\nPayload: {12*n*n} bytes (both input matrices + output)\n')
        print(report, end='')
        with open('remote-gemm-report.txt','w',encoding='utf-8') as f: f.write(report)
    except (OSError, ValueError, RuntimeError) as exc:
        print(f'FAIL: {exc}');return 1
    except KeyboardInterrupt:
        return 130
    return 0

if __name__=='__main__':
    raise SystemExit(main())

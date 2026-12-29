"""One-device pairing for ConsoleGrid on a trusted private LAN.
Enrollment transmits a random key in clear alongside the legacy OTP exchange.
Subsequent sessions prove possession with fresh challenge HMACs, not encryption.
"""
import hmac
import json
import os
from pathlib import Path
import secrets
import stat
import tempfile

def profile_path():
    return Path.home()/'.consolegrid'/'pairing-v2.json'

def load_profile(path=None):
    path=Path(path or profile_path())
    if not path.exists():return None
    if path.is_symlink() or path.parent.is_symlink():
        raise PermissionError('Pairing configuration must not be a symlink')
    s=path.stat()
    if s.st_uid!=os.getuid() or not stat.S_ISREG(s.st_mode) or s.st_mode&0o077:
        raise PermissionError('Pairing file must be owned by you and private (0600)')
    data=json.loads(path.read_text(encoding='ascii'))
    from lan_probe import private_ipv4
    key=bytes.fromhex(data['key'])
    if len(key)!=32:raise ValueError('invalid saved pairing key')
    return private_ipv4(data['host']),key

def save_profile(host,key,path=None):
    path=Path(path or profile_path())
    path.parent.mkdir(mode=0o700,parents=True,exist_ok=True)
    s=path.parent.stat()
    if path.parent.is_symlink() or s.st_uid!=os.getuid() or s.st_mode&0o077:
        raise PermissionError('Pairing directory must be owned by you and private (0700)')
    fd,tmp=tempfile.mkstemp(prefix='.pairing-',dir=path.parent)
    try:
        with os.fdopen(fd,'w',encoding='ascii') as f:
            json.dump({'host':host,'key':key.hex()},f);f.flush();os.fsync(f.fileno())
        os.replace(tmp,path)
    finally:
        if os.path.exists(tmp):os.unlink(tmp)

class Pairing:
    def __init__(self,host,key=None,path=None):
        self.host=host;self.key=key;self.path=path
        self.code=None if key else f'{secrets.randbelow(100_000_000):08d}'
    def __str__(self):
        return self.code if self.code is not None else 'not required (saved pairing; leave code blank)'

def configure(bind=None,repair=False,path=None):
    from lan_probe import private_ipv4
    saved=load_profile(path)
    if bind is None and saved is None:
        raise ValueError('First use: specify --bind with the Mac private IPv4 address')
    host=private_ipv4(bind if bind is not None else saved[0])
    key=saved[1] if saved and saved[0]==host and not repair else None
    return host,Pairing(host,key,path)

def proof(key,mode,xnonce,mnonce,role):
    return hmac.digest(key,b'CGPAIR2|'+mode+xnonce+mnonce+role,'sha256')

def authenticate(conn,code,mode,end):
    from lan_probe import recv_exact,send_exact
    hello=recv_exact(conn,12,end)
    # Preserve the old explicit one-time-code API for tests/legacy callers.
    if isinstance(code,str):
        expected=mode+code.encode('ascii')
        if mode==b'CGN1':
            if not hmac.compare_digest(hello,expected):
                raise PermissionError('Pairing rejected')
        elif hello[:4]!=mode:
            send_exact(conn,b'BADM',end)
            raise PermissionError('pairing rejected: expected remote GEMM mode (not LAN test)' if mode==b'CGM1' else 'Wrong Xbox benchmark button')
        elif not hmac.compare_digest(hello[4:],expected[4:]):
            send_exact(conn,b'BADC',end)
            raise PermissionError('pairing rejected: one-time code incorrect' if mode==b'CGM1' else 'Incorrect one-time code')
        send_exact(conn,b'OKAY',end);return
    if hello[:4]!=mode:
        send_exact(conn,b'BADM',end);raise PermissionError('Wrong Xbox benchmark button')
    if code.key is not None:
        if hello[4:]!=b'AUTO0001':
            send_exact(conn,b'BADC',end);raise PermissionError('Leave code blank; use --pair to re-enroll')
        mnonce=secrets.token_bytes(32)
        send_exact(conn,b'CHL2'+mnonce,end)
        xnonce=recv_exact(conn,32,end)
        send_exact(conn,proof(code.key,mode,xnonce,mnonce,b'M'),end)
        if not hmac.compare_digest(recv_exact(conn,32,end),proof(code.key,mode,xnonce,mnonce,b'X')):
            send_exact(conn,b'BADC',end);raise PermissionError('Saved pairing proof rejected; use --pair')
        send_exact(conn,b'OKAY',end);return
    if not hmac.compare_digest(hello[4:],code.code.encode('ascii')):
        send_exact(conn,b'BADC',end);raise PermissionError('Enter the current one-time code')
    key=secrets.token_bytes(32)
    send_exact(conn,b'KEY2'+key,end)
    if recv_exact(conn,4,end)!=b'SAV2':raise PermissionError('Enrollment not confirmed by updated Xbox')
    save_profile(code.host,key,code.path)
    send_exact(conn,b'OKAY',end)

#!/usr/bin/env python3
# gk-fp fingerprint bridge: reads ONE line from the socket (fd 0) and answers ONE line.
#  ping -> PONG ; verify|enroll -> OK <fid> | NOMATCH | NOFINGER | BUSY | ERR <code>
# If the caller closes the connection (fprintd cancellation), the verification is stopped.
import os, re, select, signal, socket, subprocess, sys, time, fcntl
s = socket.socket(fileno=0)
s.settimeout(10)
buf = b''
try:
    while b'\n' not in buf and len(buf) < 64:
        d = s.recv(64)
        if not d: sys.exit(0)
        buf += d
except socket.timeout:
    sys.exit(0)
cmd = buf.split(b'\n')[0].decode(errors='replace').strip()
def reply(t):
    try: s.sendall((t + '\n').encode())
    except OSError: pass
if cmd == 'ping':
    reply('PONG'); sys.exit(0)
if cmd not in ('verify', 'enroll'):
    reply('ERR command'); sys.exit(0)
# Touch-free linking: 'fingerprint-manage add' writes the freshly enrolled fid here
# (root-owned, valid 120 s). enroll consumes it; verify answers NOMATCH (fprintd duplicate check).
PEND = '/run/gk-fp-link'
try:
    st = os.stat(PEND)
    if st.st_uid == 0 and time.time() - st.st_mtime < 120:
        fid = open(PEND).read().strip()
        if fid.isdigit():
            if cmd == 'enroll':
                os.unlink(PEND)
                print(f'gk-fp enroll link fid={fid}', file=sys.stderr)
                reply('OK ' + fid); sys.exit(0)
            reply('NOMATCH'); sys.exit(0)
except FileNotFoundError:
    pass
lock = open('/run/gk-fp.lock', 'w')
try: fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
except OSError:
    reply('BUSY'); sys.exit(0)
p = subprocess.Popen(['/opt/gk-chain/gk-verify.sh', '25'], stdout=subprocess.DEVNULL,
                     stderr=subprocess.DEVNULL, start_new_session=True)
po = select.poll(); po.register(s.fileno(), select.POLLIN | select.POLLRDHUP | select.POLLHUP)
cancelled = False
while p.poll() is None:
    if po.poll(200):
        try: gone = s.recv(1, socket.MSG_PEEK | socket.MSG_DONTWAIT) == b''
        except BlockingIOError: gone = False
        except OSError: gone = True
        if gone:
            cancelled = True
            os.killpg(p.pid, signal.SIGTERM)
            try: p.wait(10)
            except subprocess.TimeoutExpired:
                os.killpg(p.pid, signal.SIGKILL); p.wait()
            break
rc = p.returncode
print(f'gk-fp {cmd} rc={rc}' + (' CANCELLED' if cancelled else ''), file=sys.stderr)
if cancelled: sys.exit(0)
if rc == 0:
    try: m = re.findall(r'r48=(\d+)', open('/var/lib/gk-chain/gk-verify.log').read())
    except OSError: m = []
    print(f'gk-fp {cmd} fid={m[-1] if m else 0} found={len(m)}', file=sys.stderr)
    reply('OK ' + (m[-1] if m else '0'))
else:
    reply({1: 'NOMATCH', 2: 'NOFINGER', 20: 'BUSY'}.get(rc, f'ERR {rc}'))

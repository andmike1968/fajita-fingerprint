#!/usr/bin/env python3
# Green circle above Phosh: minimal Wayland client (raw protocol, no extra libraries).
# Full-screen "overlay" layer: transparent, green circle on the sensor, touches pass through.
import os, socket, struct, sys, time, mmap
CX, CY, R = 531, 2053, 87          # sensor centre/radius in physical pixels
W, H = 1080, 2340
dur = float(sys.argv[1]) if len(sys.argv) > 1 else 3.0
sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
sock.connect(os.path.join(os.environ['XDG_RUNTIME_DIR'], os.environ.get('WAYLAND_DISPLAY', 'wayland-0')))
nid = [1]
def new():
    nid[0] += 1; return nid[0]
def s(t):
    b = t.encode() + b'\0'; return struct.pack('<I', len(b)) + b + b'\0' * ((4 - len(b) % 4) % 4)
def send(obj, op, payload=b'', fds=()):
    msg = struct.pack('<II', obj, ((8 + len(payload)) << 16) | op) + payload
    if fds: socket.send_fds(sock, [msg], list(fds))
    else: sock.sendall(msg)
buf = b''
def events():
    global buf
    data = sock.recv(65536)
    if not data: raise SystemExit('CONNECTION_CLOSED')
    buf += data
    while len(buf) >= 8:
        obj, so = struct.unpack_from('<II', buf); size = so >> 16
        if len(buf) < size: break
        yield obj, so & 0xffff, buf[8:size]; buf = buf[size:]
def rstr(p, o):
    n = struct.unpack_from('<I', p, o)[0]; return p[o+4:o+4+n-1].decode(), o + 4 + ((n + 3) & ~3)
reg = new(); send(1, 1, struct.pack('<I', reg))
cb = new(); send(1, 0, struct.pack('<I', cb))
glob = {}; done = False
while not done:
    for obj, op, p in events():
        if obj == reg and op == 0:
            name = struct.unpack_from('<I', p)[0]; iface, o = rstr(p, 4); ver = struct.unpack_from('<I', p, o)[0]
            glob[iface] = (name, ver)
        elif obj == 1 and op == 0:
            raise SystemExit('WAYLAND_ERROR %r' % p)
        elif obj == cb: done = True
need = ['wl_compositor', 'wl_shm', 'zwlr_layer_shell_v1', 'wp_viewporter']
print('GLOBALS', {k: glob.get(k) for k in need})
if any(k not in glob for k in need): raise SystemExit('MISSING_INTERFACE')
def bind(iface, ver):
    i = new(); send(reg, 0, struct.pack('<I', glob[iface][0]) + s(iface) + struct.pack('<II', min(ver, glob[iface][1]), i)); return i
comp = bind('wl_compositor', 4); shm = bind('wl_shm', 1); ls = bind('zwlr_layer_shell_v1', 1); vp = bind('wp_viewporter', 1)
# Image (ARGB8888): transparent, green circle only (default); argv[2]=="square": black square around the sensor;
# argv[2]=="full": whole screen black (fallback).
FULL = len(sys.argv) > 2 and sys.argv[2] == 'full'
SQUARE = len(sys.argv) > 2 and sys.argv[2] == 'square'   # fallback: 300x300 black square
Q = 150                                   # half side of the touch/black square, physical pixels
fd = os.memfd_create('circle'); size = W * H * 4; os.ftruncate(fd, size)
m = mmap.mmap(fd, size)
y0, y1 = (0, H) if FULL else (CY - Q, CY + Q + 1)
x0, x1 = (0, W) if FULL else (CX - Q, CX + Q + 1)
for y in range(y0, y1):
    line = bytearray(m[y*W*4:(y+1)*W*4])
    if FULL or SQUARE:
        line[x0*4:x1*4] = b'\x00\x00\x00\xff' * (x1 - x0)
    dy = y - CY
    if abs(dy) <= R:
        dx = int((R * R - dy * dy) ** 0.5)
        line[(CX-dx)*4:(CX+dx+1)*4] = b'\x00\xff\x00\xff' * (2*dx+1)
    m[y*W*4:(y+1)*W*4] = bytes(line)
pool = new(); send(shm, 0, struct.pack('<Ii', pool, size), fds=[fd])
wb = new(); send(pool, 0, struct.pack('<IiiiiI', wb, 0, W, H, W*4, 0))
surf = new(); send(comp, 0, struct.pack('<I', surf))
# input: only the square around the sensor takes touches; the rest (PIN keypad) stays with Phosh
if not FULL:
    rgn = new(); send(comp, 1, struct.pack('<I', rgn))
    send(rgn, 1, struct.pack('<iiii', (CX - Q) // 3, (CY - Q) // 3, (2 * Q) // 3 + 1, (2 * Q) // 3 + 1))
    send(surf, 5, struct.pack('<I', rgn))
view = new(); send(vp, 1, struct.pack('<II', view, surf))
lsurf = new(); send(ls, 0, struct.pack('<III', lsurf, surf, 0) + struct.pack('<I', 3) + s('gf-circle'))
send(lsurf, 1, struct.pack('<I', 15)); send(lsurf, 2, struct.pack('<i', -1)); send(lsurf, 4, struct.pack('<I', 0))
send(surf, 6)
shown = None
while shown is None:
    for obj, op, p in events():
        if obj == lsurf and op == 0:
            serial, w, h = struct.unpack_from('<III', p); print('CONFIGURE logical', w, 'x', h)
            send(lsurf, 6, struct.pack('<I', serial))
            send(view, 2, struct.pack('<ii', w, h))
            send(surf, 1, struct.pack('<Iii', wb, 0, 0)); send(surf, 9, struct.pack('<iiii', 0, 0, W, H)); send(surf, 6)
            fcb = new(); send(surf, 3, struct.pack('<I', fcb)); send(surf, 6)
        elif obj == lsurf and op == 1: raise SystemExit('CLOSED_BY_COMPOSITOR')
        elif obj == 1 and op == 0: raise SystemExit('WAYLAND_ERROR %r' % p)
        elif obj not in (lsurf,) and op == 0 and 'fcb' in dir() and obj == fcb:
            shown = time.monotonic(); print('CIRCLE_SHOWN')
sock.settimeout(0.05)
while time.monotonic() - shown < dur:
    try:
        for obj, op, p in events():
            if obj == 1 and op == 0: raise SystemExit('WAYLAND_ERROR %r' % p)
    except socket.timeout: pass
print('CIRCLE_REMOVED after', round(time.monotonic() - shown, 2), 's')

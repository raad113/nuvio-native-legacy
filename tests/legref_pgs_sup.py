# Um .sup (Blu-ray PGS) sintetico + a verdade em SRT deslocado: python3 legref_pgs_sup.py DIR
import random, struct, sys
d = sys.argv[1]; random.seed(9)
t, ev = 12.0, []
while t < 1500:
    dur = random.uniform(0.9, 4.0); ev.append((t, t + dur))
    r = random.random()
    t += dur + (0.0 if r < 0.12 else random.uniform(0.09, 5.0) if r < 0.9 else random.uniform(9, 40))
def seg(pts, tipo, corpo): return b'PG' + struct.pack('>IIBH', int(round(pts * 90000)), 0, tipo, len(corpo)) + corpo
n = 0
def pcs(estado, objs):
    global n; n += 1
    return struct.pack('>HHBHBBBB', 1920, 1080, 0x10, n & 0xffff, estado, 0, 0, len(objs)) + b''.join(objs)
wds = struct.pack('>BBHHHH', 1, 0, 600, 900, 700, 100)
def mostrar(t):
    img = b''.join(bytes([random.randint(1, 255)]) * random.randint(1, 3) for _ in range(random.randint(900, 5000)))
    ods = struct.pack('>HBB', 0, 0, 0xC0) + (len(img) + 4).to_bytes(3, 'big') + struct.pack('>HH', 700, 100) + img
    pds = bytes([0, 0]) + b''.join(bytes([i, random.randint(16, 235), 128, 128, 255]) for i in range(60))
    return (seg(t, 0x16, pcs(0x80, [struct.pack('>HBBHH', 0, 0, 0, 600, 900)])) + seg(t, 0x17, wds) + seg(t, 0x14, pds)
            + seg(t, 0x15, ods) + seg(t, 0x80, b''))
def apagar(t): return seg(t, 0x16, pcs(0, [])) + seg(t, 0x17, wds) + seg(t, 0x80, b'')
with open(d + '/f.sup', 'wb') as f:
    for i, (a, b) in enumerate(ev):
        f.write(mostrar(a))
        if i + 1 == len(ev) or ev[i + 1][0] > b: f.write(apagar(b))
def ts(t): ms = int(round(t * 1000)); return "%02d:%02d:%02d,%03d" % (ms // 3600000, ms // 60000 % 60, ms // 1000 % 60, ms % 1000)
for nome, des in (('verdade.srt', 0), ('ext.srt', 2.5)):
    with open(d + '/' + nome, 'w') as f:
        for i, (a, b) in enumerate(ev): f.write("%d\n%s --> %s\nLine %d number %d\n\n" % (i + 1, ts(a + des), ts(b + des), i + 1, random.randint(0, 99999)))
print(len(ev), 'falas')

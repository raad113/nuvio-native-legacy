# Adds Portuguese source strings with English and Arabic texts to the translation tables.
# usage (from the repo root): python3 tools/i18n_add.py novos.json   ([[pt, en, ar], ...], pt as written in C source)
# then check: python3 tools/idiomas.py
import json, sys, subprocess
novos = json.load(open(sys.argv[1]))
ns = {'__file__': 'tools/idiomas.py', '__name__': 'x'}
exec(open('tools/idiomas.py').read(), ns)
LM = ns['LINHA_MESTRA']; dec = ns['decodificar']
def b(x):
    d = dec(x); return d.encode() if isinstance(d, str) else d
p = 'src/idioma_tab.h'; L = open(p).read().split('\n')
for pt, en, ar in novos:
    k = b(pt); pos = None; last = None
    for i, l in enumerate(L):
        m = LM.match(l)
        if not m: continue
        last = i; d = b(m.group(1))
        if d == k: pos = -1; break
        if d > k: pos = i; break
    if pos == -1: print("exists:", pt); continue
    if pos is None: pos = last + 1
    L.insert(pos, '  { "%s", "%s" },' % (pt, en))
open(p, 'w').write('\n'.join(L))
subprocess.run(['python3', 'tools/idiomas.py', '--sincronizar'], check=True, capture_output=True)
p = 'src/idioma_ar.h'; s = open(p).read()
for pt, en, ar in novos:
    old = 'T("%s", "")' % pt
    if s.count(old) == 1: s = s.replace(old, 'T("%s", "%s")' % (pt, ar))
    else: print("ar not empty/missing:", pt)
open(p, 'w').write(s)

# keep only real code addresses, grouped by function
python3 - "$1" <<'P'
import sys,re,subprocess; sys.path.insert(0,'/tmp/cwt/sym'); from casar import mapa,A
t=open(sys.argv[1]).read().split('\n'); q=''
def nome(x):
    v=int(x,16)
    if v<A[0][0]: return None
    if 0x11325ff<=v<0x113312c: return 'RUST-mem*'
    if v>=0x1100000: return 'lib(freetype/sdl)'
    m,_=mapa(v)
    if m is None: return 'fim?'
    L=subprocess.run(['llvm-symbolizer','--obj=/tmp/cwt/sym/w/libmain.so','-f','-i','-s',hex(m-2)],capture_output=True,text=True).stdout.split('\n')
    return '<'.join(f"{L[i]}:{L[i+1].split(':')[1]}" for i in range(0,len(L)-2,2) if L[i])
from collections import Counter
for l in t:
    if l.startswith('[quadro]'): q=l
    if l.startswith('[quadro-des] amostra') :
        print('\n'+re.sub(r'\(.*?\)','',q)[:120])
        c=Counter()
        a,b=(l.split('|',1)+[''])[:2]
        for w in [y for y in a.split()[2:] if ":" in y]:
            m=re.match(r'app\+([0-9a-f]+):(\d+)',w); c[(nome(m[1]) or '?') if m else w.split(':')[0]]+=int((m[2] if m else w.split(':')[1]))
        print(' IN',dict(c.most_common(9)))
        for w in b.split():
            x,n=w.split(':'); k=nome(x)
            if k and 'lib(' not in k: print('   ',n,k)
P

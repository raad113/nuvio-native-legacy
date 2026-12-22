import subprocess,bisect,sys,re
def syms(p,dyn):
    out=subprocess.run(['nm']+(['-D'] if dyn else [])+['--defined-only',p],capture_output=True,text=True).stdout
    return sorted({(int(a,16)&~1,n) for a,t,n in (l.split() for l in out.splitlines() if len(l.split())==3) if t in 'Tt'})
A=syms('/tmp/cwt/sym/apk/libmain.so',True); L=dict((n,a) for a,n in syms('/tmp/cwt/sym/w/libmain.so',True))
A=[(a,n) for a,n in A if n in L]; K=[a for a,_ in A]
def mapa(x):
    i=bisect.bisect_right(K,x)-1
    if i<0 or i+1>=len(A): return None,False
    a,n=A[i]; b,m=A[i+1]; return L[n]+x-a, (L[m]-L[n])==(b-a)
if __name__=='__main__':
    ok=sum((L[A[i+1][1]]-L[A[i][1]])==A[i+1][0]-A[i][0] for i in range(len(A)-1)); print(len(A),'shared,',ok,'gaps identical')

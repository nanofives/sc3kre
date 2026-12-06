import subprocess, sys
branch = sys.argv[1]
base = subprocess.check_output(['git','merge-base','HEAD',branch]).decode().strip()
def blob(rev,p): return subprocess.check_output(['git','show',f'{rev}:{p}'])
for f in sys.argv[2:]:
    p=f're/harness/lang/{f}.txt'
    head=blob('HEAD',p); theirs=blob(branch,p); b=blob(base,p)
    norm=lambda x:[l.rstrip(b'\r') for l in x.split(b'\n')]
    bl=norm(b); tl=norm(theirs)
    # lines added by theirs (sequence diff)
    import difflib
    sm=difflib.SequenceMatcher(None,bl,tl,autojunk=False)
    added=[]; removed=0
    for tag,i1,i2,j1,j2 in sm.get_opcodes():
        if tag in('insert','replace'): added+=tl[j1:j2]
        if tag in('delete','replace'): removed+=i2-i1
    eol=b'\r\n' if head.rstrip(b'\n').endswith(b'\r') or head.endswith(b'\r\n') else b'\n'
    added=[l for l in added if l.strip()]
    out=head if head.endswith(b'\n') else head+eol
    out+=eol.join(added)+eol
    open(p,'wb').write(out)
    print(f, 'added',len(added),'removed-in-theirs',removed,'eol',eol, 'crlf in head',head.count(b'\r\n'),'lf',head.count(b'\n'))

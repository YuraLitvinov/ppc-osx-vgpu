# Rewrite raw VRAM accesses on a Vram handle into its checked methods.
import re,sys
p=sys.argv[1]; t=open(p).read()
def bal(s,i):            # s[i]=='(' -> index after matching ')'
    d=0
    for j in range(i,len(s)):
        if s[j]=='(': d+=1
        elif s[j]==')':
            d-=1
            if d==0: return j+1
    raise ValueError
VR=r'(vram(?:_\d+)?)\.as_mut_ptr\(\)'
def chain(s,i):          # parse `.offset(E as isize)` repeats from i; return (exprs, end)
    ex=[];j=i
    while True:
        m=re.compile(r'\s*\.offset\(').match(s,j)
        if not m: break
        k=bal(s,m.end()-1); inner=s[m.end():k-1].strip()
        inner=re.sub(r'\s+as isize$','',inner)
        ex.append(inner); j=k
    return ex,j
def addr(ex):
    if not ex: return '0'
    r='((%s) as u64)'%ex[0]
    for e in ex[1:]: r+='.wrapping_add((%s) as u64)'%e
    return r
cnt={'rd':0,'wr':0,'mv':0,'st':0}
# reads: *vram.as_mut_ptr().offset(..)  (not followed by `=`)
out=[];i=0
rx=re.compile(r'\*'+VR)
while True:
    m=rx.search(t,i)
    if not m: out.append(t[i:]); break
    ex,j=chain(t,m.end())
    if not ex: out.append(t[i:m.end()]); i=m.end(); continue
    nxt=t[j:j+40]
    out.append(t[i:m.start()])
    if re.match(r'\s*=[^=]',nxt):       # write: take value up to ';'
        k=t.index(';',j); val=t[j:k].lstrip(); val=val[1:].strip() if val.startswith('=') else val
        out.append('%s.put8(%s, (%s) as u8)'%(m.group(1),addr(ex),val)); i=k; cnt['wr']+=1
    else:
        out.append('(%s.get8(%s).unwrap_or(0))'%(m.group(1),addr(ex))); i=j; cnt['rd']+=1
t=''.join(out)
# memmove(dst, src, n) with two vram chains
mm=re.compile(r'memmove\(\s*'+VR)
out=[];i=0
while True:
    m=mm.search(t,i)
    if not m: out.append(t[i:]); break
    st=t.index('(',m.start()); en=bal(t,st)
    ex1,j=chain(t,m.end())
    rest=t[j:en-1]
    m2=re.match(r'\s*as \*mut [\w:]+c_void\s*,\s*'+VR,rest)
    if not m2: out.append(t[i:m.end()]); i=m.end(); continue
    ex2,j2=chain(rest,m2.end())
    n=re.match(r'\s*as \*const [\w:]+c_void\s*,\s*(.*?)\s*,?\s*$',rest[j2:],re.S)
    if not n: out.append(t[i:m.end()]); i=m.end(); continue
    out.append(t[i:m.start()]+'%s.copy_within(%s, %s, (%s) as usize)'%(m.group(1),addr(ex2),addr(ex1),n.group(1)))
    i=en; cnt['mv']+=1
t=''.join(out)
# stl_le_p / stw_le_p on vram offsets
for fn,m_ in (('stl_le_p','put32'),('stw_le_p','put16')):
    sx=re.compile(fn+r'\(\s*'+VR)
    out=[];i=0
    while True:
        m=sx.search(t,i)
        if not m: out.append(t[i:]); break
        st=t.index('(',m.start()); en=bal(t,st)
        ex,j=chain(t,m.end())
        rest=t[j:en-1]
        n=re.match(r'\s*as \*mut [\w:]+c_void\s*,\s*(.*?)\s*,?\s*$',rest,re.S)
        if not n: out.append(t[i:m.end()]); i=m.end(); continue
        out.append(t[i:m.start()]+'%s.%s(%s, %s)'%(m.group(1),m_,addr(ex),n.group(1))); i=en; cnt['st']+=1
    t=''.join(out)
open(p,'w').write(t); print(cnt)

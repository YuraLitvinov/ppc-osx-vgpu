# `f(&mut *s, ..s.a.b..)` -> `{ let t0 = s.a.b; f(&mut *s, ..t0..) }`, guided by
# rustc E0503/E0502/E0499 error lines on calls that reborrow `s`.
import json,re,subprocess,sys
crate=sys.argv[1]; p=crate+'/src/dev_ns.rs'
def bal(s,i):
    d=0
    for j in range(i,len(s)):
        if s[j]=='(': d+=1
        elif s[j]==')':
            d-=1
            if d==0: return j+1
for it in range(20):
    r=subprocess.run(['cargo','check','--message-format=json','--quiet'],cwd=crate,capture_output=True,text=True)
    lines_err=set()
    for l in r.stdout.split('\n'):
        if not l.startswith('{'): continue
        m=json.loads(l)
        if m.get('reason')!='compiler-message': continue
        d=m['message']
        if (d.get('code') or {}).get('code') in ('E0503','E0502','E0499'):
            for s in d['spans']:
                if s['is_primary'] and s['file_name'].endswith('dev_ns.rs'): lines_err.add((s['line_start'],s['column_start']))
    if not lines_err: break
    t=open(p).read(); starts=[0]
    for m in re.finditer('\n',t): starts.append(m.end())
    done=False
    for L,C in sorted(lines_err):
        pos=starts[L-1]+C-1
        # nearest enclosing call that reborrows s
        best=None
        for m in re.finditer(r'\b(\w+)\(\s*(?:&mut \*s|s),',t[max(0,pos-3000):pos+400]):
            a=max(0,pos-3000)+m.start(); b=bal(t,t.index('(',a))
            if a<=pos<b and (best is None or a>best[0]): best=(a,b)
        if not best: continue
        a,b=best; call=t[a:b]
        reads=[]
        def sub(m):
            e=m.group(0)
            if e not in reads: reads.append(e)
            return 'hz%d'%reads.index(e)
        head_end=call.index(',')+1
        tail=re.sub(r'(?<![\w.])s(?:\.\w+)+(?![\w(])',sub,call[head_end:])
        reads=[e for e in reads]
        if not reads or any(('&raw mut '+e) in call or ('&mut '+e) in call for e in reads): continue
        decl=''.join('let hz%d = %s; '%(i,e) for i,e in enumerate(reads))
        t=t[:a]+'{ '+decl+call[:head_end]+tail+' }'+t[b:]
        open(p,'w').write(t); done=True; break   # offsets shift: one fix per round
    if not done: print('no fix for',sorted(lines_err)); break
    print('iter',it,'fixed line',L)

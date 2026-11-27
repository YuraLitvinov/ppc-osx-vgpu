# Fixpoint: make every `unsafe extern "C" fn` safe, then put `unsafe` back on
# exactly the functions rustc says still need it (E0133), until it compiles.
import re,subprocess,json,sys
crate=sys.argv[1]; p=crate+'/src/dev_ns.rs'
src=open(p).read().split('\n')
pat=re.compile(r'^(pub )?unsafe (extern "C" )?fn \w+')
cand=[i for i,l in enumerate(src) if pat.match(l)]
keep=set()
def build():
    out=[]
    for i,l in enumerate(src):
        if i in cand and i not in keep:
            l=re.sub(r'unsafe (extern "C" )?fn',lambda m:(m.group(1) or '')+'fn',l,count=1)
        out.append(l)
    return out
import bisect
for it in range(40):
    open(p,'w').write('\n'.join(build()))
    r=subprocess.run(['cargo','check','--message-format=json','--quiet'],cwd=crate,capture_output=True,text=True)
    new=set()
    other=0
    for l in r.stdout.split('\n'):
        if not l.startswith('{'): continue
        m=json.loads(l)
        if m.get('reason')!='compiler-message': continue
        d=m['message']
        if d['level']!='error': continue
        code=(d.get('code') or {}).get('code')
        for s in d['spans']:
            if s['is_primary'] and s['file_name'].endswith('dev_ns.rs'):
                ln=s['line_start']-1
                k=bisect.bisect_right(cand,ln)-1
                if k>=0 and code=='E0133': new.add(cand[k])
                elif code!='E0133': other+=1; print('other',code,d['message'][:100],ln+1)
    new-=keep
    print('iter',it,'now unsafe',len(keep)+len(new),'of',len(cand),'other errors',other)
    if not new:
        break
    keep|=new
    if other: pass
open(p,'w').write('\n'.join(build()))
print('final unsafe fns',len(keep),'safe fns',len(cand)-len(keep))

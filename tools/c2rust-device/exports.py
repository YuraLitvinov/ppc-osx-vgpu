# Drop `#[no_mangle]` and `extern "C"` from every function, then restore
# `extern "C"` only where rustc needs the C ABI (fn items used as C function
# pointers).  `#[no_mangle]` is restored separately from link errors.
import re,subprocess,json,sys
crate=sys.argv[1]; p=crate+'/src/dev_ns.rs'
t=open(p).read()
t=re.sub(r'#\[no_mangle\]\n(?=(?:pub )?(?:unsafe )?extern "C" fn )','',t)
t=re.sub(r'^((?:pub )?(?:unsafe )?)extern "C" fn ',r'\1fn ',t,flags=re.M)
open(p,'w').write(t)
restored=set()
for it in range(30):
    r=subprocess.run(['cargo','check','--message-format=json','--quiet'],cwd=crate,capture_output=True,text=True)
    names=set()
    for l in r.stdout.split('\n'):
        if not l.startswith('{'): continue
        m=json.loads(l)
        if m.get('reason')!='compiler-message': continue
        d=m['message']
        if d['level']!='error': continue
        for s in d['spans']:
            if s['is_primary'] and s['file_name'].endswith('dev_ns.rs'):
                lbl=(s.get('label') or '')
                txt=''.join(x['text'] for x in s['text']) if s['text'] else ''
                if 'extern "C" fn' in lbl or 'extern "C" fn' in d['message']:
                    seg=s['text'][0]['text'][s['text'][0]['highlight_start']-1:s['text'][0]['highlight_end']-1]
                    mm=re.search(r'\b([A-Za-z_]\w*)\s*$',seg.split(' as ')[0].strip())
                    if mm: names.add(mm.group(1))
    names-=restored
    print('iter',it,'restore',len(names))
    if not names: break
    t=open(p).read()
    for n in names:
        t=re.sub(r'^((?:pub )?(?:unsafe )?)fn %s\('%n,r'\1extern "C" fn %s('%n,t,flags=re.M)
    open(p,'w').write(t); restored|=names
print('extern C kept',len(restored))

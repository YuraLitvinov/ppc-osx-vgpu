# Apply rustc-guided fixes after state_ref.py: reborrow raw pointers passed to
# `&mut` params, and route `&mut T as *mut U` casts through `*mut T`.
import json,subprocess,sys
crate=sys.argv[1]; p=crate+'/src/dev_ns.rs'
for it in range(12):
    r=subprocess.run(['cargo','check','--message-format=json','--quiet'],cwd=crate,capture_output=True,text=True)
    fixes=[]
    for l in r.stdout.split('\n'):
        if not l.startswith('{'): continue
        m=json.loads(l)
        if m.get('reason')!='compiler-message': continue
        d=m['message']
        if d['level']!='error': continue
        code=(d.get('code') or {}).get('code')
        for s in d['spans']:
            if not (s['is_primary'] and s['file_name'].endswith('dev_ns.rs')): continue
            if s['line_start']!=s['line_end']: continue
            if code=='E0308' and 'expected `&mut' in (s.get('label') or '') and 'found `*mut' in (s.get('label') or ''):
                fixes.append((s['line_start']-1,s['column_start']-1,s['column_end']-1,'reborrow'))
            elif code=='E0606' and 'casting `&mut' in d['message']:
                fixes.append((s['line_start']-1,s['column_start']-1,s['column_end']-1,'cast'))
    if not fixes: break
    lines=open(p).read().split('\n')
    # apply right-to-left per line so columns stay valid
    for ln,c0,c1,k in sorted(set(fixes),reverse=True):
        txt=lines[ln]; seg=txt[c0:c1]
        if k=='reborrow': new='&mut *'+seg
        else:
            # seg is `<expr> as *mut X`
            i=seg.index(' as *mut'); new=seg[:i]+' as *mut PPCMacGPUState'+seg[i:]
        lines[ln]=txt[:c0]+new+txt[c1:]
    open(p,'w').write('\n'.join(lines))
    print('iter',it,'applied',len(set(fixes)))

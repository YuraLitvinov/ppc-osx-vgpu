# Compiler-guided: Vram where a raw pointer is expected -> .as_mut_ptr().
import json,subprocess,sys,re
crate=sys.argv[1]; p=crate+'/src/dev_ns.rs'
for it in range(15):
    r=subprocess.run(['cargo','check','--message-format=json','--quiet'],cwd=crate,capture_output=True,text=True)
    fx=set()
    for l in r.stdout.split('\n'):
        if not l.startswith('{'): continue
        m=json.loads(l)
        if m.get('reason')!='compiler-message': continue
        d=m['message']
        if d['level']!='error': continue
        for s in d['spans']:
            if not(s['is_primary'] and s['file_name'].endswith('dev_ns.rs') and s['line_start']==s['line_end']): continue
            lbl=s.get('label') or ''
            if 'expected `*mut u8`, found `Vram`' in lbl or 'expected `*const u8`, found `Vram`' in lbl:
                fx.add((s['line_start']-1,s['column_start']-1,s['column_end']-1,'ptr'))
            elif 'Vram` as `*' in d['message']:
                fx.add((s['line_start']-1,s['column_start']-1,s['column_end']-1,'cast'))
    if not fx: break
    lines=open(p).read().split('\n')
    for ln,c0,c1,k in sorted(fx,reverse=True):
        seg=lines[ln][c0:c1]
        if k=='ptr': new=seg+'.as_mut_ptr()'
        else:
            mm=re.match(r'(\w+)( as .*)',seg); new=(mm.group(1)+'.as_mut_ptr()'+mm.group(2)) if mm else seg
        lines[ln]=lines[ln][:c0]+new+lines[ln][c1:]
    open(p,'w').write('\n'.join(lines)); print('iter',it,len(fx))

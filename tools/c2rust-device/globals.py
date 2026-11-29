# Replace scalar `static mut` with safe Global<T> cells (see global.rs).
import re,sys
p=sys.argv[1]; t=open(p).read()
SC=r'(?:::core::ffi::c_\w+|u?int\d+_t|bool|f32|f64|gulong|size_t|hwaddr|u?size|[ui](?:8|16|32|64))'
decl=re.compile(r'^(\s*)((?:#\[no_mangle\]\n\s*)?)(pub )?static mut (\w+): (%s) = ([^\n;]+);\n'%SC,re.M)
def strip_lits(s):  # blank out string literals so names inside them are untouched
    return re.sub(r'b?"(?:[^"\\]|\\.)*"',lambda m:'"'+'\x01'*(len(m.group(0))-2)+'"',s)
def convert(scope,names):
    mask=strip_lits(scope); out=scope
    for n in names:
        rx=re.compile(r'(?<![\w.:])%s\b(?!\s*:(?!:))'%n)
        # assignments first: `n = expr;`
        asg=re.compile(r'(?m)^(\s*)%s =\s+([^;]*?);'%n,re.S)
        out=asg.sub(lambda m:'%s%s.set(%s);'%(m.group(1),n,m.group(2)),out)
        out=re.sub(r'(?m)^(\s*)%s (\+|-|\*|/|%%|\||&|\^|<<|>>)=\s+([^;]*?);'%n,lambda m:'%s%s.set(%s.get() %s %s);'%(m.group(1),n,n,m.group(2),m.group(3)),out,flags=re.S)
        mask=strip_lits(out)
        res=[];last=0
        for m in rx.finditer(mask):
            s,e=m.span()
            seg=out[e:e+5]
            if out[e:].startswith('.set(') or out[e:].startswith('.get()'): continue
            if 'static mut' in out[max(0,s-12):s] or 'static' in out[max(0,s-8):s]: continue
            res.append((s,e))
        for s,e in reversed(res):
            out=out[:s]+n+'.get()'+out[e:]
    return out
tot=0
taken=set(re.findall(r'&(?:raw (?:mut|const)|mut) (\w+)\b',t))
# module-level
mod_names=[];
for m in decl.finditer(t):
    if m.group(1)=='' : mod_names.append(m.group(4))
def newdecl(m):
    ind,nm,pub,n,ty,init=m.groups()
    return '%s%sstatic %s: crate::src::global::Global<%s> = crate::src::global::Global::<%s>::new(%s);\n'%(ind,(pub or ''),n,ty,ty,init)
# local: process per fn body
fnrx=re.compile(r'^((?:pub )?(?:unsafe )?(?:extern "C" )?fn \w+\(.*?^\}\n)',re.M|re.S)
def per_fn(m):
    body=m.group(1)
    names=[d.group(4) for d in decl.finditer(body) if d.group(1)!='' and d.group(4) not in taken]
    if not names: return body
    body=convert(body,names)
    return decl.sub(lambda d:newdecl(d) if d.group(1)!='' and d.group(4) not in taken else d.group(0),body)
t=fnrx.sub(per_fn,t)
names=[m.group(4) for m in decl.finditer(t) if m.group(1)=='' and m.group(4) not in taken]
t=convert(t,names)
t=decl.sub(lambda d:newdecl(d) if (d.group(1)!='' or d.group(4) in names) and d.group(4) not in taken else d.group(0),t)
open(p,'w').write(t); print('module scalars',len(names))

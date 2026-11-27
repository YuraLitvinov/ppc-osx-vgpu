# printf-style logging -> Rust format_args!, so no C varargs at the call site.
import re,sys
p=sys.argv[1]; t=open(p).read()
def bal(s,i):
    d=0;q=None
    j=i
    while j<len(s):
        c=s[j]
        if q:
            if c=='\\': j+=1
            elif c==q: q=None
        elif c=='"': q='"'
        elif c=='(' or c=='[' or c=='{': d+=1
        elif c==')' or c==']' or c=='}':
            d-=1
            if d==0: return j+1
        j+=1
    raise ValueError
def split_args(s):
    out=[];d=0;q=None;cur='';j=0
    while j<len(s):
        c=s[j]
        if q:
            cur+=c
            if c=='\\': cur+=s[j+1]; j+=1
            elif c==q: q=None
        else:
            if c=='"': q='"'; cur+=c
            elif c in '([{': d+=1; cur+=c
            elif c in ')]}': d-=1; cur+=c
            elif c==',' and d==0: out.append(cur.strip()); cur=''
            else: cur+=c
        j+=1
    if cur.strip(): out.append(cur.strip())
    return out
LIT=re.compile(r'^b"((?:[^"\\]|\\.)*)\\0"\s+as\s+\*const\s+u8\s+as\s+\*const\s+(?:::core::ffi::)?c_char$',re.S)
SPEC=re.compile(r'%([-+ #0]*)(\d*)(?:\.(\d+))?(hh|h|ll|l|z|j|t|L)?([diuxXscfp%])')
def utf8_fix(f):
    def r(m):
        b=bytes(int(x,16) for x in re.findall(r'\\x([0-9A-Fa-f]{2})',m.group(0)))
        return b.decode('utf-8','replace')
    return re.sub(r'(?:\\x[89A-Fa-f][0-9A-Fa-f])+',r,f)
def conv_fmt(fmt,args):
    fmt=utf8_fix(fmt)
    out='';ai=0;newargs=[]
    pos=0
    for m in SPEC.finditer(fmt):
        out+=fmt[pos:m.start()].replace('{','{{').replace('}','}}'); pos=m.end()
        flags,width,prec,ln,cv=m.groups()
        if cv=='%': out+='%'; continue
        if ai>=len(args): raise ValueError('args')
        a=args[ai]; ai+=1
        spec=''
        if '-' in flags: spec+='<'
        if '+' in flags: spec+='+'
        if '#' in flags and cv in 'xX': spec+='#'
        if '0' in flags and '-' not in flags: spec+='0'
        spec+=width or ''
        if prec: spec+='.'+prec
        wide= ln in ('l','ll','z','j','t')
        if cv in 'di': ty='i64' if wide else 'i32'; na='((%s) as %s)'%(a,ty); tail=''
        elif cv=='u': ty='u64' if wide else 'u32'; na='((%s) as %s)'%(a,ty); tail=''
        elif cv in 'xX': ty='u64' if wide else 'u32'; na='((%s) as %s)'%(a,ty); tail=cv if cv=='X' else 'x'
        elif cv=='c': na='((%s) as u8 as char)'%a; tail=''
        elif cv=='f': na='((%s) as f64)'%a; tail=''
        elif cv=='s':
            lm=LIT.match(a)
            if lm: out+= lm.group(1).replace('{','{{').replace('}','}}'); continue
            na='crate::src::qemu::cstr(%s)'%a; tail=''
        elif cv=='p': na='(%s)'%a; tail='p'
        out+='{:%s%s}'%(spec,tail) if (spec or tail) else '{}'
        newargs.append(na)
    out+=fmt[pos:].replace('{','{{').replace('}','}}')
    if ai!=len(args): raise ValueError('extra args')
    return out,newargs
HEADS=[(r'fprintf\(\s*stderr\s*,\s*','eprint!',0),
       (r'gpu_debug_log\(\s*','crate::src::logs::debug(format_args!',0),
       (r'seq_log\(\s*','crate::src::logs::seq(format_args!',0),
       (r'blit_path_log\(\s*','crate::src::logs::blit_path(format_args!',1),
       (r'qemu_log\(\s*','crate::src::logs::qemu(format_args!',0)]
tot=0;skip=0
for head,rep,pre in HEADS:
    rx=re.compile(r'(?<![\w.])'+head)
    out=[];i=0
    while True:
        m=rx.search(t,i)
        if not m: out.append(t[i:]); break
        st=t.index('(',m.start()); en=bal(t,st)
        args=split_args(t[st+1:en-1])
        if head.startswith('fprintf'): args=args[1:]
        try:
            pa=args[:pre]; fa=args[pre]; la=args[pre+1:]
            lm=LIT.match(fa)
            if not lm: raise ValueError('nolit')
            f,na=conv_fmt(lm.group(1),la)
            if head.startswith('fprintf'): call='crate::src::logs::err(format_args!("%s"%s))'%(f,''.join(', '+x for x in na))
            elif head.startswith('blit'):
                call='crate::src::logs::blit_path(%s, format_args!("%s"%s))'%(pa[0],f,''.join(', '+x for x in na))
            else:
                call='%s("%s"%s))'%(rep,f,''.join(', '+x for x in na))
            out.append(t[i:m.start()]+call); i=en; tot+=1
        except Exception as e:
            out.append(t[i:en]); i=en; skip+=1
    t=''.join(out)
open(p,'w').write(t); print('converted',tot,'skipped',skip)

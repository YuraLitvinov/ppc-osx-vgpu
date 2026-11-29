# Makes c2rust's dev_ns.rs build on stable Rust (no nightly features).
import re,sys
p=sys.argv[1]; t=open(p).read()
# 1. extern types -> opaque structs
names=re.findall(r'^\s+pub type (\w+);\n',t,re.M)
t=re.sub(r'^\s+pub type \w+;\n','',t,flags=re.M)
t+='\n'+''.join('#[repr(C)]\npub struct %s { _p: [u8; 0] }\n'%n for n in names)
# 2. atomics (balanced-paren argument parsing)
def args_of(t,i):
    d=0;j=i;parts=[];c=i
    while True:
        ch=t[j]
        if ch in '([': d+=1
        elif ch in ')]':
            d-=1
            if d==0: parts.append(t[c+1:j]); return parts,j
        elif ch==',' and d==1: parts.append(t[c+1:j]); c=j
        j+=1
AT='::core::sync::atomic::'
for fn in ('atomic_load_relaxed','atomic_store_relaxed'):
    key='::core::intrinsics::'+fn
    while key in t:
        i=t.index(key); o=i+len(key)
        parts,j=args_of(t,o)
        ptr='(%s as *const %sAtomicU32)'%(parts[0].strip(),AT)
        if fn.startswith('atomic_load'):
            rep='(*%s).load(%sOrdering::Relaxed)'%(ptr,AT)
        else:
            rep='(*%s).store(%s, %sOrdering::Relaxed)'%(ptr,parts[1].strip(),AT)
        t=t[:i]+rep+t[j+1:]
# 3. thread-local current_cpu -> C accessor
t=t.replace('    #[thread_local]\n    static mut current_cpu: *mut CPUState;\n','    fn shim_current_cpu() -> *mut CPUState;\n')
t=re.sub(r'\bcurrent_cpu\b(?!\()',  'shim_current_cpu()',t)
t=t.replace('fn shim_current_cpu()() -> *mut CPUState;','fn shim_current_cpu() -> *mut CPUState;')
# 4. variadic definitions move to C: drop bodies, declare as extern
for n in ('seq_log','gpu_debug_log','blit_path_log'):
    m=re.search(r'(#\[no_mangle\]\n)?pub unsafe extern "C" fn %s\('%n,t)
    if not m: continue
    i=m.start(); j=t.index('\n}\n',i)+3
    t=t[:i]+t[j:]
ext='''    fn seq_log(fmt: *const ::core::ffi::c_char, ...);
    fn gpu_debug_log(fmt: *const ::core::ffi::c_char, ...);
    fn blit_path_log(path: *const ::core::ffi::c_char, fmt: *const ::core::ffi::c_char, ...);
'''
t=t.replace('extern "C" {\n','extern "C" {\n'+ext,1)
# 5. c2rust drops __attribute__((constructor)); type_init() relies on it.
t+='''
#[used]
#[cfg_attr(target_os = "linux", link_section = ".init_array")]
static TYPE_INIT_CTOR: unsafe extern "C" fn() = do_qemu_init_ppc_mac_gpu_register_types;
'''
open(p,'w').write(t)

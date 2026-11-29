import json,re,shlex,subprocess,sys
cc=json.load(open('cc.json'))[0]
argv=shlex.split(cc['command'])
out=[];i=0
while i<len(argv):
    a=argv[i]
    if a in('-o','-MQ','-MF'): i+=2; continue
    if a in('-MD','-c','-fdiagnostics-color=auto'): i+=1; continue
    out.append(a); i+=1
out=[a for a in out if not a.startswith(('-fno-link-libatomic','-fzero-init','-fzero-call','-Wno','-W')) ]
out=[a for a in out if a!='../../hw/display/ppc_mac_gpu.c']
cmd=out+['-E','-DC2RUST','-P' if False else '-fno-diagnostics-color','../../hw/display/ppc_mac_gpu.c']
r=subprocess.run(cmd,cwd=cc['directory'],capture_output=True,text=True)
if r.returncode: print(r.stderr[:2000]); sys.exit(1)
src=r.stdout.split('\n')
keep=lambda f: 'hw/display/' in f or f.endswith('ppc_mac_gpu.c')
cur='';res=[];buf=[];depth=0;stmt_start_file=''
text='';
# tokenise by char, tracking linemarkers only at line starts
res=[]; i=0; stubs=[]
lines=src
pending=''   # text of current top-level statement
pfile=''
for ln in lines:
    m=re.match(r'# (\d+) "([^"]*)"',ln)
    if m and depth==0:
        cur=m.group(2); res.append(ln); continue
    if m: res.append(ln); continue
    res.append(None)  # placeholder; handled below
    res.pop()
    # char scan
    j=0;outln=''
    while j<len(ln):
        c=ln[j]
        if c in '"\'':
            k=j+1
            while k<len(ln) and ln[k]!=c:
                k+=2 if ln[k]=='\\' else 1
            lit=ln[j:k+1]
            if depth==0:
                pending+=lit; outln+=lit
            elif not skip: outln+=lit
            j=k+1; continue
        if depth==0:
            if not pending.strip(): pfile=cur
            if c=='{':
                head=pending
                h2=head
                for _ in range(4):
                    h2=re.sub(r'__attribute__\s*\(\((?:[^()]|\([^()]*\))*\)\)|__(?:asm|alignof)__?\s*\([^()]*\)|_Alignas\s*\([^()]*\)','',h2)
                isfunc=('(' in h2 and ')' in h2 and '=' not in h2)
                if isfunc and not keep(pfile):
                    # begin skipping body
                    depth=1; skip=True
                    nm=re.findall(r'(\w+)\s*\(',h2)[0]
                    decl=re.sub(r'\s+',' ',re.sub(r'#\s*pragma GCC diagnostic (?:push|pop|ignored "[^"]*")','',re.sub(r'\b(static|inline|extern)\b','',h2))).strip()
                    if 'glib' in pfile or not pfile.startswith('/usr/'): stubs.append((nm,decl))
                    outln+=' __asm__("shim_%s");'%nm
                    pending=''; j+=1; continue
                depth=1; skip=False; pending+=c; outln+=c; j+=1; continue
            pending+=c; outln+=c
            if c==';': pending=''
        else:
            if c=='{': depth+=1
            elif c=='}': depth-=1
            if depth==0:
                if not skip: outln+=c
                pending=''; j+=1; continue
            if not skip: outln+=c
        j+=1
    if depth==0: pending+=' '
    res.append(outln)
txt='\n'.join(res)
txt=re.sub(r'\bstatic\s+inline\b','extern',txt)
open('dev.c','w').write(txt)
open('stubs.txt','w').write('\n'.join('%s\t%s'%x for x in stubs)+'\n')
print(len(txt.split('\n')),'lines')

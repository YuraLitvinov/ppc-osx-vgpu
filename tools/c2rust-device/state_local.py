# `let s: *mut PPCMacGPUState = X;` at a callback boundary -> `let s = &mut *(X);`
import re,sys
p=sys.argv[1]; t=open(p).read()
fn=re.compile(r'^((?:pub )?(?:unsafe )?(?:extern "C" )?fn (\w+)\([^)]*\)[^{]*\{\n)(.*?)^\}\n',re.M|re.S)
n=0
def conv(m):
    global n
    body=m.group(3)
    mm=re.search(r'let (?:mut )?s: \*mut PPCMacGPUState =\s*(.*?);\n',body,re.S)
    if not mm: return m.group(0)
    body=body.replace(mm.group(0),'let s: &mut PPCMacGPUState = &mut *(%s);\n'%mm.group(1),1)
    body=re.sub(r'\(\*s\)','s',body)
    n+=1
    return m.group(1)+body+'}\n'
t=fn.sub(conv,t); open(p,'w').write(t); print('converted',n)

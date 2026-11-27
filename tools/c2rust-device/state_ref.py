# Turn `p: *mut PPCMacGPUState` parameters into `p: &mut PPCMacGPUState`
# and `(*p).x` into `p.x` inside those functions.
import re,sys
p=sys.argv[1]; t=open(p).read()
fn=re.compile(r'^((?:pub )?(?:unsafe )?extern "C" fn \w+\()([^)]*)(\)[^{]*\{\n)(.*?)^\}\n',re.M|re.S)
cnt=0
def conv(m):
    global cnt
    head,args,tail,body=m.groups()
    names=re.findall(r'(?:mut )?(\w+): \*mut PPCMacGPUState',args)
    if not names: return m.group(0)
    for n in names:
        args=re.sub(r'(?:mut )?%s: \*mut PPCMacGPUState'%n,'%s: &mut PPCMacGPUState'%n,args)
        body=re.sub(r'\(\*%s\)'%n,n,body)
    cnt+=1
    return head+args+tail+body+'}\n'
t=fn.sub(conv,t)
open(p,'w').write(t); print('converted',cnt)

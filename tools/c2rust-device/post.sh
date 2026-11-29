sed -i -E 's/\b_Float32x\b/double/g;s/\b_Float64x\b/long double/g;s/\b_Float128\b/long double/g;s/\b_Float32\b/float/g;s/\b_Float64\b/double/g' dev.c
python3 - <<'P'
import re
t=open('dev.c').read()
t=re.sub(r'__malloc__\s*\([^()]*\)','__malloc__',t)
open('dev.c','w').write(t)
P

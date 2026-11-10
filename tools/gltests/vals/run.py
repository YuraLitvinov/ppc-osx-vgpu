#!/usr/bin/env python3
"""Run gltv on the host (Xvfb, the oracle) and in the running x86 guest, and diff the value lines.
  DEB_WORK=vm/x86-test-deb SSH_PORT=2231 tools/gltests/vals/run.py [--runs N] [test ...]
The guest needs X running on :0 on the Radeon (tools/debian-guest.sh setup-x, then startx as user).
Each test runs N times in the guest (default 2) so first-run-after-boot differences show up."""
import os, subprocess, sys, tempfile
here = os.path.dirname(os.path.abspath(__file__))
repo = os.path.abspath(os.path.join(here, "../../.."))
guest = os.path.join(repo, "tools/debian-guest.sh")
args = sys.argv[1:]
runs = 2
if args[:1] == ["--runs"]:
    runs = int(args[1]); args = args[2:]
tests = " ".join(args)
tmp = tempfile.mkdtemp()
src = os.path.join(here, "gltv.c")

def sh(cmd, **kw):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True, **kw)

# host
exe = os.path.join(tmp, "gltv")
r = sh(f"gcc -O1 -o {exe} {src} -lGL -lX11")
if r.returncode: sys.exit(r.stderr)
xv = subprocess.Popen(["Xvfb", ":79", "-screen", "0", "800x600x24"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
import time; time.sleep(1.5)
try:
    r = sh(f"DISPLAY=:79 {exe} {tests}")
finally:
    xv.terminate()
if r.returncode: sys.exit("host run failed: " + r.stderr)
host = r.stdout.splitlines()
open(os.path.join(tmp, "host.out"), "w").write(r.stdout)

# guest
sh(f"{guest} ssh 'cat > /tmp/gltv.c' < {src}")
r = sh(f"{guest} ssh 'gcc -O1 -o /tmp/gltv /tmp/gltv.c -lGL -lX11'")
if r.returncode: sys.exit("guest build failed: " + r.stderr + r.stdout)
outs = []
for i in range(runs):
    r = sh(f"{guest} ssh 'DISPLAY=:0 /tmp/gltv {tests}'")
    if r.returncode: sys.exit(f"guest run {i+1} failed: {r.stderr}{r.stdout}")
    outs.append(r.stdout.splitlines())
    open(os.path.join(tmp, f"guest{i+1}.out"), "w").write(r.stdout)

def cmp(a, b, label):
    da = dict(l.split(" = ", 1) for l in a if " = " in l)
    db = dict(l.split(" = ", 1) for l in b if " = " in l)
    keys = [k for k in da if not k.startswith("info.")]
    bad = [k for k in keys if da[k] != db.get(k)]
    print(f"{label}: {len(keys)-len(bad)}/{len(keys)} equal")
    for k in bad[:40]:
        print(f"  {k}\n    host : {da[k]}\n    guest: {db.get(k)}")
    if len(bad) > 40: print(f"  ... {len(bad)-40} more")
    return len(bad)

n = cmp(host, outs[0], "host vs guest run 1")
for i in range(1, runs):
    n += cmp(outs[0], outs[i], f"guest run 1 vs run {i+1}")
for l in outs[0]:
    if l.startswith("info."): print("guest", l)
print("outputs:", tmp)
sys.exit(1 if n else 0)

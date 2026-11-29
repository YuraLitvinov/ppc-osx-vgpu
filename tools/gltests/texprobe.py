import os, re, socket, subprocess, sys, time
W, H, ID = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3])
repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
work = os.environ.get("DEB_WORK", os.path.join(repo, "vm", "x86-test-deb"))
g = os.path.join(repo, "tools", "debian-guest.sh")
log = os.path.join(work, "qemu-boot.out")
n0 = len(open(log, errors="replace").read().splitlines())
subprocess.run([g, "ssh", "pkill texmap; (DISPLAY=:0 nohup /tmp/texmap %d %d %d > /tmp/m.out 2>&1 &); sleep 4" % (W, H, ID)], capture_output=True)
off = 0xe08e4008
addr = off & ~0x1F
c = socket.socket(socket.AF_UNIX); c.connect(os.path.join(work, "mon.sock")); c.settimeout(0.5)
def cmd(s, t=0.5):
    c.sendall((s + "\n").encode()); time.sleep(t); out = b""
    try:
        while True:
            d = c.recv(65536)
            if not d: break
            out += d
    except Exception: pass
    return out.decode("latin1").replace("\r", "")
cmd("")
r = cmd("xp /1024xw 0x%x" % addr, 1.5)
words = []
for l in r.split("\n"):
    mm = re.match(r"\s*[0-9a-f]+:\s*((?:0x[0-9a-f]{8}\s*)+)", l)
    if mm: words += [int(x, 16) for x in mm.group(1).split()]
pos = {}
for i, w in enumerate(words):
    b = w.to_bytes(4, "little")        # memory bytes: B,G,R,A for an A8R8G8B8 dword
    r_, g_, b_, a_ = b[3], b[2], b[1], b[0]
    if b_ == ID and a_ == 255 and (r_ - 1) % 8 == 0 and (g_ - 1) % 8 == 0:
        pos.setdefault(((r_ - 1) // 8, (g_ - 1) // 8), i * 4)
print("found %d of %d texels" % (len(pos), W * H))
for y in range(min(H, 4)):
    print("  row %d byte offsets of x=0..3:" % y, [pos.get((x, y)) for x in range(min(W, 4))])

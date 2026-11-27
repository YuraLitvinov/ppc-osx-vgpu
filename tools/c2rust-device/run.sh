set -e
cd "$(dirname "$0")"
python3 prep.py >/dev/null && bash post.sh
sed -E '/^# [0-9]+ "/d;s/^static //' dev.c > dev_ns.c
gcc -fsyntax-only -w dev_ns.c
rm -rf out5; c2rust transpile db3/compile_commands.json -o "$PWD/out5" -e > run5.log 2>&1
(cd out5 && cargo check 2>&1 | grep -E '^error|warning: .out5. \(lib\)|Finished' )

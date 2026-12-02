#!/bin/sh
# Golden screenshot tests: render known positions headless and compare byte-for-byte.
# usage: sh tests/golden.sh check|update
# Note: floating-point results can differ between compilers/CPUs, so goldens are
# per-platform; regenerate with `make golden` on a new platform after checking by eye.
set -e
mode=${1:-check}
bin=./bin/crawler-headless
mkdir -p tests/out tests/golden
fail=0
while IFS='|' read -r name seed keys extra; do
    [ -z "$name" ] && continue
    case "$name" in \#*) continue;; esac
    case "$name" in gen_*) tm="";; *) tm="--testmap";; esac   # gen_* shots use generated levels
    $bin $tm $extra --seed "$seed" --keys "$keys" --shot "tests/out/$name.ppm"
    if [ "$mode" = update ]; then
        cp "tests/out/$name.ppm" "tests/golden/$name.ppm"; echo "updated $name"
    elif cmp -s "tests/out/$name.ppm" "tests/golden/$name.ppm"; then
        echo "ok   $name"
    else
        echo "FAIL $name (see tests/out/$name.ppm)"; fail=1
    fi
done < tests/shots.txt
exit $fail

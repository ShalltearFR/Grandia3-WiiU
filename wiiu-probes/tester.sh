#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
for f in tools/gen_wiiu_*_probe.py; do python3 -B "$f"; done
for f in tools/gen_wiiu_*_probe.py; do python3 -B "$f" --check; done
cat > "$tmp/main.c" <<'C'
#include <stdio.h>
#define CHECK(fn) do {extern unsigned g3_ee_##fn##_selftest(void); unsigned errors=g3_ee_##fn##_selftest(); printf("%s %s\n",#fn,errors?"FAIL":"PASS"); failed|=errors;} while(0)
int main(void){
    unsigned failed=0;
    CHECK(portable); CHECK(scalar); CHECK(flow); CHECK(fpu); CHECK(vu0); CHECK(vu0_mem);
    return failed!=0;
}
C
gcc -std=c11 -O2 -Wall -Wextra -Werror -ffp-contract=off -fno-fast-math -Iruntime/include "$tmp/main.c" runtime/wiiu/ee_*.c -lm -o "$tmp/ee"
"$tmp/ee"
mkdir "$tmp/whb" "$tmp/gx2"
touch "$tmp/whb/gfx.h" "$tmp/gx2/mem.h" "$tmp/gx2/surface.h"
gcc -std=c11 -O1 -I"$tmp" -Iruntime/include -Iruntime/wiiu tools/test_wiiu_gx2.c -o "$tmp/gx2_test"
"$tmp/gx2_test"

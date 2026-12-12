#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -Iruntime/include \
    runtime/wiiu/host_test.c runtime/wiiu/iop_probe.c -o "$work/test"
"$work/test"

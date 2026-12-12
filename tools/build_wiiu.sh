#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if command -v powerpc-eabi-cmake >/dev/null 2>&1; then
    cmake=powerpc-eabi-cmake
elif [[ -x ${DEVKITPRO:-/opt/devkitpro}/portlibs/wiiu/bin/powerpc-eabi-cmake ]]; then
    cmake=${DEVKITPRO:-/opt/devkitpro}/portlibs/wiiu/bin/powerpc-eabi-cmake
else
    echo 'WUT CMake wrapper not found. Install devkitPro wiiu-dev and source its environment.' >&2
    exit 1
fi
"$cmake" -S runtime/wiiu -B build/wiiu-probe -DCMAKE_BUILD_TYPE=Release
cmake --build build/wiiu-probe --parallel
find build/wiiu-probe -type f \( -name '*.rpx' -o -name '*.wuhb' \) -print

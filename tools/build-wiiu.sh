#!/usr/bin/env bash
# Build Kasumi.wuhb for the Wii U (any bash with CMake). Needs devkitPro's
# wiiu-dev, wiiu-curl, wiiu-sdl2, ppc-libopus, ppc-freetype and ppc-libpng.
# First time: tools/build-transport-wiiu.sh and tools/build-aecm-wiiu.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
"$DEVKITPRO/portlibs/wiiu/bin/powerpc-eabi-cmake" -S wiiu -B build-wiiu -G 'Unix Makefiles' \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-wiiu -j8
cp build-wiiu/Kasumi.wuhb Kasumi.wuhb
echo "built Kasumi.wuhb"

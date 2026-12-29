#!/usr/bin/env bash
# The Wii U's build of WebRTC's mobile echo canceller (see build-aecm.sh)
# into build-aecm-wiiu/libaecm.a. Run once; wiiu/CMakeLists.txt links it.
set -euo pipefail
cd "$(dirname "$0")/.."
bin="${DEVKITPRO:-/opt/devkitpro}/devkitPPC/bin"
src=vendor/webrtc-aecm
out=build-aecm-wiiu
mkdir -p "$out/obj"
rm -f "$out"/obj/*.o "$out/libaecm.a"
flags="-O2 -g -ffunction-sections -fdata-sections -mcpu=750 -meabi -mhard-float -D__WIIU__ -I$src"
for file in $(find "$src" -name '*.c'); do
    "$bin/powerpc-eabi-gcc" $flags -std=gnu11 -c "$file" -o "$out/obj/$(basename "${file%.c}").o"
done
for file in $(find "$src" -name '*.cpp'); do
    "$bin/powerpc-eabi-g++" $flags -std=gnu++17 -fno-exceptions -fno-rtti -c "$file" \
        -o "$out/obj/$(basename "${file%.cpp}").o"
done
"$bin/powerpc-eabi-ar" rcs "$out/libaecm.a" "$out"/obj/*.o
echo "built $out/libaecm.a"

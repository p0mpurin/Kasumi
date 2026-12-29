#!/usr/bin/env bash
# The Wii U's transport: mbedTLS (DTLS), libsrtp and libpeer, the same
# vendored sources as tools/build-transport.sh, into build-transport-wiiu/.
# Run once (any bash with CMake and devkitPro's wiiu-dev and wiiu-curl); the
# Wii U build (wiiu/CMakeLists.txt) links the result.
set -euo pipefail
cd "$(dirname "$0")/.."
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
bin="$DEVKITPRO/devkitPPC/bin"
out=build-transport-wiiu
"$DEVKITPRO/portlibs/wiiu/bin/powerpc-eabi-cmake" -S transport -B "$out" -G 'Unix Makefiles' \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build "$out" -j4
mkdir -p "$out/dist"
# As on the 3DS, the portlibs' curl brings its own mbedTLS: this one's symbols
# are renamed so the two never mix. mbedtls_hardware_poll is not defined here,
# so it keeps its name and both take entropy from source/wiiu/random.c.
"$bin/powerpc-eabi-nm" -g --defined-only "$out"/mbedtls/library/libmbed*.a |
  awk 'NF == 3 && ($3 ~ /^mbedtls_/ || $3 ~ /^psa_/ || $3 ~ /^mbedcrypto_/) {print $3 " onow_" $3}' |
  sort -u > "$out/crypto-symbols.txt"
for lib in mbedtls mbedx509 mbedcrypto; do
  "$bin/powerpc-eabi-objcopy" --redefine-syms="$out/crypto-symbols.txt" \
    "$out/mbedtls/library/lib$lib.a" "$out/dist/libonow_$lib.a"
done
"$bin/powerpc-eabi-objcopy" --redefine-syms="$out/crypto-symbols.txt" "$out/libpeer.a" "$out/dist/libpeer.a"
cp "$out/srtp/libsrtp2.a" "$out/dist/libsrtp2.a"
# curl's mbedTLS takes its entropy from srand(clock). Weakened here, that
# function gives way to random.c's; the copy must be linked before the
# portlibs' own.
"$bin/powerpc-eabi-objcopy" --weaken-symbol=mbedtls_hardware_poll \
  "$DEVKITPRO/portlibs/wiiu/lib/libmbedcrypto.a" "$out/dist/libkasumi_mbedcrypto.a"
echo "built $out/dist"

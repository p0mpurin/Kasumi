#!/bin/sh
# Builds and runs the Steam Link wire test on Linux or macOS (the .cmd is for
# Windows): tools/test-steam-video.sh
set -e
cd "$(dirname "$0")/.."
mkdir -p build-host
${CC:-cc} -std=gnu11 -O2 -Wall -Wextra -D_GNU_SOURCE -Iinclude -Ivendor/mbedtls/include \
    source/steam_proto.c source/steam_crypto.c tests/steam_video_test.c vendor/mbedtls/library/*.c \
    ${CFLAGS} -o build-host/steam_video_test
build-host/steam_video_test

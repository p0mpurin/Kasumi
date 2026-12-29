#!/bin/sh
# Input through a simulated Wi-Fi freeze. Needs gcc or clang (Linux, macOS,
# WSL): sh tests/run_input_tests.sh
set -e
cd "$(dirname "$0")/.."
mkdir -p build-host/include/srtp2
cp vendor/libsrtp/include/*.h vendor/libsrtp/crypto/include/*.h build-host/include/srtp2/
CC=${CC:-cc}
$CC -std=gnu11 -O1 -Wall -Wextra -Iinclude tests/steam_input_test.c source/steam_proto.c -o build-host/steam_input_test
build-host/steam_input_test
$CC -std=gnu11 -O1 -w -D__BYTE_ORDER=1234 -DCONFIG_USE_USRSCTP=0 -DCONFIG_MBEDTLS_2_X=1 -DLOG_LEVEL=-1 \
    -Ivendor/libpeer/src -Ivendor/mbedtls/include -Ibuild-host/include \
    tests/sctp_input_test.c -o build-host/sctp_input_test
build-host/sctp_input_test

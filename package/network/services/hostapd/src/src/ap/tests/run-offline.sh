#!/bin/sh
set -eu
repo=$(CDPATH= cd -- "$(dirname -- "$0")/../../../../../../../.." && pwd)
cd "$repo"
out=${PWL_TEST_OUT:-/tmp/pwl-ap-offline}
base=${HOSTAPD_BASE_SRC:-$repo/build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src}
src=$repo/package/network/services/hostapd/src/src
mkdir -p "$out"
make -j64 -f "$src/ap/tests/Makefile" SRC="$src" BASE="$base" OUT="$out" \
 CC="${CC:-gcc}" EXTRA_CFLAGS="${PWL_TEST_CFLAGS:-}"
"$out/protocol-test"
"$out/integration-test"

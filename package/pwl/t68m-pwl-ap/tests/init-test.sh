#!/bin/sh
set -eu
pkg=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$pkg/files/t68m-pwl-ap.init"
tmp=$(mktemp -d)
trap 'rm -r "$tmp"' EXIT HUP INT TERM
logger() { :; }
sleep() { :; }
is_pwl_ap() { return 0; }
prepare_ap_interface() { prepared=$((prepared+1)); }
procd_open_instance() { instances=$((instances+1)); }
procd_set_param() { printf '%s\n' "$*" >> "$tmp/procd"; }
procd_close_instance() { :; }
PWL_UKEY_WAIT_SECONDS=2
PWL_HOSTAPD_CONF=$tmp/hostapd
PWL_DHCP_CONF=$tmp/dhcp
printf 'test\n' > "$PWL_HOSTAPD_CONF"
printf 'test\n' > "$PWL_DHCP_CONF"
for device in "$tmp/missing" "$tmp/hostapd" "$tmp"; do
    prepared=0 instances=0
    PWL_UKEY_DEVICE=$device
    if start_service; then printf 'FAIL accepted non-character device\n'; exit 1; fi
    [ "$prepared" = 0 ] && [ "$instances" = 0 ]
done
# /dev/null is only an offline stand-in to exercise the character-device gate.
prepared=0 instances=0
PWL_UKEY_DEVICE=/dev/null
start_service
[ "$prepared" = 1 ] && [ "$instances" = 2 ]
rg -q '^env PWL_UKEY_MODE=real PWL_UKEY_DEVICE=/dev/null$' "$tmp/procd"
rg -q '^PWL_UKEY_DEVICE="/dev/sg0"$' "$pkg/files/t68m-pwl-ap.init"
printf 'init-test: missing/regular/directory fail closed; character device and real environment passed\n'

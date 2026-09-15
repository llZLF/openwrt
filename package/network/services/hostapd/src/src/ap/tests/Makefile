# Native tests use OpenWrt's prepared upstream headers after local overlay headers.
SRC ?= $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../..)
OUT ?= /tmp/pwl-ap-offline
BASE ?= $(CURDIR)/build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src
CC ?= gcc
CFLAGS := -O1 -g -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -ffunction-sections -fdata-sections $(EXTRA_CFLAGS)
CPPFLAGS := -DPWL_FIXED_TEST_MODE=0 -DCONFIG_MY_KEY_MGMT \
 -I$(SRC) -I$(SRC)/utils -I$(SRC)/ap -I$(SRC)/crypto \
 -I$(BASE) -I$(BASE)/utils -I$(BASE)/ap -I$(BASE)/crypto
.PHONY: all
all: $(OUT)/protocol-test $(OUT)/integration-test
$(OUT):
	mkdir -p $@
$(OUT)/protocol-test: $(SRC)/ap/tests/pwl_ap_protocol_test.c $(SRC)/ap/pwl_ap_protocol.h | $(OUT)
	$(CC) $(CFLAGS) $< -o $@
$(OUT)/integration-test: $(SRC)/ap/tests/pwl_ap_integration_test.c $(SRC)/ap/hostapd.c $(SRC)/ap/sta_info.h $(SRC)/ap/pwl_parse_data.c $(SRC)/ap/pwl_ap_protocol.h | $(OUT)
	$(CC) $(CFLAGS) $(CPPFLAGS) $< -Wl,--gc-sections -o $@

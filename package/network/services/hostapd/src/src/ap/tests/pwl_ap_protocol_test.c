#include <stdio.h>
#include <string.h>

#include "../pwl_ap_protocol.h"

static unsigned int checks;
static unsigned int failures;

#define CHECK(expr) do { \
	checks++; \
	if (!(expr)) { \
		fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); \
		failures++; \
	} \
} while (0)

static const uint8_t beacon_rsne[] = {
	0x30, 0x1a, 0x01, 0x00,
	0x00, 0xe0, 0xfc, 0x01,
	0x01, 0x00, 0x00, 0xe0, 0xfc, 0x01,
	0x01, 0x00, 0x00, 0xe0, 0xfc, 0x01,
	0xc0, 0x00, 0x00, 0x00,
	0x00, 0xe0, 0xfc, 0x00
};

static void test_beacon_rsne(void)
{
	struct pwl_ap_rsne_fields fields = { 0 };
	uint8_t out[PWL_AP_MAX_RSNE_LEN];
	size_t out_len = 0;

	CHECK(sizeof(beacon_rsne) == 28);
	CHECK(pwl_ap_parse_msg1_stdie(beacon_rsne, sizeof(beacon_rsne),
				      &fields) == 0);
	CHECK(fields.group_cipher == 1);
	CHECK(fields.selected_cipher == 1);
	CHECK(fields.selected_akm == 1);
	CHECK(fields.rsn_capabilities == 0x00c0);
	CHECK(fields.group_mgmt_cipher_present == 1);
	CHECK(fields.pmkid_list_len == 0);
	CHECK(pwl_ap_build_msg2_rsne(&fields, NULL, 0, out, sizeof(out),
				     &out_len) == 0);
	CHECK(out_len == sizeof(beacon_rsne));
	CHECK(memcmp(out, beacon_rsne, out_len) == 0);
}

static void test_pmkid_boundaries(void)
{
	struct pwl_ap_rsne_fields fields = { 0 };
	struct pwl_ap_rsne_fields parsed = { 0 };
	uint8_t pmkids[PWL_AP_MAX_PMKID_LIST_LEN];
	uint8_t out[PWL_AP_MAX_RSNE_LEN];
	size_t out_len = 0;
	size_t i;

	CHECK(pwl_ap_parse_rsne(beacon_rsne, sizeof(beacon_rsne), &fields) == 0);
	for (i = 0; i < sizeof(pmkids); i++)
		pmkids[i] = (uint8_t) i;
	CHECK(pwl_ap_build_msg2_rsne(&fields, pmkids, PWL_AP_PMKID_LEN,
				     out, sizeof(out), &out_len) == 0);
	CHECK(pwl_ap_parse_rsne(out, out_len, &parsed) == 0);
	CHECK(parsed.pmkid_list_len == PWL_AP_PMKID_LEN);
	CHECK(memcmp(parsed.pmkid_list, pmkids, PWL_AP_PMKID_LEN) == 0);

	CHECK(pwl_ap_build_msg2_rsne(&fields, pmkids, sizeof(pmkids),
				     out, sizeof(out), &out_len) == 0);
	CHECK(out_len == 252);
	memset(&parsed, 0, sizeof(parsed));
	CHECK(pwl_ap_parse_rsne(out, out_len, &parsed) == 0);
	CHECK(parsed.pmkid_list_len == sizeof(pmkids));
	CHECK(memcmp(parsed.pmkid_list, pmkids, sizeof(pmkids)) == 0);
	CHECK(pwl_ap_build_msg2_rsne(&fields, pmkids, 15, out, sizeof(out),
				     &out_len) < 0);
}

static void test_rejected_rsnes(void)
{
	struct pwl_ap_rsne_fields fields = { 0 };
	uint8_t bad[sizeof(beacon_rsne) * 2];

	memcpy(bad, beacon_rsne, sizeof(beacon_rsne));
	bad[1]--;
	CHECK(pwl_ap_parse_rsne(bad, sizeof(beacon_rsne), &fields) < 0);
	memcpy(bad, beacon_rsne, sizeof(beacon_rsne));
	bad[4] = 0x01;
	CHECK(pwl_ap_parse_rsne(bad, sizeof(beacon_rsne), &fields) < 0);
	memcpy(bad, beacon_rsne, sizeof(beacon_rsne));
	bad[13] = 0x02;
	CHECK(pwl_ap_parse_rsne(bad, sizeof(beacon_rsne), &fields) < 0);
	memcpy(bad, beacon_rsne, sizeof(beacon_rsne));
	bad[19] = 0x02;
	CHECK(pwl_ap_parse_rsne(bad, sizeof(beacon_rsne), &fields) < 0);
	memcpy(bad, beacon_rsne, sizeof(beacon_rsne));
	bad[8] = 0x00;
	CHECK(pwl_ap_parse_rsne(bad, sizeof(beacon_rsne), &fields) < 0);
	memcpy(bad, beacon_rsne, sizeof(beacon_rsne));
	bad[14] = 0x02;
	CHECK(pwl_ap_parse_rsne(bad, sizeof(beacon_rsne), &fields) < 0);
	memcpy(bad, beacon_rsne, sizeof(beacon_rsne));
	bad[27] = 0x01;
	CHECK(pwl_ap_parse_rsne(bad, sizeof(beacon_rsne), &fields) < 0);
	memcpy(bad, beacon_rsne, sizeof(beacon_rsne));
	bad[1] = 0x15;
	CHECK(pwl_ap_parse_rsne(bad, 23, &fields) < 0);

	memcpy(bad, beacon_rsne, sizeof(beacon_rsne));
	memcpy(bad + sizeof(beacon_rsne), beacon_rsne, sizeof(beacon_rsne));
	CHECK(pwl_ap_parse_msg1_stdie(bad, sizeof(bad), &fields) < 0);
	memcpy(bad, beacon_rsne, sizeof(beacon_rsne));
	bad[sizeof(beacon_rsne)] = PWL_AP_TIMEOUT_INTERVAL_EID;
	bad[sizeof(beacon_rsne) + 1] = 0;
	CHECK(pwl_ap_parse_msg1_stdie(bad, sizeof(beacon_rsne) + 2,
				      &fields) < 0);
}

static void test_endian_and_ties(void)
{
	static const uint8_t expected_ties[] = {
		0x38, 0x05, 0x01, 0xe8, 0x03, 0x00, 0x00,
		0x38, 0x05, 0x02, 0x78, 0x00, 0x00, 0x00
	};
	static const uint8_t expected_u64[] = {
		0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08
	};
	uint8_t buf[16] = { 0 };
	size_t len = 0;

	pwl_ap_put_be16(buf, 0x1234);
	CHECK(buf[0] == 0x12 && buf[1] == 0x34);
	pwl_ap_put_be64(buf, UINT64_C(0x0102030405060708));
	CHECK(memcmp(buf, expected_u64, sizeof(expected_u64)) == 0);
	CHECK(pwl_ap_build_msg2_ties(1000, 120, buf, sizeof(buf), &len) == 0);
	CHECK(len == sizeof(expected_ties));
	CHECK(memcmp(buf, expected_ties, len) == 0);
}

static void test_handshake_pn(void)
{
	static const uint8_t msg1[PWL_AP_PN_LEN] = {
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1
	};
	static const uint8_t expected_msg2[PWL_AP_PN_LEN] = {
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2
	};
	static const uint8_t expected_msg3[PWL_AP_PN_LEN] = {
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3
	};
	static const uint8_t carry_input[PWL_AP_PN_LEN] = {
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff
	};
	static const uint8_t carry_expected[PWL_AP_PN_LEN] = {
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0
	};
	uint8_t overflow[PWL_AP_PN_LEN];
	uint8_t out[PWL_AP_PN_LEN];

	CHECK(pwl_ap_pn_add(msg1, 1, out) == 0);
	CHECK(memcmp(out, expected_msg2, sizeof(out)) == 0);
	CHECK(pwl_ap_pn_add(msg1, 2, out) == 0);
	CHECK(memcmp(out, expected_msg3, sizeof(out)) == 0);
	CHECK(pwl_ap_pn_add(carry_input, 1, out) == 0);
	CHECK(memcmp(out, carry_expected, sizeof(out)) == 0);
	memset(overflow, 0xff, sizeof(overflow));
	CHECK(pwl_ap_pn_add(overflow, 1, out) < 0);
	overflow[sizeof(overflow) - 1] = 0xfe;
	CHECK(pwl_ap_pn_add(overflow, 2, out) < 0);
	memcpy(out, carry_input, sizeof(out));
	CHECK(pwl_ap_pn_add(out, 1, out) == 0);
	CHECK(memcmp(out, carry_expected, sizeof(out)) == 0);
	CHECK(pwl_ap_pn_add(NULL, 1, out) < 0);
	CHECK(pwl_ap_pn_add(msg1, 1, NULL) < 0);
}

static void test_complete_rsne(void)
{
    struct pwl_ap_rsne_fields fields = { 0 };
    uint8_t bad[28], out[257]; size_t i, len;
    for (i = 0; i < sizeof(beacon_rsne); i++) {
        memcpy(bad, beacon_rsne, sizeof(bad));
        if (i >= 2) bad[1] = i - 2;
        /* Only complete zero-capabilities RSNE without group management is valid. */
        CHECK(pwl_ap_parse_rsne(bad, i, &fields) < 0);
    }
    memcpy(bad, beacon_rsne, sizeof(bad)); bad[20] = 0; bad[1] = 22;
    CHECK(pwl_ap_parse_rsne(bad, 24, &fields) == 0);
    CHECK(pwl_ap_build_msg2_rsne(&fields, NULL, 0, out, sizeof(out), &len) == 0);
    CHECK(len == 24 && out[22] == 0 && out[23] == 0);
    bad[20] = 0x40;
    CHECK(pwl_ap_parse_rsne(bad, 24, &fields) < 0);
}

int main(void)
{
	test_complete_rsne();
	test_beacon_rsne();
	test_pmkid_boundaries();
	test_rejected_rsnes();
	test_endian_and_ties();
	test_handshake_pn();
	printf("pwl_ap_protocol_test: %u checks, %u failures\n", checks, failures);
	return failures ? 1 : 0;
}

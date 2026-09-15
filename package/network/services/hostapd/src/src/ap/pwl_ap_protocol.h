#ifndef PWL_AP_PROTOCOL_H
#define PWL_AP_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#define PWL_AP_RSNE_EID 48
#define PWL_AP_TIMEOUT_INTERVAL_EID 56
#define PWL_AP_TIMEOUT_REASSOC_DEADLINE 1
#define PWL_AP_TIMEOUT_KEY_LIFETIME 2
#define PWL_AP_OUI0 0x00
#define PWL_AP_OUI1 0xe0
#define PWL_AP_OUI2 0xfc
#define PWL_AP_CIPHER_SM4_OFB_CMAC_128 1
#define PWL_AP_AKM_PWL 1
#define PWL_AP_GROUP_MGMT_TYPE 0
#define PWL_AP_RSN_CAP_MFPR 0x0040
#define PWL_AP_RSN_CAP_MFPC 0x0080
#define PWL_AP_PMKID_LEN 16
#define PWL_AP_PN_LEN 16
#define PWL_AP_MAX_RSNE_LEN 257
#define PWL_AP_MAX_PMKID_LIST_LEN 224
#define PWL_AP_MSG2_TIE_LEN 14

struct pwl_ap_rsne_fields {
	uint8_t group_cipher;
	uint8_t selected_cipher;
	uint8_t selected_akm;
	uint16_t rsn_capabilities;
	int rsn_capabilities_present;
	uint8_t group_mgmt_cipher[4];
	int group_mgmt_cipher_present;
	uint8_t pmkid_list[PWL_AP_MAX_PMKID_LIST_LEN];
	size_t pmkid_list_len;
};

static inline uint16_t pwl_ap_get_le16(const uint8_t *pos)
{
	return (uint16_t) pos[0] | ((uint16_t) pos[1] << 8);
}

static inline void pwl_ap_put_le16(uint8_t *pos, uint16_t val)
{
	pos[0] = val & 0xff;
	pos[1] = val >> 8;
}

static inline void pwl_ap_put_le32(uint8_t *pos, uint32_t val)
{
	pos[0] = val & 0xff;
	pos[1] = (val >> 8) & 0xff;
	pos[2] = (val >> 16) & 0xff;
	pos[3] = val >> 24;
}

static inline void pwl_ap_put_be16(uint8_t *pos, uint16_t val)
{
	pos[0] = val >> 8;
	pos[1] = val & 0xff;
}

static inline void pwl_ap_put_be64(uint8_t *pos, uint64_t val)
{
	unsigned int i;

	for (i = 0; i < 8; i++)
		pos[i] = (uint8_t) (val >> (56 - 8 * i));
}

static inline int
pwl_ap_pn_add(const uint8_t input[PWL_AP_PN_LEN], uint8_t delta,
	       uint8_t output[PWL_AP_PN_LEN])
{
	unsigned int carry = delta;
	int i;

	if (!input || !output)
		return -1;
	for (i = PWL_AP_PN_LEN - 1; i >= 0; i--) {
		carry += input[i];
		output[i] = (uint8_t) carry;
		carry >>= 8;
	}

	return carry ? -1 : 0;
}

static inline int pwl_ap_is_suite(const uint8_t *suite, uint8_t type)
{
	return suite[0] == PWL_AP_OUI0 && suite[1] == PWL_AP_OUI1 &&
		suite[2] == PWL_AP_OUI2 && suite[3] == type;
}

static inline int
pwl_ap_parse_rsne(const uint8_t *rsne, size_t rsne_len,
		  struct pwl_ap_rsne_fields *fields)
{
	const uint8_t *pos;
	size_t rem, list_len;
	uint16_t count;

	if (!rsne || !fields || rsne_len < 24 ||
	    rsne_len > PWL_AP_MAX_RSNE_LEN || rsne[0] != PWL_AP_RSNE_EID ||
	    (size_t) rsne[1] + 2 != rsne_len)
		return -1;

	pos = rsne + 2;
	rem = rsne_len - 2;
	if (pwl_ap_get_le16(pos) != 1)
		return -1;
	pos += 2;
	rem -= 2;

	if (rem < 4 ||
	    !pwl_ap_is_suite(pos, PWL_AP_CIPHER_SM4_OFB_CMAC_128))
		return -1;
	fields->group_cipher = pos[3];
	pos += 4;
	rem -= 4;

	if (rem < 2)
		return -1;
	count = pwl_ap_get_le16(pos);
	pos += 2;
	rem -= 2;
	if (count != 1 || rem < 4 ||
	    !pwl_ap_is_suite(pos, PWL_AP_CIPHER_SM4_OFB_CMAC_128))
		return -1;
	fields->selected_cipher = pos[3];
	pos += 4;
	rem -= 4;

	if (rem < 2)
		return -1;
	count = pwl_ap_get_le16(pos);
	pos += 2;
	rem -= 2;
	if (count != 1 || rem < 4 ||
	    !pwl_ap_is_suite(pos, PWL_AP_AKM_PWL))
		return -1;
	fields->selected_akm = pos[3];
	pos += 4;
	rem -= 4;

	fields->rsn_capabilities = 0;
	fields->rsn_capabilities_present = 0;
	fields->group_mgmt_cipher_present = 0;
	fields->pmkid_list_len = 0;
	if (rem < 2)
		return -1;

	fields->rsn_capabilities = pwl_ap_get_le16(pos);
	fields->rsn_capabilities_present = 1;
	if ((fields->rsn_capabilities & PWL_AP_RSN_CAP_MFPR) &&
	    !(fields->rsn_capabilities & PWL_AP_RSN_CAP_MFPC))
		return -1;
	pos += 2;
	rem -= 2;
	if (rem < 2)
		return -1;

	count = pwl_ap_get_le16(pos);
	pos += 2;
	rem -= 2;
	if (count > PWL_AP_MAX_PMKID_LIST_LEN / PWL_AP_PMKID_LEN)
		return -1;
	list_len = (size_t) count * PWL_AP_PMKID_LEN;
	if (rem != list_len && rem != list_len + 4)
		return -1;
	if (list_len) {
		for (count = 0; count < list_len; count++)
			fields->pmkid_list[count] = pos[count];
	}
	fields->pmkid_list_len = list_len;
	pos += list_len;
	if (rem == list_len + 4) {
		if (!pwl_ap_is_suite(pos, PWL_AP_GROUP_MGMT_TYPE))
			return -1;
		for (count = 0; count < 4; count++)
			fields->group_mgmt_cipher[count] = pos[count];
		fields->group_mgmt_cipher_present = 1;
	}
	if ((fields->rsn_capabilities &
	     (PWL_AP_RSN_CAP_MFPR | PWL_AP_RSN_CAP_MFPC)) &&
	    !fields->group_mgmt_cipher_present)
		return -1;
	return 0;
}

static inline int
pwl_ap_parse_msg1_stdie(const uint8_t *stdie, size_t stdie_len,
			struct pwl_ap_rsne_fields *fields)
{
	size_t pos = 0;
	int rsne_seen = 0;

	if (!stdie || !fields || stdie_len == 0)
		return -1;
	while (pos < stdie_len) {
		size_t ie_len;

		if (stdie_len - pos < 2)
			return -1;
		ie_len = (size_t) stdie[pos + 1] + 2;
		if (ie_len > stdie_len - pos)
			return -1;
		if (stdie[pos] != PWL_AP_RSNE_EID || rsne_seen ||
		    pwl_ap_parse_rsne(stdie + pos, ie_len, fields) < 0)
			return -1;
		rsne_seen = 1;
		pos += ie_len;
	}

	return rsne_seen ? 0 : -1;
}

static inline int
pwl_ap_build_msg2_rsne(const struct pwl_ap_rsne_fields *selected,
		       const uint8_t *pmkid_list, size_t pmkid_list_len,
		       uint8_t *rsne, size_t rsne_size, size_t *rsne_len)
{
	uint8_t *pos;
	size_t info_len;
	uint16_t pmkid_count;

	if (!selected || (!pmkid_list && pmkid_list_len) || !rsne || !rsne_len ||
	    pmkid_list_len > PWL_AP_MAX_PMKID_LIST_LEN ||
	    pmkid_list_len % PWL_AP_PMKID_LEN)
		return -1;
	if ((selected->rsn_capabilities &
	     (PWL_AP_RSN_CAP_MFPR | PWL_AP_RSN_CAP_MFPC)) &&
	    !selected->group_mgmt_cipher_present)
		return -1;
	if (selected->group_cipher != PWL_AP_CIPHER_SM4_OFB_CMAC_128 ||
	    selected->selected_cipher != PWL_AP_CIPHER_SM4_OFB_CMAC_128 ||
	    selected->selected_akm != PWL_AP_AKM_PWL ||
	    (selected->group_mgmt_cipher_present &&
	     !pwl_ap_is_suite(selected->group_mgmt_cipher,
			      PWL_AP_GROUP_MGMT_TYPE)))
		return -1;
	/* Capabilities and PMKID Count are mandatory, including zero counts. */
	info_len = 22 + pmkid_list_len;
	if (selected->group_mgmt_cipher_present)
		info_len += 4;
	if (info_len > 255 || rsne_size < info_len + 2)
		return -1;

	pos = rsne;
	*pos++ = PWL_AP_RSNE_EID;
	*pos++ = (uint8_t) info_len;
	pwl_ap_put_le16(pos, 1);
	pos += 2;
	*pos++ = PWL_AP_OUI0;
	*pos++ = PWL_AP_OUI1;
	*pos++ = PWL_AP_OUI2;
	*pos++ = selected->group_cipher;
	pwl_ap_put_le16(pos, 1);
	pos += 2;
	*pos++ = PWL_AP_OUI0;
	*pos++ = PWL_AP_OUI1;
	*pos++ = PWL_AP_OUI2;
	*pos++ = selected->selected_cipher;
	pwl_ap_put_le16(pos, 1);
	pos += 2;
	*pos++ = PWL_AP_OUI0;
	*pos++ = PWL_AP_OUI1;
	*pos++ = PWL_AP_OUI2;
	*pos++ = selected->selected_akm;

	{
		pwl_ap_put_le16(pos, selected->rsn_capabilities);
		pos += 2;
	}
	{
		pmkid_count = pmkid_list_len / PWL_AP_PMKID_LEN;
		pwl_ap_put_le16(pos, pmkid_count);
		pos += 2;
		while (pmkid_list_len--)
			*pos++ = *pmkid_list++;
	}
	if (selected->group_mgmt_cipher_present) {
		unsigned int i;

		for (i = 0; i < 4; i++)
			*pos++ = selected->group_mgmt_cipher[i];
	}

	*rsne_len = pos - rsne;
	return 0;
}

static inline int
pwl_ap_build_msg2_ties(uint32_t reassoc_deadline, uint32_t key_lifetime,
		       uint8_t *ties, size_t ties_size, size_t *ties_len)
{
	uint8_t *pos;

	if (!ties || !ties_len || ties_size < PWL_AP_MSG2_TIE_LEN)
		return -1;
	pos = ties;
	*pos++ = PWL_AP_TIMEOUT_INTERVAL_EID;
	*pos++ = 5;
	*pos++ = PWL_AP_TIMEOUT_REASSOC_DEADLINE;
	pwl_ap_put_le32(pos, reassoc_deadline);
	pos += 4;
	*pos++ = PWL_AP_TIMEOUT_INTERVAL_EID;
	*pos++ = 5;
	*pos++ = PWL_AP_TIMEOUT_KEY_LIFETIME;
	pwl_ap_put_le32(pos, key_lifetime);
	pos += 4;
	*ties_len = pos - ties;
	return 0;
}

#endif /* PWL_AP_PROTOCOL_H */

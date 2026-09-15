 /*
 * hostapd / Initialization and configuration
 * Copyright (c) 2002-2021, Jouni Malinen <j@w1.fi>
 *
 * This software may be distributed under the terms of the BSD license.
 * See README for more details.
 */

#include "utils/includes.h"
#ifdef CONFIG_SQLITE
#include <sqlite3.h>
#include <time.h>
#endif /* CONFIG_SQLITE */

#include "utils/common.h"
#include "utils/eloop.h"
#include "utils/crc32.h"
#include "common/ieee802_11_defs.h"
#include "common/wpa_ctrl.h"
#include "common/hw_features_common.h"
#include "radius/radius_client.h"
#include "radius/radius_das.h"
#include "eap_server/tncs.h"
#include "eapol_auth/eapol_auth_sm.h"
#include "eapol_auth/eapol_auth_sm_i.h"
#include "fst/fst.h"
#include "hostapd.h"
#include "authsrv.h"
#include "sta_info.h"
#include "accounting.h"
#include "ap_list.h"
#include "beacon.h"
#include "ieee802_1x.h"
#include "ieee802_11_auth.h"
#include "vlan_init.h"
#include "wpa_auth.h"
#include "wps_hostapd.h"
#include "dpp_hostapd.h"
#include "gas_query_ap.h"
#include "hw_features.h"
#include "wpa_auth_glue.h"
#include "ap_drv_ops.h"
#include "ap_config.h"
#include "p2p_hostapd.h"
#include "gas_serv.h"
#include "dfs.h"
#include "ieee802_11.h"
#include "bss_load.h"
#include "x_snoop.h"
#include "dhcp_snoop.h"
#include "ndisc_snoop.h"
#include "neighbor_db.h"
#include "rrm.h"
#include "fils_hlp.h"
#include "acs.h"
#include "hs20.h"
#include "airtime_policy.h"
#include "wpa_auth_kay.h"
#include "hw_features.h"
#include "pwlwkf.h"
#include "pwl_sm4_ofb_cmac.h"
#include "pwl_ap_protocol.h"
#include "common/pwl_sim_lifecycle.h"
#include "common/pwl_ukey_runtime.h"
#include "l2_packet/l2_packet.h"


#define NUM_MyEncryption 1
#define MAX_BUFFER_SIZE 128  //缓冲区大小
#define MAC_ADDRESS_LEN 6

static int hostapd_flush_old_stations(struct hostapd_data *hapd, u16 reason);
#ifdef CONFIG_WEP
static int hostapd_setup_encryption(char *iface, struct hostapd_data *hapd);
static int hostapd_broadcast_wep_clear(struct hostapd_data *hapd);
#endif /* CONFIG_WEP */
static int setup_interface2(struct hostapd_iface *iface);
static void channel_list_update_timeout(void *eloop_ctx, void *timeout_ctx);
static void hostapd_interface_setup_failure_handler(void *eloop_ctx,
						    void *timeout_ctx);
#ifdef CONFIG_IEEE80211AX
static void hostapd_switch_color_timeout_handler(void *eloop_data,
						 void *user_ctx);
#endif /* CONFIG_IEEE80211AX */


//1201 start
#define PWL_HS_AP_ETHERTYPE 0x88b4
#define PWL_HS_AP_PC_MAX_LEN 2
#define PWL_HS_AP_PN_LEN 16
#define PWL_HS_AP_MIC_LEN 16
#define PWL_HS_AP_DATA_KEY_LEN 32
#define PWL_HS_AP_OUTER_MIN_LEN (1 + PWL_HS_AP_PN_LEN + PWL_HS_AP_MIC_LEN)
#define PWL_HS_AP_OUTER_PREFIX_MAX_LEN (PWL_HS_AP_PC_MAX_LEN + PWL_HS_AP_PN_LEN)
#define PWL_HS_AP_MAX_FRAMEBODY_LEN 2048
#define PWL_HS_AP_MAX_PWL_SET_LEN 1536
#define PWL_HS_AP_MAX_OUTER_LEN \
	(PWL_HS_AP_PC_MAX_LEN + PWL_HS_AP_PN_LEN + \
	 PWL_HS_AP_MAX_FRAMEBODY_LEN + PWL_HS_AP_MIC_LEN)
#define PWL_HS_AP_ETH_HDR_LEN 14
#define PWL_HS_AP_INNER_FIXED_LEN 10
#define PWL_HS_AP_VS_IE_MAX_DATA_LEN 251
#define PWL_HS_AP_FRAG_IE_MAX_DATA_LEN 255
#define PWL_HS_AP_PC_MSB 0x41
#define PWL_HS_AP_PC_LSB 0x00
#define PWL_HS_AP_VERSION 0x0000
#define PWL_HS_AP_MSG1 0x01
#define PWL_HS_AP_MSG2 0x02
#define PWL_HS_AP_MSG3 0x03
#define PWL_HS_AP_EID 0xdd
#define PWL_HS_AP_FID 0xf2
#define PWL_HS_AP_OUI0 0x00
#define PWL_HS_AP_OUI1 0xe0
#define PWL_HS_AP_OUI2 0xfc
#define PWL_HS_AP_OUI_TYPE 0x01
#define PWL_HS_AP_TAG_AUTH_REQ 0x00
#define PWL_HS_AP_TAG_AUTH_RES 0x01
#define PWL_HS_AP_TAG_AUTH_CONF 0x02
#define PWL_HS_AP_TAG_UIND 0x03
#define PWL_HS_AP_TAG_UREQ 0x04
#define PWL_HS_AP_TAG_URES 0x05
#define PWL_HS_AP_TAG_UCONF 0x06
#define PWL_HS_AP_TAG_BNOTIFY 0x07
#define PWL_HS_AP_TAG_BRES 0x08
#define PWL_HS_AP_TAG_AUTH_ALG 0x23
#define PWL_HS_AP_TAG_STDIE 0xdc
#define PWL_HS_AP_MAX_STA_CTX 32
#define PWL_HS_AP_MAX_API_BUF 2048
#define PWL_HS_AP_MAX_AUTH_REQ_LEN 1024
#define PWL_HS_AP_MAX_KEY_LEN 64
#define PWL_HS_AP_MAX_STDIE_LEN 1024
#define PWL_HS_AP_REASSOC_DEADLINE_TU 1000
#define PWL_HS_AP_KEY_LIFETIME_SEC 120
#define PWL_HS_AP_INITIAL_PTK_IDX 1
#define PWL_HS_AP_INITIAL_GTK_IDX 1
#define PWL_HS_AP_HANDSHAKE_RETRY_SEC 1
#define PWL_HS_AP_HANDSHAKE_MAX_RETRIES 3

/* PWL 3.3.2 group PN base. AP owns the only GTK transmit sequence. */
static const u8 pwl_hs_ap_group_gpn[PWL_HS_AP_PN_LEN] = {
	0x5c, 0x36, 0x5c, 0x36, 0x5c, 0x36, 0x5c, 0x36,
	0x5c, 0x36, 0x5c, 0x36, 0x5c, 0x36, 0x5c, 0x36
};

struct pwl_hs_ap_inner_result {
	u8 inferred_msg;
	int fixed_match;
	int stdie_seen;
	int auth_alg_seen;
	int auth_req_seen;
	int auth_res_seen;
	int auth_conf_seen;
	int bnotify_seen;
	int bres_seen;
	int unknown_tag_seen;
	int msg1_params_valid;
	struct pwl_ap_rsne_fields msg1_rsne;
	u16 selected_aa;
	u8 auth_conf[PWL_HS_AP_MAX_API_BUF];
	size_t auth_conf_len;
	u8 bres[PWL_HS_AP_MAX_API_BUF];
	size_t bres_len;
	u8 uind[PWL_HS_AP_MAX_API_BUF];
	size_t uind_len;
	u8 ureq[PWL_HS_AP_MAX_API_BUF];
	size_t ureq_len;
	u8 ures[PWL_HS_AP_MAX_API_BUF];
	size_t ures_len;
	u8 uconf[PWL_HS_AP_MAX_API_BUF];
	size_t uconf_len;
	u8 stdie[PWL_HS_AP_MAX_STDIE_LEN];
	size_t stdie_len;
	u8 auth_alg[16];
	size_t auth_alg_len;
	u8 auth_req[PWL_HS_AP_MAX_AUTH_REQ_LEN];
	size_t auth_req_len;
	size_t pwl_set_len;
	unsigned int vendor_ie_count;
	unsigned int fragment_ie_count;
	unsigned int pwl_ie_count;
};

struct pwl_hs_ap_auth_res_result {
	int auth_res_seen;
	int bnotify_seen;
	u8 auth_res[PWL_HS_AP_MAX_API_BUF];
	size_t auth_res_len;
	u8 bnotify[PWL_HS_AP_MAX_API_BUF];
	size_t bnotify_len;
	u8 auth_conf[PWL_HS_AP_MAX_API_BUF];
	size_t auth_conf_len;
	u8 bres[PWL_HS_AP_MAX_API_BUF];
	size_t bres_len;
	u8 unicast_key[PWL_HS_AP_MAX_KEY_LEN];
	size_t unicast_key_len;
	u8 bcast_key[PWL_HS_AP_MAX_KEY_LEN];
	size_t bcast_key_len;
	u8 pmkid_list[PWL_AP_MAX_PMKID_LIST_LEN];
	size_t pmkid_list_len;
	int pmkid_list_seen;
	u8 auth_req[PWL_HS_AP_MAX_AUTH_REQ_LEN];
	size_t auth_req_len;
	u8 ap_nonce[PWL_SIM_NONCE_LEN];
	u32 unicast_generation;
	u8 unicast_key_id;
};

struct pwl_hs_ap_msg2_ie_ctx {
	u8 rsne[PWL_AP_MAX_RSNE_LEN];
	size_t rsne_len;
	u8 tie[PWL_AP_MSG2_TIE_LEN];
	size_t tie_len;
	u8 stdie[PWL_AP_MAX_RSNE_LEN + PWL_AP_MSG2_TIE_LEN];
	size_t stdie_len;
};

enum pwl_hs_ap_sm_state {
	PWL_HS_AP_SM_NONE = 0,
	PWL_HS_AP_SM_MSG1_RCVD,
	PWL_HS_AP_SM_MSG2_SENT,
	PWL_HS_AP_SM_COMPLETED
};

struct pwl_hs_ap_sta_ctx {
	int in_use;
	u8 addr[ETH_ALEN];
	enum pwl_hs_ap_sm_state state;
	unsigned int msg1_count;
	unsigned int msg2_count;
	unsigned int msg3_count;
	size_t last_auth_req_len;
	u8 expected_auth_conf[PWL_HS_AP_MAX_API_BUF];
	size_t expected_auth_conf_len;
	u8 expected_bres[PWL_HS_AP_MAX_API_BUF];
	size_t expected_bres_len;
	u8 msg2_frame[PWL_HS_AP_ETH_HDR_LEN + PWL_HS_AP_MAX_OUTER_LEN];
	size_t msg2_frame_len;
	u8 msg1_frame[PWL_HS_AP_MAX_OUTER_LEN];
	size_t msg1_frame_len;
	struct pwl_ap_rsne_fields negotiated_rsne;
	u8 msg1_pn[PWL_HS_AP_PN_LEN];
	u8 msg2_pn[PWL_HS_AP_PN_LEN];
	u8 msg3_pn[PWL_HS_AP_PN_LEN];
	u8 control_pn[PWL_HS_AP_PN_LEN];
	u8 control_rx_pn[PWL_HS_AP_PN_LEN];
	unsigned int msg2_retries;
	u8 unicast_key[PWL_HS_AP_MAX_KEY_LEN];
	size_t unicast_key_len;
	u8 bcast_key[PWL_HS_AP_MAX_KEY_LEN];
	size_t bcast_key_len;
	u8 auth_req[PWL_HS_AP_MAX_AUTH_REQ_LEN];
	size_t auth_req_len;
	u8 ap_nonce[PWL_SIM_NONCE_LEN];
	u8 next_ap_nonce[PWL_SIM_NONCE_LEN];
	u8 next_sta_nonce[PWL_SIM_NONCE_LEN];
	u8 next_unicast_key[PWL_SIM_KEY_LEN];
	u32 unicast_generation;
	u32 next_unicast_generation;
	u8 unicast_key_id;
	u8 next_unicast_key_id;
	unsigned int rekey_retries;
	int rekey_in_progress;
	int next_key_installed;
	int bres_pending;
	u8 retiring_unicast_key_id;
	int retiring_unicast_key;
	struct hostapd_data *hapd;
	int initial_group_attempted;
	int data_key_ready;
	int data_key_installed;
	struct os_reltime updated;
};

/* One AP BSS owns one GTK. A mismatch from the PWL API is fail-closed. */
struct pwl_hs_ap_group_ctx {
	int key_cached;
	int key_installed;
	int bootstrap;
	u8 key[PWL_HS_AP_DATA_KEY_LEN];
	u8 next_key[PWL_HS_AP_DATA_KEY_LEN];
	u8 nonce[PWL_SIM_NONCE_LEN];
	u8 next_nonce[PWL_SIM_NONCE_LEN];
	u8 gpn[PWL_SIM_GPN_LEN];
	u8 next_gpn[PWL_SIM_GPN_LEN];
	u32 generation;
	u32 next_generation;
	u8 key_id;
	u8 next_key_id;
	unsigned int rekey_retries;
	int rekey_in_progress;
	int next_key_installed;
	u8 retiring_key_id;
	int retiring_key;
	struct hostapd_data *hapd;
};

static struct pwl_hs_ap_sta_ctx
pwl_hs_ap_sta_ctxs[PWL_HS_AP_MAX_STA_CTX];
static struct pwl_hs_ap_group_ctx pwl_hs_ap_group;
/* Logical GTK IDs 1/2 map to the one-bit PWL kernel slots 1/0. */
static int pwl_hs_ap_group_kernel_idx(u8 logical_key_id)
{
	return logical_key_id & 0x01;
}

static void pwl_hs_ap_pairwise_rekey_timeout(void *eloop_ctx,
					      void *timeout_ctx);
static void pwl_hs_ap_pairwise_old_key_timeout(void *eloop_ctx,
					       void *timeout_ctx);
static void pwl_hs_ap_group_rekey_timeout(void *eloop_ctx,
					  void *timeout_ctx);
static void pwl_hs_ap_group_old_key_timeout(void *eloop_ctx,
					   void *timeout_ctx);
static void pwl_hs_ap_msg2_retry_timeout(void *eloop_ctx,
					 void *timeout_ctx);
static void pwl_hs_ap_pn_monitor_timeout(void *eloop_ctx,
					 void *timeout_ctx);
static void pwl_hs_ap_group_pn_monitor_timeout(void *eloop_ctx,
					       void *timeout_ctx);
static void pwl_hs_ap_schedule_lifecycle(struct pwl_hs_ap_sta_ctx *ctx);
static void pwl_hs_ap_clear_ukey(struct pwl_hs_ap_sta_ctx *ctx);
static void pwl_hs_ap_remove_ofb_key(struct hostapd_data *hapd,
				     struct pwl_hs_ap_sta_ctx *ctx,
				     const char *ifname);

static const char *pwl_hs_ap_msg_type_txt(u8 msg_type)
{
	switch (msg_type) {
	case PWL_HS_AP_MSG1:
		return "MSG1";
	case PWL_HS_AP_MSG2:
		return "MSG2";
	case PWL_HS_AP_MSG3:
		return "MSG3";
	default:
		return "UNKNOWN";
	}
}

static const char *pwl_hs_ap_sm_state_txt(enum pwl_hs_ap_sm_state state)
{
	switch (state) {
	case PWL_HS_AP_SM_NONE:
		return "NONE";
	case PWL_HS_AP_SM_MSG1_RCVD:
		return "MSG1_RCVD";
	case PWL_HS_AP_SM_MSG2_SENT:
		return "MSG2_SENT";
	case PWL_HS_AP_SM_COMPLETED:
		return "COMPLETED";
	default:
		return "UNKNOWN";
	}
}

static struct pwl_hs_ap_sta_ctx *
pwl_hs_ap_get_sta_ctx(const u8 *addr, int create)
{
	struct pwl_hs_ap_sta_ctx *free_ctx = NULL;
	unsigned int i;

	if (!addr)
		return NULL;

	for (i = 0; i < PWL_HS_AP_MAX_STA_CTX; i++) {
		if (!pwl_hs_ap_sta_ctxs[i].in_use) {
			if (!free_ctx)
				free_ctx = &pwl_hs_ap_sta_ctxs[i];
			continue;
		}
		if (os_memcmp(pwl_hs_ap_sta_ctxs[i].addr, addr,
			      ETH_ALEN) == 0)
			return &pwl_hs_ap_sta_ctxs[i];
	}

	if (!create)
		return NULL;

	/* Never evict an established peer to admit another handshake. */
	if (!free_ctx)
		return NULL;

	os_memset(free_ctx, 0, sizeof(*free_ctx));
	free_ctx->in_use = 1;
	os_memcpy(free_ctx->addr, addr, ETH_ALEN);
	free_ctx->state = PWL_HS_AP_SM_NONE;
	os_get_reltime(&free_ctx->updated);
	return free_ctx;
}

static void pwl_hs_ap_clear_ukey(struct pwl_hs_ap_sta_ctx *ctx)
{
	if (!ctx)
		return;
	eloop_cancel_timeout(pwl_hs_ap_pairwise_rekey_timeout, ctx, NULL);
	eloop_cancel_timeout(pwl_hs_ap_pairwise_old_key_timeout, ctx, NULL);
	eloop_cancel_timeout(pwl_hs_ap_msg2_retry_timeout, ctx, NULL);
	eloop_cancel_timeout(pwl_hs_ap_pn_monitor_timeout, ctx, NULL);
	forced_memzero(ctx->expected_auth_conf,
		       sizeof(ctx->expected_auth_conf));
	ctx->expected_auth_conf_len = 0;
	forced_memzero(ctx->expected_bres, sizeof(ctx->expected_bres));
	ctx->expected_bres_len = 0;
	forced_memzero(ctx->msg2_frame, sizeof(ctx->msg2_frame));
	ctx->msg2_frame_len = 0;
	ctx->msg2_retries = 0;
	forced_memzero(ctx->unicast_key, sizeof(ctx->unicast_key));
	ctx->unicast_key_len = 0;
	forced_memzero(ctx->bcast_key, sizeof(ctx->bcast_key));
	ctx->bcast_key_len = 0;
	ctx->data_key_ready = 0;
	ctx->data_key_installed = 0;
	ctx->rekey_in_progress = 0;
	ctx->next_key_installed = 0;
	ctx->retiring_unicast_key = 0;
	forced_memzero(ctx->next_unicast_key,
		       sizeof(ctx->next_unicast_key));
}

static void pwl_hs_ap_remove_ofb_key(struct hostapd_data *hapd,
                                     struct pwl_hs_ap_sta_ctx *ctx,
                                     const char *ifname)
{
	if (!hapd || !ctx)
		return;
	if (ctx->data_key_installed)
		hostapd_drv_set_key(ifname, hapd, WPA_ALG_NONE, ctx->addr,
			ctx->unicast_key_id, 0, 0, NULL, 0, NULL, 0,
			KEY_FLAG_PAIRWISE);
	if (ctx->next_key_installed)
		hostapd_drv_set_key(ifname, hapd, WPA_ALG_NONE, ctx->addr,
			ctx->next_unicast_key_id, 0, 0, NULL, 0, NULL, 0,
			KEY_FLAG_PAIRWISE);
	if (ctx->retiring_unicast_key)
		hostapd_drv_set_key(ifname, hapd, WPA_ALG_NONE, ctx->addr,
			ctx->retiring_unicast_key_id, 0, 0, NULL, 0, NULL, 0,
			KEY_FLAG_PAIRWISE);
	ctx->data_key_installed = 0;
}

static void pwl_hs_ap_remove_group_key(struct hostapd_data *hapd,
					const char *ifname)
{
	int ret;

	eloop_cancel_timeout(pwl_hs_ap_group_rekey_timeout,
			     &pwl_hs_ap_group, NULL);
	eloop_cancel_timeout(pwl_hs_ap_group_old_key_timeout,
			     &pwl_hs_ap_group, NULL);
	eloop_cancel_timeout(pwl_hs_ap_group_pn_monitor_timeout,
			     &pwl_hs_ap_group, NULL);

	if (pwl_hs_ap_group.key_installed && hapd) {
		ret = hostapd_drv_set_key(ifname, hapd, WPA_ALG_NONE, NULL,
					  pwl_hs_ap_group_kernel_idx(
						  pwl_hs_ap_group.key_id), 0, 0,
					  NULL, 0, NULL, 0, KEY_FLAG_GROUP);
		wpa_printf(ret < 0 ? MSG_WARNING : MSG_INFO,
			   "PWL_STAGE7_AP_GTK[%s]: delete ret=%d logical_keyid=%u kernel_keyidx=%d",
			   ifname, ret, pwl_hs_ap_group.key_id,
			   pwl_hs_ap_group_kernel_idx(pwl_hs_ap_group.key_id));
	}
	forced_memzero(&pwl_hs_ap_group, sizeof(pwl_hs_ap_group));
}

static int pwl_hs_ap_install_cached_group_key(struct hostapd_data *hapd,
					       const char *ifname,
					       const char *reason)
{
	int ret;

	if (!hapd || !pwl_hs_ap_group.key_cached)
		return -1;

	ret = hostapd_drv_set_key(ifname, hapd, WPA_ALG_PWL_SM4_OFB_CMAC,
				  NULL, pwl_hs_ap_group_kernel_idx(
					  pwl_hs_ap_group.key_id), 0, 1,
				  pwl_hs_ap_group.gpn,
				  sizeof(pwl_hs_ap_group.gpn),
				  pwl_hs_ap_group.key,
				  PWL_HS_AP_DATA_KEY_LEN,
				  KEY_FLAG_GROUP_TX_DEFAULT);
	if (ret < 0) {
		wpa_printf(MSG_ERROR,
			   "PWL_STAGE7_AP_GTK[%s]: install failed ret=%d logical_keyid=%u kernel_keyidx=%d key_len=%u gpn_len=%u reason=%s",
			   ifname, ret, pwl_hs_ap_group.key_id,
			   pwl_hs_ap_group_kernel_idx(pwl_hs_ap_group.key_id),
			   PWL_HS_AP_DATA_KEY_LEN, PWL_HS_AP_PN_LEN,
			   reason ? reason : "?");
		return -1;
	}

	pwl_hs_ap_group.key_installed = 1;
	pwl_hs_ap_group.hapd = hapd;
	wpa_printf(MSG_INFO,
		   "PWL_STAGE7_AP_GTK[%s]: installed logical_keyid=%u kernel_keyidx=%d gpn_owner=ap tx_only=1 bootstrap=%d reason=%s driver_upload_expected=0",
		   ifname, pwl_hs_ap_group.key_id,
		   pwl_hs_ap_group_kernel_idx(pwl_hs_ap_group.key_id),
		   pwl_hs_ap_group.bootstrap, reason ? reason : "?");
	return 0;
}

static int pwl_hs_ap_prepare_bootstrap_group_key(struct hostapd_data *hapd)
{
	const char *ifname;

	if (!hapd || !hapd->conf)
		return -1;
	ifname = hapd->conf->iface;
	if (pwl_hs_ap_group.key_installed)
		return 0;
	pwl_hs_ap_group.generation = 1;
	pwl_hs_ap_group.key_id = PWL_HS_AP_INITIAL_GTK_IDX;
	os_memcpy(pwl_hs_ap_group.gpn, pwl_hs_ap_group_gpn,
		  sizeof(pwl_hs_ap_group.gpn));
	if (pwl_ukey_runtime_init() < 0 ||
	    pwl_sim_random(pwl_hs_ap_group.nonce,
			   sizeof(pwl_hs_ap_group.nonce)) < 0)
		return -1;
	if (pwl_ukey_is_real()) {
		if (pwl_sim_random(pwl_hs_ap_group.key,
				   sizeof(pwl_hs_ap_group.key)) < 0)
			return -1;
	} else if (pwl_sim_derive_group(pwl_hs_ap_group.nonce,
					pwl_hs_ap_group.generation,
					pwl_hs_ap_group.key_id,
					pwl_hs_ap_group.key) < 0) {
		return -1;
	}
	pwl_hs_ap_group.key_cached = 1;
	pwl_hs_ap_group.bootstrap = 1;
	if (pwl_hs_ap_install_cached_group_key(hapd, ifname,
					       "pre-association bootstrap") < 0) {
		forced_memzero(&pwl_hs_ap_group, sizeof(pwl_hs_ap_group));
		wpa_printf(MSG_ERROR,
			   "PWL_STAGE7_AP_GTK[%s]: fail closed: AP startup aborted because bootstrap GTK installation failed",
			   ifname);
		return -1;
	}
	return 0;
}

static int pwl_hs_ap_install_group_key(struct hostapd_data *hapd,
					       struct pwl_hs_ap_sta_ctx *ctx,
					       const char *ifname)
{
	if (!hapd || !ctx || ctx->bcast_key_len < PWL_HS_AP_DATA_KEY_LEN)
		return -1;
	if (os_memcmp(pwl_hs_ap_group.key, ctx->bcast_key,
		      PWL_HS_AP_DATA_KEY_LEN) != 0) {
		if (!pwl_hs_ap_group.bootstrap) {
			wpa_printf(MSG_ERROR,
			   "PWL_STAGE7_AP_GTK[%s]: reject sta=" MACSTR
			   " reason=bcast_key_mismatch logical_keyid=%u",
			   ifname, MAC2STR(ctx->addr), pwl_hs_ap_group.key_id);
			return -1;
		}
		os_memcpy(pwl_hs_ap_group.key, ctx->bcast_key,
			  PWL_HS_AP_DATA_KEY_LEN);
		pwl_hs_ap_group.key_installed = 0;
	}
	if (!pwl_hs_ap_group.key_installed) {
		ctx->initial_group_attempted = 1;
		if (pwl_hs_ap_install_cached_group_key(hapd, ifname,
						"initial handshake commit") < 0)
			return -1;
	}
	pwl_hs_ap_group.bootstrap = 0;
	return 0;
}

void pwl_hs_ap_clear_sta_ukey(struct hostapd_data *hapd, const u8 *addr)
{
	struct pwl_hs_ap_sta_ctx *ctx;
	u8 in[18] = { 0x00, 0x00, 0x41, ETH_ALEN };
	u8 out[1];
	unsigned int out_len = sizeof(out);
	unsigned int clear_ret;

	if (!addr)
		return;
	ctx = pwl_hs_ap_get_sta_ctx(addr, 0);
	if (!ctx)
		return;
	if (pwl_ukey_runtime_init() < 0)
		clear_ret = 1;
	else if (pwl_ukey_is_real() && hapd) {
		os_memcpy(in + 4, hapd->own_addr, ETH_ALEN);
		in[10] = 0x42;
		in[11] = ETH_ALEN;
		os_memcpy(in + 12, addr, ETH_ALEN);
		clear_ret = PWL_ClearSTAInAP(in, sizeof(in), out, &out_len);
	} else
		clear_ret = 0;
	wpa_printf(clear_ret ? MSG_WARNING : MSG_INFO,
		   "PWL_LIFECYCLE_AP: ClearSTAInAP sta=" MACSTR
		   " ret=%u provider=%s", MAC2STR(addr), clear_ret,
		   pwl_ukey_mode_name());
	pwl_hs_ap_remove_ofb_key(hapd, ctx,
				   hapd && hapd->conf ? hapd->conf->iface : "?");
	pwl_hs_ap_clear_ukey(ctx);
	forced_memzero(ctx, sizeof(*ctx));
}

static void pwl_hs_ap_sm_set_state(const char *ifname,
				   struct pwl_hs_ap_sta_ctx *ctx,
				   enum pwl_hs_ap_sm_state new_state,
				   const char *reason)
{
	enum pwl_hs_ap_sm_state old_state;

	if (!ctx)
		return;

	old_state = ctx->state;
	ctx->state = new_state;
	os_get_reltime(&ctx->updated);
	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_SM[%s]: sta=" MACSTR " state=%s->%s reason=%s msg1=%u msg2=%u msg3=%u auth_req_len=%zu",
		   ifname, MAC2STR(ctx->addr),
		   pwl_hs_ap_sm_state_txt(old_state),
		   pwl_hs_ap_sm_state_txt(new_state),
		   reason ? reason : "?", ctx->msg1_count, ctx->msg2_count,
		   ctx->msg3_count, ctx->last_auth_req_len);
}

static int pwl_hs_ap_authorize_sta(struct hostapd_data *hapd,
                                   const u8 *addr, const char *ifname)
{
	struct sta_info *sta = ap_get_sta(hapd, addr);
	if (!sta || !(sta->flags & WLAN_STA_ASSOC) ||
	    hostapd_set_authorized(hapd, sta, 1) < 0)
		return -1;
	ap_sta_set_authorized(hapd, sta, 1);
	wpa_printf(MSG_INFO, "PWL_HS_AP[%s]: MSG3 PTK/GTK committed; authorized "
		   MACSTR, ifname, MAC2STR(addr));
	return 0;
}

static void pwl_hs_ap_abort(struct hostapd_data *hapd, const u8 *addr,
                            const char *reason)
{
	struct sta_info *sta = ap_get_sta(hapd, addr);
	struct pwl_hs_ap_sta_ctx *ctx = pwl_hs_ap_get_sta_ctx(addr, 0);
	/* Invalid/replayed handshake traffic must not tear down a live link. */
	if (ctx && ctx->state == PWL_HS_AP_SM_COMPLETED &&
	    sta && (sta->flags & WLAN_STA_ASSOC))
		return;
	wpa_printf(MSG_WARNING, "PWL_HS_AP: fail closed sta=" MACSTR
		   " reason=%s", MAC2STR(addr), reason);
	if (sta) {
		ap_sta_set_authorized(hapd, sta, 0);
		(void) hostapd_set_authorized(hapd, sta, 0);
	}
	pwl_hs_ap_clear_sta_ukey(hapd, addr);
}

static const char *pwl_hs_ap_tag_txt(u8 tag)
{
	switch (tag) {
	case PWL_HS_AP_TAG_AUTH_REQ:
		return "PWL_AuthReq";
	case PWL_HS_AP_TAG_AUTH_RES:
		return "PWL_AuthRes";
	case PWL_HS_AP_TAG_AUTH_CONF:
		return "PWL_AuthConf";
	case PWL_HS_AP_TAG_UIND:
		return "PWL_UInd";
	case PWL_HS_AP_TAG_UREQ:
		return "PWL_UReq";
	case PWL_HS_AP_TAG_URES:
		return "PWL_URes";
	case PWL_HS_AP_TAG_UCONF:
		return "PWL_UConf";
	case PWL_HS_AP_TAG_BNOTIFY:
		return "PWL_BNotify";
	case PWL_HS_AP_TAG_BRES:
		return "PWL_BRes";
	case PWL_HS_AP_TAG_AUTH_ALG:
		return "PWL_AuthAlg";
	case PWL_HS_AP_TAG_STDIE:
		return "PWL_StdIE";
	default:
		return "UNKNOWN";
	}
}

static u8 pwl_hs_ap_msg_type_from_tag(u8 tag)
{
	switch (tag) {
	case PWL_HS_AP_TAG_AUTH_REQ:
		return PWL_HS_AP_MSG1;
	case PWL_HS_AP_TAG_AUTH_RES:
		return PWL_HS_AP_MSG2;
	case PWL_HS_AP_TAG_AUTH_CONF:
		return PWL_HS_AP_MSG3;
	case PWL_HS_AP_TAG_UIND:
		return 4;
	case PWL_HS_AP_TAG_UREQ:
		return 5;
	case PWL_HS_AP_TAG_URES:
		return 6;
	case PWL_HS_AP_TAG_UCONF:
		return 7;
	default:
		return 0;
	}
}

static void pwl_hs_ap_log_bytes_summary(const char *ifname,
					const char *label,
					const u8 *buf, size_t len)
{
	if (!buf || len == 0) {
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_FRAME_DETAIL[%s]: %s len=%zu",
			   ifname, label, len);
		return;
	}

	if (len >= 8) {
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_FRAME_DETAIL[%s]: %s len=%zu bytes=%02x%02x%02x%02x...%02x%02x%02x%02x",
			   ifname, label, len, buf[0], buf[1], buf[2], buf[3],
			   buf[len - 4], buf[len - 3], buf[len - 2],
			   buf[len - 1]);
		return;
	}

	if (len >= 4) {
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_FRAME_DETAIL[%s]: %s len=%zu bytes=%02x%02x%02x%02x",
			   ifname, label, len, buf[0], buf[1], buf[2], buf[3]);
		return;
	}

	if (len == 3) {
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_FRAME_DETAIL[%s]: %s len=3 bytes=%02x%02x%02x",
			   ifname, label, buf[0], buf[1], buf[2]);
		return;
	}

	if (len == 2) {
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_FRAME_DETAIL[%s]: %s len=2 bytes=%02x%02x",
			   ifname, label, buf[0], buf[1]);
		return;
	}

	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_FRAME_DETAIL[%s]: %s len=1 bytes=%02x",
		   ifname, label, buf[0]);
}

static int pwl_hs_ap_decode_varlen(const u8 *pos, size_t rem,
				   size_t *len, size_t *varlen_len)
{
	u8 b0;

	if (!pos || !len || !varlen_len || rem < 1)
		return -1;

	b0 = pos[0];
	if ((b0 & 0x80) == 0) {
		*len = b0 & 0x7f;
		*varlen_len = 1;
		return 0;
	}
	if ((b0 & 0xc0) == 0x80) {
		if (rem < 2)
			return -1;
		*len = ((size_t) (b0 & 0x3f) << 8) | pos[1];
		*varlen_len = 2;
		return 0;
	}
	if ((b0 & 0xe0) == 0xc0) {
		if (rem < 3)
			return -1;
		*len = ((size_t) (b0 & 0x1f) << 16) |
			((size_t) pos[1] << 8) | pos[2];
		*varlen_len = 3;
		return 0;
	}
	if (rem < 4)
		return -1;
	*len = ((size_t) (b0 & 0x1f) << 24) |
		((size_t) pos[1] << 16) | ((size_t) pos[2] << 8) | pos[3];
	*varlen_len = 4;
	return 0;
}

static int pwl_hs_ap_put_varlen(u8 **pos, size_t *rem, size_t len)
{
	if (!pos || !*pos || !rem)
		return -1;

	if (len < 0x80) {
		if (*rem < 1)
			return -1;
		*(*pos)++ = len;
		(*rem)--;
		return 0;
	}

	if (len < 0x4000) {
		if (*rem < 2)
			return -1;
		*(*pos)++ = 0x80 | ((len >> 8) & 0x3f);
		*(*pos)++ = len & 0xff;
		*rem -= 2;
		return 0;
	}

	if (len < 0x200000) {
		if (*rem < 3)
			return -1;
		*(*pos)++ = 0xc0 | ((len >> 16) & 0x1f);
		*(*pos)++ = (len >> 8) & 0xff;
		*(*pos)++ = len & 0xff;
		*rem -= 3;
		return 0;
	}

	if (len < 0x20000000) {
		if (*rem < 4)
			return -1;
		*(*pos)++ = 0xe0 | ((len >> 24) & 0x1f);
		*(*pos)++ = (len >> 16) & 0xff;
		*(*pos)++ = (len >> 8) & 0xff;
		*(*pos)++ = len & 0xff;
		*rem -= 4;
		return 0;
	}

	return -1;
}

static int pwl_hs_ap_put_pwl_ie(u8 **pos, size_t *rem, u8 tag,
				const u8 *info, size_t info_len)
{
	if (!pos || !*pos || !rem || (info_len && !info) || *rem < 1)
		return -1;

	*(*pos)++ = tag;
	(*rem)--;
	if (pwl_hs_ap_put_varlen(pos, rem, info_len) < 0)
		return -1;
	if (*rem < info_len)
		return -1;
	if (info_len) {
		os_memcpy(*pos, info, info_len);
		*pos += info_len;
		*rem -= info_len;
	}

	return 0;
}

static int pwl_hs_ap_prepare_msg2_ie_ctx(
	const struct pwl_hs_ap_inner_result *rx,
	struct pwl_hs_ap_msg2_ie_ctx *ctx)
{
	if (!rx || !rx->msg1_params_valid || !ctx)
		return -1;
	os_memset(ctx, 0, sizeof(*ctx));
	return pwl_ap_build_msg2_ties(PWL_HS_AP_REASSOC_DEADLINE_TU,
				      PWL_HS_AP_KEY_LIFETIME_SEC,
				      ctx->tie, sizeof(ctx->tie),
				      &ctx->tie_len);
}

static int pwl_hs_ap_finish_msg2_ie_ctx(
	const struct pwl_hs_ap_inner_result *rx,
	const struct pwl_hs_ap_auth_res_result *auth_res,
	struct pwl_hs_ap_msg2_ie_ctx *ctx)
{
	if (!rx || !rx->msg1_params_valid || !auth_res || !ctx ||
	    ctx->tie_len != PWL_AP_MSG2_TIE_LEN ||
	    pwl_ap_build_msg2_rsne(&rx->msg1_rsne, auth_res->pmkid_list,
				   auth_res->pmkid_list_len, ctx->rsne,
				   sizeof(ctx->rsne), &ctx->rsne_len) < 0 ||
	    ctx->rsne_len + ctx->tie_len > sizeof(ctx->stdie))
		return -1;

	os_memcpy(ctx->stdie, ctx->rsne, ctx->rsne_len);
	os_memcpy(ctx->stdie + ctx->rsne_len, ctx->tie, ctx->tie_len);
	ctx->stdie_len = ctx->rsne_len + ctx->tie_len;
	return 0;
}

static u64 pwl_hs_ap_get_ms_timestamp(void)
{
	struct os_time now;

	if (os_get_time(&now) < 0)
		return 0;

	return (u64) now.sec * 1000ULL + now.usec / 1000ULL;
}

static int pwl_hs_ap_api_put_u8(u8 **pos, u8 *end, u8 t, u8 val)
{
	if (!pos || !*pos || !end || end - *pos < 2)
		return -1;

	*(*pos)++ = t;
	*(*pos)++ = val;
	return 0;
}

static int pwl_hs_ap_api_put_be16(u8 **pos, u8 *end, u8 t, u16 val)
{
	if (!pos || !*pos || !end || end - *pos < 3)
		return -1;

	*(*pos)++ = t;
	pwl_ap_put_be16(*pos, val);
	*pos += sizeof(val);
	return 0;
}

static int pwl_hs_ap_api_put_be64(u8 **pos, u8 *end, u8 t, u64 val)
{
	if (!pos || !*pos || !end || end - *pos < 9)
		return -1;

	*(*pos)++ = t;
	pwl_ap_put_be64(*pos, val);
	*pos += sizeof(val);
	return 0;
}

static int pwl_hs_ap_api_put_u8_array(u8 **pos, u8 *end, u8 seq,
				      const u8 *val, size_t len)
{
	if (!pos || !*pos || !end || (len && !val) || seq > 3)
		return -1;

	if (len <= 0xff) {
		if ((size_t) (end - *pos) < 2 + len)
			return -1;
		*(*pos)++ = 0x40 | seq;
		*(*pos)++ = len;
	} else if (len <= 0xffff) {
		if ((size_t) (end - *pos) < 3 + len)
			return -1;
		*(*pos)++ = 0x80 | seq;
		WPA_PUT_BE16(*pos, len);
		*pos += 2;
	} else {
		if ((size_t) (end - *pos) < 5 + len)
			return -1;
		*(*pos)++ = 0xc0 | seq;
		WPA_PUT_BE32(*pos, len);
		*pos += 4;
	}

	if (len) {
		os_memcpy(*pos, val, len);
		*pos += len;
	}
	return 0;
}

static int pwl_hs_ap_api_tlv_len_bytes(u8 t)
{
	switch ((t >> 6) & 0x03) {
	case 0:
		return 0;
	case 1:
		return 1;
	case 2:
		return 2;
	case 3:
		return 4;
	}
	return -1;
}

static int pwl_hs_ap_api_next_tlv(const u8 **pos, const u8 *end, u8 *t,
				  const u8 **val, size_t *vlen)
{
	int len_bytes, i;
	size_t len = 0;

	if (!pos || !*pos || !end || !t || !val || !vlen || *pos >= end)
		return -1;

	*t = *(*pos)++;
	len_bytes = pwl_hs_ap_api_tlv_len_bytes(*t);
	if ((*t & 0x30) || len_bytes < 0 || (size_t) (end - *pos) < (size_t) len_bytes)
		return -1;
	if (len_bytes == 0) {
		switch ((*t >> 2) & 0x03) {
		case 0:
			len = 1;
			break;
		case 1:
			len = 2;
			break;
		case 2:
			len = 4;
			break;
		case 3:
			len = 8;
			break;
		}
	} else {
		for (i = 0; i < len_bytes; i++)
			len = (len << 8) | *(*pos)++;
	}
	if (len > (size_t) (end - *pos))
		return -1;

	*val = *pos;
	*vlen = len;
	*pos += len;
	return 0;
}

static int pwl_hs_ap_parse_auth_res_result(
	const char *ifname, const u8 *buf, size_t len,
	struct pwl_hs_ap_auth_res_result *res)
{
	static const u8 expected_tags[] = {
		0x40, 0x41, 0x42, 0x43, 0x40, 0x41, 0x42
	};
	const u8 *pos = buf;
	const u8 *end = buf + len;
	unsigned int field_idx = 0;

	if (!buf || !res)
		return -1;

	os_memset(res, 0, sizeof(*res));
	while (pos < end) {
		u8 t;
		const u8 *val;
		size_t vlen;

		if (pwl_hs_ap_api_next_tlv(&pos, end, &t, &val, &vlen) < 0)
			return -1;
		if (field_idx >= ARRAY_SIZE(expected_tags) ||
		    (field_idx == 0 ?
		     (t != 0x40 && t != 0x80 && t != 0xc0) :
		     t != expected_tags[field_idx]))
			return -1;

		switch (field_idx) {
		case 0:
			if (vlen > sizeof(res->auth_res))
				return -1;
			os_memcpy(res->auth_res, val, vlen);
			res->auth_res_len = vlen;
			res->auth_res_seen = vlen > 0;
			break;
		case 1:
			if (vlen > sizeof(res->bnotify))
				return -1;
			os_memcpy(res->bnotify, val, vlen);
			res->bnotify_len = vlen;
			res->bnotify_seen = 1;
			break;
		case 2:
			if (vlen > sizeof(res->auth_conf))
				return -1;
			os_memcpy(res->auth_conf, val, vlen);
			res->auth_conf_len = vlen;
			break;
		case 3:
			if (vlen > sizeof(res->bres))
				return -1;
			os_memcpy(res->bres, val, vlen);
			res->bres_len = vlen;
			break;
		case 4:
			if (vlen > sizeof(res->pmkid_list) ||
			    vlen % PWL_AP_PMKID_LEN)
				return -1;
			if (vlen)
				os_memcpy(res->pmkid_list, val, vlen);
			res->pmkid_list_len = vlen;
			res->pmkid_list_seen = 1;
			break;
		case 5:
			if (vlen > sizeof(res->unicast_key))
				return -1;
			os_memcpy(res->unicast_key, val, vlen);
			res->unicast_key_len = vlen;
			break;
		case 6:
			if (vlen > sizeof(res->bcast_key))
				return -1;
			os_memcpy(res->bcast_key, val, vlen);
			res->bcast_key_len = vlen;
			break;
		default:
			break;
		}

		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_UKEY[%s]: PWL_GetAPAuthRes out field[%u] t=0x%02x len=%zu",
			   ifname, field_idx, t, vlen);
		field_idx++;
	}

	return field_idx == ARRAY_SIZE(expected_tags) &&
		res->auth_res_seen && res->bnotify_seen && res->bnotify_len &&
		res->auth_conf_len && res->bres_len && res->pmkid_list_seen &&
		res->unicast_key_len == PWL_HS_AP_DATA_KEY_LEN &&
		res->bcast_key_len == PWL_HS_AP_DATA_KEY_LEN ? 0 : -1;
}

static int pwl_hs_ap_sim_get_auth_res(const u8 *sta_addr,
				      const struct pwl_hs_ap_inner_result *rx,
				      struct pwl_hs_ap_auth_res_result *res)
{
	u8 *p;
	const u8 *sta_nonce;

	if (!sta_addr || !rx || !res ||
	    !pwl_sim_has_header(rx->auth_req, rx->auth_req_len, "PLAQ",
				PWL_SIM_AUTH_REQ_LEN))
		return -1;
	sta_nonce = rx->auth_req + 5;
	os_memset(res, 0, sizeof(*res));
	res->pmkid_list_seen = 1;
	res->unicast_generation = 1;
	res->unicast_key_id = PWL_HS_AP_INITIAL_PTK_IDX;
	if (pwl_sim_random(res->ap_nonce, sizeof(res->ap_nonce)) < 0 ||
	    pwl_sim_derive_unicast(sta_addr, rx->auth_req, rx->auth_req_len,
				   res->ap_nonce, sta_nonce,
				   res->unicast_generation,
				   res->unicast_key_id,
				   res->unicast_key) < 0)
		return -1;
	res->unicast_key_len = PWL_SIM_KEY_LEN;
	os_memcpy(res->auth_req, rx->auth_req, rx->auth_req_len);
	res->auth_req_len = rx->auth_req_len;

	if (!pwl_hs_ap_group.key_cached) {
		pwl_hs_ap_group.generation = 1;
		pwl_hs_ap_group.key_id = PWL_HS_AP_INITIAL_GTK_IDX;
		os_memcpy(pwl_hs_ap_group.gpn, pwl_hs_ap_group_gpn,
			  sizeof(pwl_hs_ap_group.gpn));
		if (pwl_sim_random(pwl_hs_ap_group.nonce,
				   sizeof(pwl_hs_ap_group.nonce)) < 0 ||
		    pwl_sim_derive_group(pwl_hs_ap_group.nonce,
					 pwl_hs_ap_group.generation,
					 pwl_hs_ap_group.key_id,
					 pwl_hs_ap_group.key) < 0)
			return -1;
		pwl_hs_ap_group.key_cached = 1;
	}
	os_memcpy(res->bcast_key, pwl_hs_ap_group.key, PWL_SIM_KEY_LEN);
	res->bcast_key_len = PWL_SIM_KEY_LEN;

	p = res->auth_res;
	pwl_sim_put_header(p, "PLAR");
	WPA_PUT_BE32(p + 5, res->unicast_generation);
	p[9] = res->unicast_key_id;
	WPA_PUT_BE32(p + 10, PWL_SIM_KEY_LIFETIME_SEC);
	WPA_PUT_BE32(p + 14, PWL_SIM_REASSOC_DEADLINE_TU);
	os_memcpy(p + 18, res->ap_nonce, PWL_SIM_NONCE_LEN);
	res->auth_res_len = PWL_SIM_AUTH_RES_LEN;
	res->auth_res_seen = 1;

	p = res->bnotify;
	pwl_sim_put_header(p, "PLBN");
	WPA_PUT_BE32(p + 5, pwl_hs_ap_group.generation);
	p[9] = pwl_hs_ap_group.key_id;
	os_memcpy(p + 10, pwl_hs_ap_group.gpn, PWL_SIM_GPN_LEN);
	os_memcpy(p + 26, pwl_hs_ap_group.nonce, PWL_SIM_NONCE_LEN);
	res->bnotify_len = PWL_SIM_BNOTIFY_LEN;
	res->bnotify_seen = 1;

	if (pwl_sim_proof(res->unicast_key, "AUTHCONF", res->auth_res,
			  res->auth_res_len, res->auth_conf) < 0 ||
	    pwl_sim_proof(res->bcast_key, "BRES", res->bnotify,
			  res->bnotify_len, res->bres) < 0)
		return -1;
	res->auth_conf_len = PWL_SIM_PROOF_LEN;
	res->bres_len = PWL_SIM_PROOF_LEN;
	return 0;
}

static int pwl_hs_ap_get_auth_res(const char *ifname, const u8 *sta_addr,
				  const struct pwl_hs_ap_inner_result *rx,
				  const struct pwl_hs_ap_msg2_ie_ctx *ie_ctx,
				  struct pwl_hs_ap_auth_res_result *res)
{
	u8 in[PWL_HS_AP_MAX_API_BUF];
	u8 out[PWL_HS_AP_MAX_API_BUF];
	u8 *pos = in;
	u8 *end = in + sizeof(in);
	unsigned int out_len = sizeof(out);
	u64 now = pwl_hs_ap_get_ms_timestamp();
	int ret;

	if (!sta_addr || !rx || !rx->msg1_params_valid || !ie_ctx || !res ||
	    !rx->auth_req_seen || rx->auth_req_len == 0 ||
	    ie_ctx->tie_len != PWL_AP_MSG2_TIE_LEN)
		return -1;

	if (pwl_ukey_runtime_init() < 0 || pwl_ukey_open() < 0)
		return -1;
	if (!pwl_ukey_is_real()) {
		ret = pwl_hs_ap_sim_get_auth_res(sta_addr, rx, res);
		wpa_printf(ret ? MSG_ERROR : MSG_INFO,
			   "PWL_LIFECYCLE_AP[%s]: simulated GetAPAuthRes sta=" MACSTR
			   " ret=%d session_fresh=1 key_lifetime=%u reassoc_deadline_tu=%u",
			   ifname, MAC2STR(sta_addr), ret,
			   PWL_SIM_KEY_LIFETIME_SEC,
			   PWL_SIM_REASSOC_DEADLINE_TU);
		return ret;
	}

	os_memset(in, 0, sizeof(in));
	os_memset(out, 0, sizeof(out));

	if (pwl_hs_ap_api_put_u8(&pos, end, 0x00, 0) < 0 ||
	    pwl_hs_ap_api_put_be64(&pos, end, 0x0d, now) < 0 ||
	    pwl_hs_ap_api_put_u8(&pos, end, 0x02,
				 rx->msg1_rsne.selected_cipher) < 0 ||
	    pwl_hs_ap_api_put_u8(&pos, end, 0x03,
				 rx->msg1_rsne.selected_akm) < 0 ||
	    pwl_hs_ap_api_put_be16(&pos, end, 0x04,
				  rx->selected_aa) < 0 ||
	    pwl_hs_ap_api_put_u8_array(&pos, end, 0x01, sta_addr,
				       ETH_ALEN) < 0 ||
	    pwl_hs_ap_api_put_u8_array(&pos, end, 0x02, rx->auth_req,
				       rx->auth_req_len) < 0 ||
	    pwl_hs_ap_api_put_u8_array(&pos, end, 0x03,
				       rx->msg1_rsne.pmkid_list,
				       rx->msg1_rsne.pmkid_list_len) < 0 ||
	    pwl_hs_ap_api_put_u8_array(&pos, end, 0x00,
				       pwl_hs_ap_group.gpn,
				       sizeof(pwl_hs_ap_group.gpn)) < 0 ||
	    pwl_hs_ap_api_put_u8_array(&pos, end, 0x01, ie_ctx->tie,
				       ie_ctx->tie_len) < 0) {
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_UKEY[%s]: failed to build PWL_GetAPAuthRes input auth_req_len=%zu",
			   ifname, rx->auth_req_len);
		return -1;
	}

	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_UKEY[%s]: calling PWL_GetAPAuthRes in_len=%zu out_cap=%u sta="
		   MACSTR " auth_req_len=%zu pmkid_list_len=%zu aad_len=%zu selected_cipher=0x%02x selected_akm=0x%02x selected_aa=0x%04x",
		   ifname, (size_t) (pos - in), out_len, MAC2STR(sta_addr),
		   rx->auth_req_len, rx->msg1_rsne.pmkid_list_len,
		   ie_ctx->tie_len, rx->msg1_rsne.selected_cipher,
		   rx->msg1_rsne.selected_akm, rx->selected_aa);
	ret = PWL_GetAPAuthRes(in, pos - in, out, &out_len);
	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_UKEY[%s]: PWL_GetAPAuthRes ret=%d in_len=%zu out_len=%u sta="
		   MACSTR " selected_cipher=0x%02x selected_akm=0x%02x selected_aa=0x%04x auth_req_len=%zu pmkid_list_len=%zu aad_len=%zu provider=%s fallback_to_sim=0",
		   ifname, ret, (size_t) (pos - in), out_len,
		   MAC2STR(sta_addr), rx->msg1_rsne.selected_cipher,
		   rx->msg1_rsne.selected_akm, rx->selected_aa,
		   rx->auth_req_len, rx->msg1_rsne.pmkid_list_len,
		   ie_ctx->tie_len, pwl_ukey_mode_name());
	/* PWL_GetAPAuthRes contains raw data keys; never hexdump it. */
	if (ret != 0 || out_len > sizeof(out))
		return -1;

	if (pwl_hs_ap_parse_auth_res_result(ifname, out, out_len, res) < 0) {
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_UKEY[%s]: failed to parse PWL_GetAPAuthRes output out_len=%u",
			   ifname, out_len);
		return -1;
	}

	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_UKEY[%s]: parsed AuthRes/BNotify auth_res_len=%zu bnotify_len=%zu auth_conf_len=%zu bres_len=%zu",
		   ifname, res->auth_res_len, res->bnotify_len,
		   res->auth_conf_len, res->bres_len);
	return 0;
}

static void pwl_hs_ap_cache_auth_res(
	const char *ifname, struct pwl_hs_ap_sta_ctx *ctx,
	const struct pwl_hs_ap_auth_res_result *res)
{
	if (!ctx || !res)
		return;

	os_memcpy(ctx->expected_auth_conf, res->auth_conf,
		  res->auth_conf_len);
	ctx->expected_auth_conf_len = res->auth_conf_len;
	os_memcpy(ctx->expected_bres, res->bres, res->bres_len);
	ctx->expected_bres_len = res->bres_len;
	os_memcpy(ctx->unicast_key, res->unicast_key,
		  res->unicast_key_len);
	ctx->unicast_key_len = res->unicast_key_len;
	os_memcpy(ctx->bcast_key, res->bcast_key, res->bcast_key_len);
	ctx->bcast_key_len = res->bcast_key_len;
	os_memcpy(ctx->auth_req, res->auth_req, res->auth_req_len);
	ctx->auth_req_len = res->auth_req_len;
	os_memcpy(ctx->ap_nonce, res->ap_nonce, sizeof(ctx->ap_nonce));
	ctx->unicast_generation = res->unicast_generation;
	ctx->unicast_key_id = res->unicast_key_id ? res->unicast_key_id :
		PWL_HS_AP_INITIAL_PTK_IDX;
	ctx->data_key_ready = 0;

	wpa_printf(MSG_INFO,
		   "PWL_STAGE2_AP_UKEY[%s]: cached sta=" MACSTR
		   " auth_conf_len=%zu bres_len=%zu unicast_key_len=%zu bcast_key_len=%zu generation=%u keyid=%u cached=1 ready=0 simulated=%d",
		   ifname, MAC2STR(ctx->addr), ctx->expected_auth_conf_len,
		   ctx->expected_bres_len, ctx->unicast_key_len,
		   ctx->bcast_key_len, ctx->unicast_generation,
		   ctx->unicast_key_id, !pwl_ukey_is_real());
}

static int pwl_hs_ap_confirm_ukey(const char *ifname,
				  struct pwl_hs_ap_sta_ctx *ctx,
				  const struct pwl_hs_ap_inner_result *inner)
{
	if (!ctx || !inner)
		return -1;

	if (!inner->auth_conf_seen || !inner->bres_seen ||
	    !ctx->expected_auth_conf_len ||
	    ctx->unicast_key_len < PWL_HS_AP_DATA_KEY_LEN ||
	    ctx->bcast_key_len < PWL_HS_AP_DATA_KEY_LEN ||
	    inner->auth_conf_len != ctx->expected_auth_conf_len ||
	    os_memcmp_const(inner->auth_conf, ctx->expected_auth_conf,
		      ctx->expected_auth_conf_len) != 0 ||
	    inner->bres_len != ctx->expected_bres_len ||
	    (ctx->expected_bres_len &&
	     os_memcmp_const(inner->bres, ctx->expected_bres,
		       ctx->expected_bres_len) != 0)) {
		wpa_printf(MSG_INFO,
			   "PWL_STAGE2_AP_UKEY[%s]: MSG3 confirm failed sta="
			   MACSTR " auth_conf_len=%zu expected=%zu bres_len=%zu expected_bres=%zu",
			   ifname, MAC2STR(ctx->addr), inner->auth_conf_len,
			   ctx->expected_auth_conf_len, inner->bres_len,
			   ctx->expected_bres_len);
		return -1;
	}

	ctx->data_key_ready = 1;
	wpa_printf(MSG_INFO,
		   "PWL_STAGE2_AP_UKEY[%s]: published sta=" MACSTR
		   " unicast_key_len=%zu bcast_key_len=%zu ready=1",
		   ifname, MAC2STR(ctx->addr), ctx->unicast_key_len,
		   ctx->bcast_key_len);
	return 0;
}

static int pwl_hs_ap_install_ofb_cmac_key(struct hostapd_data *hapd,
					  struct pwl_hs_ap_sta_ctx *ctx,
					  const char *ifname)
{
	/* PWL V0.3r 3.3.2 formal-key AP data PN base; TX adds 2 before use. */
	static const u8 seq[PWL_HS_AP_PN_LEN] = {
		0x5c, 0x36, 0x5c, 0x36, 0x5c, 0x36, 0x5c, 0x36,
		0x5c, 0x36, 0x5c, 0x36, 0x5c, 0x36, 0x5c, 0x37
	};
	int ret;

	if (!hapd || !ctx || !ctx->data_key_ready ||
	    ctx->unicast_key_len < PWL_HS_AP_DATA_KEY_LEN)
		return -1;
	ret = hostapd_drv_set_key(ifname, hapd, WPA_ALG_PWL_SM4_OFB_CMAC,
				  ctx->addr, ctx->unicast_key_id, 0, 1,
				  seq, sizeof(seq),
				  ctx->unicast_key, PWL_HS_AP_DATA_KEY_LEN,
				  KEY_FLAG_PAIRWISE_RX_TX);
	if (ret < 0) {
		wpa_printf(MSG_INFO,
			   "PWL_STAGE3_AP_KEY[%s]: install failed sta=" MACSTR
			   " ret=%d keyidx=%u key_len=%u seq_len=%u",
			   ifname, MAC2STR(ctx->addr), ret,
			   ctx->unicast_key_id, PWL_HS_AP_DATA_KEY_LEN,
			   PWL_HS_AP_PN_LEN);
		return -1;
	}
	ctx->data_key_installed = 1;
	ctx->hapd = hapd;
	if (pwl_hs_ap_install_group_key(hapd, ctx, ifname) < 0) {
		pwl_hs_ap_remove_ofb_key(hapd, ctx, ifname);
		return -1;
	}
	wpa_printf(MSG_INFO,
		   "PWL_STAGE3_AP_KEY[%s]: installed sta=" MACSTR
		   " ret=0 cipher=0x00e0fc01 keyidx=%u generation=%u key_len=%u seq_len=%u pairwise=1 role_pn=ap_odd step=2 driver_upload_expected=0",
		   ifname, MAC2STR(ctx->addr), ctx->unicast_key_id,
		   ctx->unicast_generation, PWL_HS_AP_DATA_KEY_LEN,
		   PWL_HS_AP_PN_LEN);
	return 0;
}

static int pwl_hs_ap_wrap_pwl_set(u8 *body, size_t body_size,
				  const u8 *pwl_set, size_t pwl_set_len,
				  size_t *body_len)
{
	u8 *pos = body;
	size_t rem = body_size;
	size_t offset = 0;
	size_t frag_len;

	if (!body || !pwl_set || !body_len ||
	    body_size < PWL_HS_AP_INNER_FIXED_LEN + 2 + 4)
		return -1;

	*pos++ = 0xaa;
	*pos++ = 0xaa;
	*pos++ = 0x03;
	*pos++ = 0x00;
	*pos++ = 0x00;
	*pos++ = 0x00;
	WPA_PUT_BE16(pos, PWL_HS_AP_ETHERTYPE);
	pos += 2;
	WPA_PUT_BE16(pos, PWL_HS_AP_VERSION);
	pos += 2;
	rem -= PWL_HS_AP_INNER_FIXED_LEN;

	frag_len = pwl_set_len > PWL_HS_AP_VS_IE_MAX_DATA_LEN ?
		PWL_HS_AP_VS_IE_MAX_DATA_LEN : pwl_set_len;
	if (rem < 2 + 4 + frag_len)
		return -1;
	*pos++ = PWL_HS_AP_EID;
	*pos++ = 4 + frag_len;
	*pos++ = PWL_HS_AP_OUI0;
	*pos++ = PWL_HS_AP_OUI1;
	*pos++ = PWL_HS_AP_OUI2;
	*pos++ = PWL_HS_AP_OUI_TYPE;
	rem -= 2 + 4;
	if (frag_len) {
		os_memcpy(pos, pwl_set, frag_len);
		pos += frag_len;
		rem -= frag_len;
	}
	offset += frag_len;

	while (offset < pwl_set_len) {
		frag_len = pwl_set_len - offset;
		if (frag_len > PWL_HS_AP_FRAG_IE_MAX_DATA_LEN)
			frag_len = PWL_HS_AP_FRAG_IE_MAX_DATA_LEN;
		if (rem < 2 + frag_len)
			return -1;
		*pos++ = PWL_HS_AP_FID;
		*pos++ = frag_len;
		os_memcpy(pos, pwl_set + offset, frag_len);
		pos += frag_len;
		rem -= 2 + frag_len;
		offset += frag_len;
	}

	*body_len = pos - body;
	return 0;
}

static int pwl_hs_ap_build_outer_frame(u8 msg_type, const u8 *pn,
				       const u8 *plain, size_t plain_len,
				       u8 *outer, size_t outer_size,
				       size_t *outer_len)
{
	u8 ciphertext[PWL_HS_AP_MAX_FRAMEBODY_LEN];
	u8 mic_input[PWL_HS_AP_OUTER_PREFIX_MAX_LEN +
		     PWL_HS_AP_MAX_FRAMEBODY_LEN];
	u8 mic[PWL_HS_AP_MIC_LEN];
	u8 *pos = outer;
	const u8 *outer_key;
	size_t mic_input_len;

	if (!pn || !plain || !outer || !outer_len ||
	    plain_len == 0 || plain_len > sizeof(ciphertext) ||
	    outer_size < PWL_HS_AP_PC_MAX_LEN + PWL_HS_AP_PN_LEN +
	    plain_len + PWL_HS_AP_MIC_LEN)
		return -1;
	outer_key = pwl_ukey_get_outer_key();
	if (!outer_key) {
		wpa_printf(MSG_ERROR,
			   "PWL_HS_AP: outer key is not ready provider=%s",
			   pwl_ukey_mode_name());
		return -1;
	}

	mic_input[0] = PWL_HS_AP_PC_MSB;
	mic_input[1] = PWL_HS_AP_PC_LSB;
	os_memcpy(mic_input + PWL_HS_AP_PC_MAX_LEN, pn,
		  PWL_HS_AP_PN_LEN);
	os_memcpy(mic_input + PWL_HS_AP_PC_MAX_LEN + PWL_HS_AP_PN_LEN,
		  plain, plain_len);
	mic_input_len = PWL_HS_AP_PC_MAX_LEN + PWL_HS_AP_PN_LEN +
		plain_len;

	if (pwl_sm4_cbcmac(outer_key + PWL_HS_AP_PN_LEN,
			   mic_input, mic_input_len,
			   mic) != 1)
		return -1;
	if (pwl_sm4_ofb(outer_key, pn, plain, plain_len,
			ciphertext) != 1)
		return -1;

	*pos++ = PWL_HS_AP_PC_MSB;
	*pos++ = PWL_HS_AP_PC_LSB;
	os_memcpy(pos, pn, PWL_HS_AP_PN_LEN);
	pos += PWL_HS_AP_PN_LEN;
	os_memcpy(pos, ciphertext, plain_len);
	pos += plain_len;
	os_memcpy(pos, mic, PWL_HS_AP_MIC_LEN);
	pos += PWL_HS_AP_MIC_LEN;
	*outer_len = pos - outer;

	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_MSG2_TX_BUILD: frame_format=pdf_outer_inner msg=%s(%u) pc_len=%u pn_len=%u plain_framebody_len=%zu cipher_len=%zu mic_len=%u outer_key_source=%s mic_scope=pc_pn_plain_framebody",
		   pwl_hs_ap_msg_type_txt(msg_type), msg_type,
		   PWL_HS_AP_PC_MAX_LEN, PWL_HS_AP_PN_LEN, plain_len,
		   plain_len, (unsigned int) PWL_HS_AP_MIC_LEN,
		   pwl_ukey_mode_name());
	pwl_hs_ap_log_bytes_summary("AP", "msg2_pn", pn,
				    PWL_HS_AP_PN_LEN);
	pwl_hs_ap_log_bytes_summary("AP", "msg2_mic", mic,
				    PWL_HS_AP_MIC_LEN);

	return 0;
}

static int pwl_hs_ap_build_msg2_plain_framebody(
	const char *ifname, const u8 *sta_addr,
	const struct pwl_hs_ap_inner_result *rx, u8 *plain,
	size_t plain_size, size_t *plain_len)
{
	u8 pwl_set[PWL_HS_AP_MAX_PWL_SET_LEN];
	u8 *pos = pwl_set;
	size_t rem = sizeof(pwl_set);
	size_t pwl_set_len;
	const u8 *auth_res;
	const u8 *bnotify;
	size_t auth_res_len;
	size_t bnotify_len;
	struct pwl_hs_ap_auth_res_result auth_res_result;
	struct pwl_hs_ap_msg2_ie_ctx ie_ctx;

	if (pwl_hs_ap_prepare_msg2_ie_ctx(rx, &ie_ctx) < 0)
		goto fail;
	if (pwl_hs_ap_get_auth_res(ifname, sta_addr, rx, &ie_ctx,
				   &auth_res_result) == 0) {
		struct pwl_hs_ap_sta_ctx *ctx =
			pwl_hs_ap_get_sta_ctx(sta_addr, 0);

		if (pwl_hs_ap_finish_msg2_ie_ctx(rx, &auth_res_result,
						 &ie_ctx) < 0)
			goto fail;
		auth_res = auth_res_result.auth_res;
		auth_res_len = auth_res_result.auth_res_len;
		bnotify = auth_res_result.bnotify;
		bnotify_len = auth_res_result.bnotify_len;
		pwl_hs_ap_cache_auth_res(ifname, ctx, &auth_res_result);
	} else {
		wpa_printf(MSG_ERROR,
			   "PWL_HS_AP_UKEY[%s]: GetAPAuthRes failed provider=%s; fail closed auth_req_seen=%d auth_req_len=%zu",
			   ifname, pwl_ukey_mode_name(),
			   rx ? rx->auth_req_seen : 0,
			   rx ? rx->auth_req_len : 0);
		goto fail;
	}

	if (pwl_hs_ap_put_pwl_ie(&pos, &rem, PWL_HS_AP_TAG_STDIE,
				 ie_ctx.stdie, ie_ctx.stdie_len) < 0 ||
	    pwl_hs_ap_put_pwl_ie(&pos, &rem, PWL_HS_AP_TAG_AUTH_RES,
				 auth_res, auth_res_len) < 0 ||
	    pwl_hs_ap_put_pwl_ie(&pos, &rem, PWL_HS_AP_TAG_BNOTIFY,
				 bnotify, bnotify_len) < 0)
		goto fail;

	pwl_set_len = pos - pwl_set;
	if (pwl_hs_ap_wrap_pwl_set(plain, plain_size, pwl_set,
				   pwl_set_len, plain_len) < 0)
		goto fail;

	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_MSG2_TX_BUILD[%s]: inner_ie_set stdie=1 rsne_len=%zu tie_len=%zu aad_matches_tie=1 auth_res=1 bnotify=1 auth_res_len=%zu auth_res_source=%s bnotify_len=%zu pwl_set_len=%zu plain_framebody_len=%zu",
		   ifname, ie_ctx.rsne_len, ie_ctx.tie_len, auth_res_len,
		   "PWL_GetAPAuthRes", bnotify_len, pwl_set_len, *plain_len);

	forced_memzero(&auth_res_result, sizeof(auth_res_result));
	forced_memzero(&ie_ctx, sizeof(ie_ctx));
	return 0;

fail:
	forced_memzero(&auth_res_result, sizeof(auth_res_result));
	forced_memzero(&ie_ctx, sizeof(ie_ctx));
	return -1;
}

static int pwl_hs_ap_send_msg2(struct hostapd_data *hapd,
			       const u8 *dst_addr,
			       const struct pwl_hs_ap_inner_result *rx)
{
	struct pwl_hs_ap_sta_ctx *ctx;
	u8 plain[PWL_HS_AP_MAX_FRAMEBODY_LEN];
	u8 outer[PWL_HS_AP_MAX_OUTER_LEN];
	u8 eth[PWL_HS_AP_ETH_HDR_LEN + PWL_HS_AP_MAX_OUTER_LEN];
	size_t plain_len = 0;
	size_t outer_len = 0;
	size_t eth_len;
	int ret;
	const char *ifname = (hapd && hapd->conf) ? hapd->conf->iface : "?";

	if (!hapd || !dst_addr || !hapd->wapi_l2) {
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_MSG2_TX[%s]: drop no_l2_or_dst hapd=%p dst=%p wapi_l2=%p",
			   ifname, hapd, dst_addr, hapd ? hapd->wapi_l2 : NULL);
		return -1;
	}
	if (pwl_hs_ap_group.key_installed &&
	    hostapd_get_pwl_seqnum(ifname, hapd, NULL,
				    pwl_hs_ap_group_kernel_idx(
					    pwl_hs_ap_group.key_id), -1,
				    pwl_hs_ap_group.gpn) < 0) {
		wpa_printf(MSG_WARNING,
			   "PWL_LIFECYCLE_AP[%s]: fail closed: cannot refresh full GPN before MSG2",
			   ifname);
		return -1;
	}

	if (pwl_hs_ap_build_msg2_plain_framebody(ifname, dst_addr, rx, plain,
						 sizeof(plain),
						 &plain_len) < 0) {
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_MSG2_TX[%s]: build plain FrameBody failed dst="
			   MACSTR, ifname, MAC2STR(dst_addr));
		return -1;
	}

	ctx = pwl_hs_ap_get_sta_ctx(dst_addr, 0);
	if (!ctx)
		return -1;
	if (pwl_hs_ap_build_outer_frame(PWL_HS_AP_MSG2,
					ctx->msg2_pn, plain, plain_len,
					outer, sizeof(outer), &outer_len) < 0) {
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_MSG2_TX[%s]: build outer frame failed dst="
			   MACSTR, ifname, MAC2STR(dst_addr));
		return -1;
	}

	os_memcpy(eth, dst_addr, ETH_ALEN);
	os_memcpy(eth + ETH_ALEN, hapd->own_addr, ETH_ALEN);
	WPA_PUT_BE16(eth + 2 * ETH_ALEN, PWL_HS_AP_ETHERTYPE);
	os_memcpy(eth + PWL_HS_AP_ETH_HDR_LEN, outer, outer_len);
	eth_len = PWL_HS_AP_ETH_HDR_LEN + outer_len;
	ctx = pwl_hs_ap_get_sta_ctx(dst_addr, 0);
	if (!ctx || eth_len > sizeof(ctx->msg2_frame))
		return -1;
	ctx->hapd = hapd;
	os_memcpy(ctx->msg2_frame, eth, eth_len);
	ctx->msg2_frame_len = eth_len;
	ctx->msg2_retries = 0;

	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_MSG2_TX[%s]: sending PDF MSG2 to STA " MACSTR " src="
		   MACSTR " ethertype=0x%04x eth_len=%zu outer_len=%zu plain_framebody_len=%zu path=wapi_l2/l2_packet_send_l2hdr",
		   ifname, MAC2STR(dst_addr), MAC2STR(hapd->own_addr),
		   PWL_HS_AP_ETHERTYPE, eth_len, outer_len, plain_len);
	wpa_hexdump(MSG_MSGDUMP, "PWL_HS_AP MSG2 Ethernet frame", eth,
		    eth_len);

	ret = l2_packet_send(hapd->wapi_l2, NULL, 0, eth, eth_len);
	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_MSG2_TX_RESULT[%s]: msg=MSG2 ret=%d dst="
		   MACSTR " eth_len=%zu outer_len=%zu",
		   ifname, ret, MAC2STR(dst_addr), eth_len, outer_len);

	if (ret < 0)
		return -1;
	eloop_cancel_timeout(pwl_hs_ap_msg2_retry_timeout, ctx, NULL);
	eloop_register_timeout(PWL_HS_AP_HANDSHAKE_RETRY_SEC, 0,
			       pwl_hs_ap_msg2_retry_timeout, ctx, NULL);
	return 0;
}

static int pwl_hs_ap_resend_msg2(struct pwl_hs_ap_sta_ctx *ctx,
				 const char *reason)
{
	int ret;

	if (!ctx || !ctx->hapd || !ctx->hapd->wapi_l2 ||
	    !ctx->msg2_frame_len)
		return -1;
	ret = l2_packet_send(ctx->hapd->wapi_l2, NULL, 0, ctx->msg2_frame,
			     ctx->msg2_frame_len);
	wpa_printf(ret < 0 ? MSG_WARNING : MSG_INFO,
		   "PWL_HS_AP_MSG2_RETRY[%s]: sta=" MACSTR
		   " ret=%d retry=%u reason=%s cached_len=%zu",
		   ctx->hapd->conf->iface, MAC2STR(ctx->addr), ret,
		   ctx->msg2_retries, reason ? reason : "?",
		   ctx->msg2_frame_len);
	return ret < 0 ? -1 : 0;
}

static void pwl_hs_ap_msg2_retry_timeout(void *eloop_ctx,
					 void *timeout_ctx)
{
	struct pwl_hs_ap_sta_ctx *ctx = eloop_ctx;

	(void) timeout_ctx;
	if (!ctx || !ctx->in_use || ctx->state != PWL_HS_AP_SM_MSG2_SENT)
		return;
	if (ctx->msg2_retries >= PWL_HS_AP_HANDSHAKE_MAX_RETRIES) {
		wpa_printf(MSG_WARNING,
			   "PWL_HS_AP_MSG2_RETRY[%s]: exhausted sta=" MACSTR
			   " retries=%u; fail closed and deauthenticate",
			   ctx->hapd->conf->iface, MAC2STR(ctx->addr),
			   ctx->msg2_retries);
		pwl_hs_ap_abort(ctx->hapd, ctx->addr, "MSG3 timeout");
		return;
	}
	ctx->msg2_retries++;
	(void) pwl_hs_ap_resend_msg2(ctx, "MSG3 not received");
	eloop_register_timeout(PWL_HS_AP_HANDSHAKE_RETRY_SEC, 0,
			       pwl_hs_ap_msg2_retry_timeout, ctx, NULL);
}

static int pwl_hs_ap_send_control(struct hostapd_data *hapd,
				  const u8 *dst, u8 tag,
				  const u8 *info, size_t info_len)
{
	u8 set[PWL_HS_AP_MAX_PWL_SET_LEN], plain[PWL_HS_AP_MAX_FRAMEBODY_LEN];
	u8 outer[PWL_HS_AP_MAX_OUTER_LEN];
	u8 eth[PWL_HS_AP_ETH_HDR_LEN + PWL_HS_AP_MAX_OUTER_LEN];
	u8 pn[PWL_HS_AP_PN_LEN];
	u8 *pos = set;
	size_t rem = sizeof(set), plain_len = 0, outer_len = 0, eth_len;
	int ret;

	if (!hapd || !hapd->wapi_l2 || !dst || !info || !info_len ||
	    pwl_hs_ap_put_pwl_ie(&pos, &rem, tag, info, info_len) < 0 ||
	    pwl_hs_ap_wrap_pwl_set(plain, sizeof(plain), set, pos - set,
				    &plain_len) < 0)
		return -1;
	struct pwl_hs_ap_sta_ctx *ctx = pwl_hs_ap_get_sta_ctx(dst, 0);
	if (!ctx || ctx->state != PWL_HS_AP_SM_COMPLETED ||
	    pwl_ap_pn_add(ctx->control_pn, 2, pn) < 0)
		return -1;
	os_memcpy(ctx->control_pn, pn, sizeof(pn));
	if (pwl_hs_ap_build_outer_frame(pwl_hs_ap_msg_type_from_tag(tag), pn,
					plain, plain_len, outer, sizeof(outer),
					&outer_len) < 0)
		return -1;
	os_memcpy(eth, dst, ETH_ALEN);
	os_memcpy(eth + ETH_ALEN, hapd->own_addr, ETH_ALEN);
	WPA_PUT_BE16(eth + 2 * ETH_ALEN, PWL_HS_AP_ETHERTYPE);
	os_memcpy(eth + PWL_HS_AP_ETH_HDR_LEN, outer, outer_len);
	eth_len = PWL_HS_AP_ETH_HDR_LEN + outer_len;
	ret = l2_packet_send(hapd->wapi_l2, NULL, 0, eth, eth_len);
	wpa_printf(ret < 0 ? MSG_WARNING : MSG_INFO,
		   "PWL_LIFECYCLE_AP[%s]: TX %s sta=" MACSTR
		   " generation=%u keyid=%u ret=%d",
		   hapd->conf->iface, pwl_hs_ap_tag_txt(tag), MAC2STR(dst),
		   info_len >= 10 ? WPA_GET_BE32(info + 5) : 0,
		   info_len >= 10 ? info[9] : 0, ret);
	return ret < 0 ? -1 : 0;
}

static int pwl_hs_ap_send_uind(struct pwl_hs_ap_sta_ctx *ctx)
{
	u8 info[PWL_SIM_UIND_LEN];

	if (!ctx || !ctx->hapd)
		return -1;
	pwl_sim_put_header(info, "PLUI");
	WPA_PUT_BE32(info + 5, ctx->next_unicast_generation);
	info[9] = ctx->next_unicast_key_id;
	WPA_PUT_BE32(info + 10, PWL_SIM_KEY_LIFETIME_SEC);
	os_memcpy(info + 14, ctx->next_ap_nonce, PWL_SIM_NONCE_LEN);
	return pwl_hs_ap_send_control(ctx->hapd, ctx->addr,
				      PWL_HS_AP_TAG_UIND, info, sizeof(info));
}

static int pwl_hs_ap_send_ures(struct pwl_hs_ap_sta_ctx *ctx)
{
	u8 info[PWL_SIM_URES_LEN];

	if (!ctx || !ctx->hapd || !ctx->next_key_installed)
		return -1;
	pwl_sim_put_header(info, "PLUS");
	WPA_PUT_BE32(info + 5, ctx->next_unicast_generation);
	info[9] = ctx->next_unicast_key_id;
	if (pwl_sim_proof(ctx->next_unicast_key, "URES", info, 10,
			  info + 10) < 0)
		return -1;
	return pwl_hs_ap_send_control(ctx->hapd, ctx->addr,
				      PWL_HS_AP_TAG_URES, info, sizeof(info));
}

static void pwl_hs_ap_pairwise_rekey_timeout(void *eloop_ctx,
					      void *timeout_ctx)
{
	struct pwl_hs_ap_sta_ctx *ctx = eloop_ctx;

	(void) timeout_ctx;
	if (!ctx || !ctx->in_use || ctx->state != PWL_HS_AP_SM_COMPLETED ||
	    !ctx->data_key_installed)
		return;
	if (!ctx->rekey_in_progress) {
		ctx->next_unicast_generation = ctx->unicast_generation + 1;
		ctx->next_unicast_key_id = ctx->unicast_key_id ^ 1;
		ctx->rekey_retries = 0;
		ctx->next_key_installed = 0;
		if (pwl_sim_random(ctx->next_ap_nonce,
				   sizeof(ctx->next_ap_nonce)) < 0)
			goto retry_later;
		ctx->rekey_in_progress = 1;
	} else if (ctx->rekey_retries >= PWL_SIM_REKEY_MAX_RETRIES) {
		wpa_printf(MSG_WARNING,
			   "PWL_LIFECYCLE_AP[%s]: PTK rekey timeout sta="
			   MACSTR " generation=%u; retaining current key",
			   ctx->hapd->conf->iface, MAC2STR(ctx->addr),
			   ctx->next_unicast_generation);
		if (ctx->next_key_installed)
			(void) hostapd_drv_set_key(ctx->hapd->conf->iface,
				ctx->hapd, WPA_ALG_NONE, ctx->addr,
				ctx->next_unicast_key_id, 0, 0, NULL, 0,
				NULL, 0, KEY_FLAG_PAIRWISE);
		ctx->rekey_in_progress = 0;
		ctx->next_key_installed = 0;
		forced_memzero(ctx->next_unicast_key,
			       sizeof(ctx->next_unicast_key));
		goto retry_later;
	}
	ctx->rekey_retries++;
	if (ctx->next_key_installed)
		(void) pwl_hs_ap_send_ures(ctx);
	else
		(void) pwl_hs_ap_send_uind(ctx);
	eloop_register_timeout(PWL_SIM_REKEY_RETRY_SEC, 0,
			       pwl_hs_ap_pairwise_rekey_timeout, ctx, NULL);
	return;

retry_later:
	eloop_register_timeout(PWL_SIM_KEY_LIFETIME_SEC, 0,
			       pwl_hs_ap_pairwise_rekey_timeout, ctx, NULL);
}

static void pwl_hs_ap_pairwise_old_key_timeout(void *eloop_ctx,
					       void *timeout_ctx)
{
	struct pwl_hs_ap_sta_ctx *ctx = eloop_ctx;
	int ret;

	(void) timeout_ctx;
	if (!ctx || !ctx->in_use || !ctx->retiring_unicast_key || !ctx->hapd)
		return;
	ret = hostapd_drv_set_key(ctx->hapd->conf->iface, ctx->hapd,
				 WPA_ALG_NONE, ctx->addr,
				 ctx->retiring_unicast_key_id, 0, 0,
				 NULL, 0, NULL, 0, KEY_FLAG_PAIRWISE);
	wpa_printf(ret < 0 ? MSG_WARNING : MSG_INFO,
		   "PWL_LIFECYCLE_AP[%s]: retired old PTK sta=" MACSTR
		   " keyid=%u ret=%d", ctx->hapd->conf->iface,
		   MAC2STR(ctx->addr), ctx->retiring_unicast_key_id, ret);
	ctx->retiring_unicast_key = 0;
}

static int pwl_hs_ap_handle_ureq(struct pwl_hs_ap_sta_ctx *ctx,
				 const u8 *info, size_t len)
{
	int ret;

	if (!ctx || !ctx->rekey_in_progress || ctx->next_key_installed ||
	    !pwl_sim_has_header(info, len, "PLUQ", PWL_SIM_UREQ_LEN) ||
	    WPA_GET_BE32(info + 5) != ctx->next_unicast_generation ||
	    info[9] != ctx->next_unicast_key_id ||
	    !pwl_sim_proof_ok(ctx->unicast_key, "UREQ", info, 42,
			      info + 42))
		return -1;
	os_memcpy(ctx->next_sta_nonce, info + 10, PWL_SIM_NONCE_LEN);
	if (pwl_sim_derive_unicast(ctx->addr, ctx->auth_req,
				   ctx->auth_req_len, ctx->next_ap_nonce,
				   ctx->next_sta_nonce,
				   ctx->next_unicast_generation,
				   ctx->next_unicast_key_id,
				   ctx->next_unicast_key) < 0)
		return -1;
	ret = hostapd_drv_set_key(ctx->hapd->conf->iface, ctx->hapd,
				 WPA_ALG_PWL_SM4_OFB_CMAC, ctx->addr,
				 ctx->next_unicast_key_id, 0, 0, NULL, 0,
				 ctx->next_unicast_key, PWL_SIM_KEY_LEN,
				 KEY_FLAG_PAIRWISE_RX);
	if (ret < 0)
		return -1;
	ctx->next_key_installed = 1;
	ctx->rekey_retries = 0;
	eloop_cancel_timeout(pwl_hs_ap_pairwise_rekey_timeout, ctx, NULL);
	if (pwl_hs_ap_send_ures(ctx) < 0)
		return -1;
	eloop_register_timeout(PWL_SIM_REKEY_RETRY_SEC, 0,
			       pwl_hs_ap_pairwise_rekey_timeout, ctx, NULL);
	return 0;
}

static int pwl_hs_ap_handle_uconf(struct pwl_hs_ap_sta_ctx *ctx,
				  const u8 *info, size_t len)
{
	u8 old_id;
	int ret;

	if (!ctx || !ctx->next_key_installed ||
	    !pwl_sim_has_header(info, len, "PLUC", PWL_SIM_UCONF_LEN) ||
	    WPA_GET_BE32(info + 5) != ctx->next_unicast_generation ||
	    info[9] != ctx->next_unicast_key_id ||
	    !pwl_sim_proof_ok(ctx->next_unicast_key, "UCONF", info, 10,
			      info + 10))
		return -1;
	ret = hostapd_drv_set_key(ctx->hapd->conf->iface, ctx->hapd,
				 WPA_ALG_PWL_SM4_OFB_CMAC, ctx->addr,
				 ctx->next_unicast_key_id, 0, 1, NULL, 0,
				 NULL, 0, KEY_FLAG_PAIRWISE_RX_TX_MODIFY);
	if (ret < 0)
		return -1;
	old_id = ctx->unicast_key_id;
	os_memcpy(ctx->unicast_key, ctx->next_unicast_key,
		  PWL_SIM_KEY_LEN);
	ctx->unicast_key_len = PWL_SIM_KEY_LEN;
	ctx->unicast_generation = ctx->next_unicast_generation;
	ctx->unicast_key_id = ctx->next_unicast_key_id;
	ctx->retiring_unicast_key_id = old_id;
	ctx->retiring_unicast_key = 1;
	ctx->rekey_in_progress = 0;
	ctx->next_key_installed = 0;
	ctx->rekey_retries = 0;
	forced_memzero(ctx->next_unicast_key, sizeof(ctx->next_unicast_key));
	eloop_cancel_timeout(pwl_hs_ap_pairwise_rekey_timeout, ctx, NULL);
	eloop_register_timeout(PWL_SIM_OLD_KEY_GRACE_SEC, 0,
			       pwl_hs_ap_pairwise_old_key_timeout, ctx, NULL);
	eloop_register_timeout(PWL_SIM_KEY_LIFETIME_SEC, 0,
			       pwl_hs_ap_pairwise_rekey_timeout, ctx, NULL);
	wpa_printf(MSG_INFO,
		   "PWL_LIFECYCLE_AP[%s]: PTK rotation committed sta=" MACSTR
		   " generation=%u keyid=%u old_keyid=%u",
		   ctx->hapd->conf->iface, MAC2STR(ctx->addr),
		   ctx->unicast_generation, ctx->unicast_key_id, old_id);
	return 0;
}

static int pwl_hs_ap_send_bnotify_all(struct pwl_hs_ap_group_ctx *group)
{
	u8 info[PWL_SIM_BNOTIFY_LEN];
	unsigned int i, sent = 0;

	if (!group || !group->hapd)
		return -1;
	pwl_sim_put_header(info, "PLBN");
	WPA_PUT_BE32(info + 5, group->next_generation);
	info[9] = group->next_key_id;
	os_memcpy(info + 10, group->next_gpn, PWL_SIM_GPN_LEN);
	os_memcpy(info + 26, group->next_nonce, PWL_SIM_NONCE_LEN);
	for (i = 0; i < PWL_HS_AP_MAX_STA_CTX; i++) {
		struct pwl_hs_ap_sta_ctx *sta = &pwl_hs_ap_sta_ctxs[i];

		if (!sta->in_use || sta->state != PWL_HS_AP_SM_COMPLETED ||
		    !sta->data_key_installed)
			continue;
		sta->bres_pending = 1;
		if (pwl_hs_ap_send_control(group->hapd, sta->addr,
					    PWL_HS_AP_TAG_BNOTIFY,
					    info, sizeof(info)) == 0)
			sent++;
	}
	return sent ? 0 : -1;
}

static void pwl_hs_ap_group_rekey_timeout(void *eloop_ctx,
					  void *timeout_ctx)
{
	struct pwl_hs_ap_group_ctx *group = eloop_ctx;
	unsigned int i;
	int ret;

	(void) timeout_ctx;
	if (!group || !group->key_installed || !group->hapd)
		return;
	if (!group->rekey_in_progress) {
		ret = hostapd_get_pwl_seqnum(group->hapd->conf->iface,
					     group->hapd, NULL,
					     pwl_hs_ap_group_kernel_idx(
						     group->key_id),
					     -1, group->gpn);
		if (ret < 0) {
			wpa_printf(MSG_WARNING,
				   "PWL_LIFECYCLE_AP[%s]: cannot read full current GPN keyid=%u ret=%d; GTK rotation deferred",
				   group->hapd->conf->iface, group->key_id, ret);
			goto retry_later;
		}
		group->next_generation = group->generation + 1;
		group->next_key_id = group->key_id == 1 ? 2 : 1;
		os_memcpy(group->next_gpn, group->gpn, PWL_SIM_GPN_LEN);
		pwl_sim_gpn_advance(group->next_gpn, 2);
		if (pwl_sim_random(group->next_nonce,
				   sizeof(group->next_nonce)) < 0 ||
		    pwl_sim_derive_group(group->next_nonce,
					 group->next_generation,
					 group->next_key_id,
					 group->next_key) < 0)
			goto retry_later;
		group->rekey_retries = 0;
		group->rekey_in_progress = 1;
	} else if (group->rekey_retries >= PWL_SIM_REKEY_MAX_RETRIES) {
		wpa_printf(MSG_WARNING,
			   "PWL_LIFECYCLE_AP[%s]: GTK rekey timeout generation=%u; retaining current GTK",
			   group->hapd->conf->iface, group->next_generation);
		for (i = 0; i < PWL_HS_AP_MAX_STA_CTX; i++)
			pwl_hs_ap_sta_ctxs[i].bres_pending = 0;
		group->rekey_in_progress = 0;
		forced_memzero(group->next_key, sizeof(group->next_key));
		goto retry_later;
	}
	group->rekey_retries++;
	(void) pwl_hs_ap_send_bnotify_all(group);
	eloop_register_timeout(PWL_SIM_REKEY_RETRY_SEC, 0,
			       pwl_hs_ap_group_rekey_timeout, group, NULL);
	return;

retry_later:
	eloop_register_timeout(PWL_SIM_GROUP_LIFETIME_SEC, 0,
			       pwl_hs_ap_group_rekey_timeout, group, NULL);
}

static void pwl_hs_ap_group_old_key_timeout(void *eloop_ctx,
					   void *timeout_ctx)
{
	struct pwl_hs_ap_group_ctx *group = eloop_ctx;
	int ret;

	(void) timeout_ctx;
	if (!group || !group->retiring_key || !group->hapd)
		return;
	ret = hostapd_drv_set_key(group->hapd->conf->iface, group->hapd,
				 WPA_ALG_NONE, NULL,
				 pwl_hs_ap_group_kernel_idx(
					 group->retiring_key_id),
				 0, 0, NULL, 0, NULL, 0, KEY_FLAG_GROUP);
	wpa_printf(ret < 0 ? MSG_WARNING : MSG_INFO,
		   "PWL_LIFECYCLE_AP[%s]: retired old GTK logical_keyid=%u kernel_keyidx=%d ret=%d",
		   group->hapd->conf->iface, group->retiring_key_id,
		   pwl_hs_ap_group_kernel_idx(group->retiring_key_id), ret);
	group->retiring_key = 0;
}

static int pwl_hs_ap_handle_bres(struct pwl_hs_ap_sta_ctx *ctx,
				 const u8 *info, size_t len)
{
	struct pwl_hs_ap_group_ctx *group = &pwl_hs_ap_group;
	unsigned int i;
	u8 old_id;
	int ret;

	if (!ctx || !ctx->bres_pending || !group->rekey_in_progress ||
	    !pwl_sim_has_header(info, len, "PLBR", PWL_SIM_BRES_LEN) ||
	    WPA_GET_BE32(info + 5) != group->next_generation ||
	    info[9] != group->next_key_id ||
	    !pwl_sim_proof_ok(group->next_key, "BRES", info, 10,
			      info + 10))
		return -1;
	ctx->bres_pending = 0;
	for (i = 0; i < PWL_HS_AP_MAX_STA_CTX; i++) {
		if (pwl_hs_ap_sta_ctxs[i].in_use &&
		    pwl_hs_ap_sta_ctxs[i].state == PWL_HS_AP_SM_COMPLETED &&
		    pwl_hs_ap_sta_ctxs[i].bres_pending)
			return 0;
	}
	ret = hostapd_drv_set_key(group->hapd->conf->iface, group->hapd,
				 WPA_ALG_PWL_SM4_OFB_CMAC, NULL,
				 pwl_hs_ap_group_kernel_idx(
					 group->next_key_id), 0, 1,
				 group->next_gpn, PWL_SIM_GPN_LEN,
				 group->next_key, PWL_SIM_KEY_LEN,
				 KEY_FLAG_GROUP_TX_DEFAULT);
	if (ret < 0)
		return -1;
	old_id = group->key_id;
	os_memcpy(group->key, group->next_key, PWL_SIM_KEY_LEN);
	os_memcpy(group->nonce, group->next_nonce, PWL_SIM_NONCE_LEN);
	os_memcpy(group->gpn, group->next_gpn, PWL_SIM_GPN_LEN);
	group->generation = group->next_generation;
	group->key_id = group->next_key_id;
	group->retiring_key_id = old_id;
	group->retiring_key = 1;
	group->rekey_in_progress = 0;
	group->rekey_retries = 0;
	forced_memzero(group->next_key, sizeof(group->next_key));
	eloop_cancel_timeout(pwl_hs_ap_group_rekey_timeout, group, NULL);
	eloop_register_timeout(PWL_SIM_OLD_KEY_GRACE_SEC, 0,
			       pwl_hs_ap_group_old_key_timeout, group, NULL);
	eloop_register_timeout(PWL_SIM_GROUP_LIFETIME_SEC, 0,
			       pwl_hs_ap_group_rekey_timeout, group, NULL);
	wpa_printf(MSG_INFO,
		   "PWL_LIFECYCLE_AP[%s]: GTK rotation committed generation=%u logical_keyid=%u kernel_keyidx=%d old_logical_keyid=%u old_kernel_keyidx=%d",
		   group->hapd->conf->iface, group->generation,
		   group->key_id, pwl_hs_ap_group_kernel_idx(group->key_id),
		   old_id, pwl_hs_ap_group_kernel_idx(old_id));
	return 0;
}

static void pwl_hs_ap_pn_monitor_timeout(void *eloop_ctx,
					 void *timeout_ctx)
{
	struct pwl_hs_ap_sta_ctx *ctx = eloop_ctx;
	u8 pn[PWL_SIM_GPN_LEN];
	int ret;

	(void) timeout_ctx;
	if (!ctx || !ctx->in_use || !ctx->hapd ||
	    ctx->state != PWL_HS_AP_SM_COMPLETED ||
	    !ctx->data_key_installed)
		return;
	ret = hostapd_get_pwl_seqnum(ctx->hapd->conf->iface, ctx->hapd,
				     ctx->addr, ctx->unicast_key_id, -1, pn);
	if (ret == 0 && pwl_sim_pn_rekey_required(pn)) {
		wpa_printf(MSG_WARNING,
			   "PWL_PN_REKEY_AP[%s]: pairwise PN low-half near wrap sta="
			   MACSTR " keyid=%u; forcing full UK/PWLsec reauthentication",
			   ctx->hapd->conf->iface, MAC2STR(ctx->addr),
			   ctx->unicast_key_id);
		hostapd_drv_sta_deauth(ctx->hapd, ctx->addr,
				       WLAN_REASON_PREV_AUTH_NOT_VALID);
		return;
	}
	if (ret < 0)
		wpa_printf(MSG_WARNING,
			   "PWL_PN_REKEY_AP[%s]: pairwise full-PN query failed sta="
			   MACSTR " ret=%d; retrying monitor",
			   ctx->hapd->conf->iface, MAC2STR(ctx->addr), ret);
	eloop_register_timeout(PWL_SIM_PN_MONITOR_SEC, 0,
			       pwl_hs_ap_pn_monitor_timeout, ctx, NULL);
}

static void pwl_hs_ap_group_pn_monitor_timeout(void *eloop_ctx,
					       void *timeout_ctx)
{
	struct pwl_hs_ap_group_ctx *group = eloop_ctx;
	u8 pn[PWL_SIM_GPN_LEN];
	struct hostapd_data *hapd;
	unsigned int i;
	int ret;

	(void) timeout_ctx;
	if (!group || !group->hapd || !group->key_installed)
		return;
	hapd = group->hapd;
	ret = hostapd_get_pwl_seqnum(hapd->conf->iface, hapd, NULL,
				     pwl_hs_ap_group_kernel_idx(group->key_id),
				     -1, pn);
	if (ret == 0 && pwl_sim_pn_rekey_required(pn)) {
		wpa_printf(MSG_WARNING,
			   "PWL_PN_REKEY_AP[%s]: group PN low-half near wrap logical_keyid=%u; rotating bootstrap GTK and forcing UK/PWLsec reauthentication",
			   hapd->conf->iface, group->key_id);
		for (i = 0; i < PWL_HS_AP_MAX_STA_CTX; i++) {
			struct pwl_hs_ap_sta_ctx *sta = &pwl_hs_ap_sta_ctxs[i];

			if (sta->in_use && sta->state == PWL_HS_AP_SM_COMPLETED)
				hostapd_drv_sta_deauth(hapd, sta->addr,
						       WLAN_REASON_PREV_AUTH_NOT_VALID);
		}
		pwl_hs_ap_remove_group_key(hapd, hapd->conf->iface);
		if (pwl_hs_ap_prepare_bootstrap_group_key(hapd) < 0)
			wpa_printf(MSG_ERROR,
				   "PWL_PN_REKEY_AP[%s]: fail closed: replacement bootstrap GTK failed",
				   hapd->conf->iface);
		return;
	}
	if (ret < 0)
		wpa_printf(MSG_WARNING,
			   "PWL_PN_REKEY_AP[%s]: group full-PN query failed ret=%d; retrying monitor",
			   hapd->conf->iface, ret);
	eloop_register_timeout(PWL_SIM_PN_MONITOR_SEC, 0,
			       pwl_hs_ap_group_pn_monitor_timeout,
			       group, NULL);
}

static void pwl_hs_ap_schedule_lifecycle(struct pwl_hs_ap_sta_ctx *ctx)
{
	if (!ctx || !ctx->hapd)
		return;
	if (!pwl_ukey_is_real()) {
		eloop_cancel_timeout(pwl_hs_ap_pairwise_rekey_timeout, ctx, NULL);
		eloop_register_timeout(PWL_SIM_KEY_LIFETIME_SEC, 0,
				       pwl_hs_ap_pairwise_rekey_timeout, ctx, NULL);
		if (!pwl_hs_ap_group.hapd)
			pwl_hs_ap_group.hapd = ctx->hapd;
		if (!pwl_hs_ap_group.rekey_in_progress) {
			eloop_cancel_timeout(pwl_hs_ap_group_rekey_timeout,
					     &pwl_hs_ap_group, NULL);
			eloop_register_timeout(PWL_SIM_GROUP_LIFETIME_SEC, 0,
					       pwl_hs_ap_group_rekey_timeout,
					       &pwl_hs_ap_group, NULL);
		}
	}
	eloop_cancel_timeout(pwl_hs_ap_pn_monitor_timeout, ctx, NULL);
	eloop_register_timeout(PWL_SIM_PN_MONITOR_SEC, 0,
			       pwl_hs_ap_pn_monitor_timeout, ctx, NULL);
	eloop_cancel_timeout(pwl_hs_ap_group_pn_monitor_timeout,
			     &pwl_hs_ap_group, NULL);
	eloop_register_timeout(PWL_SIM_PN_MONITOR_SEC, 0,
			       pwl_hs_ap_group_pn_monitor_timeout,
			       &pwl_hs_ap_group, NULL);
	wpa_printf(MSG_INFO,
		   "PWL_LIFECYCLE_AP[%s]: scheduled PTK=%us GTK=%us PN-monitor=%us sta="
		   MACSTR " provider=%s", ctx->hapd->conf->iface,
		   PWL_SIM_KEY_LIFETIME_SEC, PWL_SIM_GROUP_LIFETIME_SEC,
		   PWL_SIM_PN_MONITOR_SEC, MAC2STR(ctx->addr),
		   pwl_ukey_mode_name());
}

static int pwl_hs_ap_parse_pwl_set(const char *ifname,
				   const u8 *pwl_set, size_t pwl_set_len,
				   struct pwl_hs_ap_inner_result *res)
{
	size_t pos = 0;
	unsigned int idx = 0;
	u8 seen[256] = { 0 };

	if (!pwl_set || !pwl_set_len || !res)
		return -1;
	while (pos < pwl_set_len) {
		u8 tag;
		size_t info_len = 0;
		size_t varlen_len = 0;
		const u8 *info;

		if (pwl_set_len - pos < 2) {
			wpa_printf(MSG_INFO,
				   "PWL_HS_AP_PDF_IE[%s]: trailing malformed PWL IE bytes offset=%zu remaining=%zu",
				   ifname, pos, pwl_set_len - pos);
			return -1;
		}

		tag = pwl_set[pos++];
		if (seen[tag]++)
			return -1;
		if (pwl_hs_ap_decode_varlen(pwl_set + pos, pwl_set_len - pos,
					    &info_len, &varlen_len) < 0 ||
		    varlen_len + info_len > pwl_set_len - pos) {
			wpa_printf(MSG_INFO,
				   "PWL_HS_AP_PDF_IE[%s]: malformed pwl_ie[%u] offset=%zu tag=0x%02x remaining=%zu",
				   ifname, idx, pos - 1, tag, pwl_set_len - pos);
			return -1;
		}

		if (!info_len || info_len > PWL_HS_AP_MAX_API_BUF)
			return -1;
		pos += varlen_len;
		info = pwl_set + pos;
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_PDF_IE[%s]: pwl_ie[%u] offset=%zu tag=0x%02x name=%s varlen_bytes=%zu info_len=%zu",
			   ifname, idx, pos - 1 - varlen_len,
			   tag, pwl_hs_ap_tag_txt(tag), varlen_len, info_len);
		if (tag == PWL_HS_AP_TAG_AUTH_ALG)
			pwl_hs_ap_log_bytes_summary(ifname, "public_pwl_ie_info",
						    info, info_len);

		switch (tag) {
		case PWL_HS_AP_TAG_STDIE:
			if (res->stdie_seen || !info_len ||
			    info_len > sizeof(res->stdie))
				return -1;
			res->stdie_seen = 1;
			os_memcpy(res->stdie, info, info_len);
			res->stdie_len = info_len;
			break;
		case PWL_HS_AP_TAG_AUTH_ALG:
			if (res->auth_alg_seen || info_len > sizeof(res->auth_alg))
				return -1;
			res->auth_alg_seen = 1;
			os_memcpy(res->auth_alg, info, info_len);
			res->auth_alg_len = info_len;
			break;
		case PWL_HS_AP_TAG_AUTH_REQ:
			if (res->auth_req_seen || !info_len ||
			    info_len > sizeof(res->auth_req))
				return -1;
			res->auth_req_seen = 1;
			os_memcpy(res->auth_req, info, info_len);
			res->auth_req_len = info_len;
			break;
		case PWL_HS_AP_TAG_AUTH_RES:
			res->auth_res_seen = 1;
			break;
		case PWL_HS_AP_TAG_AUTH_CONF:
			res->auth_conf_seen = 1;
			if (info_len <= sizeof(res->auth_conf)) {
				os_memcpy(res->auth_conf, info, info_len);
				res->auth_conf_len = info_len;
			}
			break;
		case PWL_HS_AP_TAG_UIND:
			if (info_len <= sizeof(res->uind)) {
				os_memcpy(res->uind, info, info_len);
				res->uind_len = info_len;
			}
			break;
		case PWL_HS_AP_TAG_UREQ:
			if (info_len <= sizeof(res->ureq)) {
				os_memcpy(res->ureq, info, info_len);
				res->ureq_len = info_len;
			}
			break;
		case PWL_HS_AP_TAG_URES:
			if (info_len <= sizeof(res->ures)) {
				os_memcpy(res->ures, info, info_len);
				res->ures_len = info_len;
			}
			break;
		case PWL_HS_AP_TAG_UCONF:
			if (info_len <= sizeof(res->uconf)) {
				os_memcpy(res->uconf, info, info_len);
				res->uconf_len = info_len;
			}
			break;
		case PWL_HS_AP_TAG_BNOTIFY:
			res->bnotify_seen = 1;
			break;
		case PWL_HS_AP_TAG_BRES:
			res->bres_seen = 1;
			if (info_len <= sizeof(res->bres)) {
				os_memcpy(res->bres, info, info_len);
				res->bres_len = info_len;
			}
			break;
		default:
			res->unknown_tag_seen = 1;
			break;
		}
		if (!res->inferred_msg)
			res->inferred_msg = pwl_hs_ap_msg_type_from_tag(tag);

		pos += info_len;
		idx++;
	}

	res->pwl_ie_count = idx;
	return 0;
}

static int pwl_hs_ap_validate_msg1(struct hostapd_data *hapd,
				   const u8 *sta_addr,
				   struct pwl_hs_ap_inner_result *res)
{
	struct sta_info *sta;
	u16 compat_aa;
	unsigned int expected_count;
	const char *ifname = hapd && hapd->conf ? hapd->conf->iface : "?";

	if (!hapd || !sta_addr || !res || !res->fixed_match ||
	    res->inferred_msg != PWL_HS_AP_MSG1 || !res->stdie_seen ||
	    !res->auth_req_seen || res->auth_res_seen || res->auth_conf_seen ||
	    res->bnotify_seen || res->bres_seen || res->uind_len || res->ureq_len ||
	    res->ures_len || res->uconf_len || res->unknown_tag_seen)
		goto fail;
	expected_count = res->auth_alg_seen ? 3 : 2;
	if (res->pwl_ie_count != expected_count ||
	    pwl_ap_parse_msg1_stdie(res->stdie, res->stdie_len,
				    &res->msg1_rsne) < 0)
		goto fail;

	sta = ap_get_sta(hapd, sta_addr);
	if (!sta || !(sta->flags & WLAN_STA_ASSOC) ||
	    sta->auth_alg != WLAN_AUTH_OPEN)
		goto fail;
	res->selected_aa = 0;
	if (res->auth_alg_seen) {
		if (res->auth_alg_len != 2)
			goto fail;
		compat_aa = WPA_GET_BE16(res->auth_alg);
		if (compat_aa != res->selected_aa)
			goto fail;
	}

	res->msg1_params_valid = 1;
	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_MSG1_VALIDATE[%s]: valid sta=" MACSTR
		   " cipher=%u akm=%u aa=%u pmkid_list_len=%zu rsn_cap=0x%04x group_mgmt=%d",
		   ifname, MAC2STR(sta_addr), res->msg1_rsne.selected_cipher,
		   res->msg1_rsne.selected_akm, res->selected_aa,
		   res->msg1_rsne.pmkid_list_len,
		   res->msg1_rsne.rsn_capabilities,
		   res->msg1_rsne.group_mgmt_cipher_present);
	return 0;

fail:
	wpa_printf(MSG_WARNING,
		   "PWL_HS_AP_MSG1_VALIDATE[%s]: reject malformed or unsupported MSG1 sta="
		   MACSTR, ifname, MAC2STR(sta_addr));
	return -1;
}

static int pwl_hs_ap_parse_inner_framebody(const char *ifname,
					   const u8 *plain, size_t plain_len,
					   struct pwl_hs_ap_inner_result *res)
{
	u8 pwl_set[PWL_HS_AP_MAX_PWL_SET_LEN];
	size_t pwl_set_len = 0;
	size_t pos = PWL_HS_AP_INNER_FIXED_LEN;
	unsigned int sec_idx = 0;
	int may_fragment = 0;

	if (!res)
		return -1;
	os_memset(res, 0, sizeof(*res));
	if (!plain || plain_len < PWL_HS_AP_INNER_FIXED_LEN) {
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_PDF_INNER[%s]: too short plain_len=%zu min=%u",
			   ifname, plain_len,
			   (unsigned int) PWL_HS_AP_INNER_FIXED_LEN);
		return -1;
	}

	res->fixed_match = plain[0] == 0xaa && plain[1] == 0xaa &&
		plain[2] == 0x03 && plain[3] == 0x00 && plain[4] == 0x00 &&
		plain[5] == 0x00 &&
		WPA_GET_BE16(plain + 6) == PWL_HS_AP_ETHERTYPE &&
		WPA_GET_BE16(plain + 8) == PWL_HS_AP_VERSION;

	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_PDF_INNER[%s]: fixed dsap=0x%02x ssap=0x%02x control=0x%02x tunnel=%02x:%02x:%02x ethertype=0x%04x version=0x%04x fixed_match=%d plain_len=%zu",
		   ifname, plain[0], plain[1], plain[2],
		   plain[3], plain[4], plain[5], WPA_GET_BE16(plain + 6),
		   WPA_GET_BE16(plain + 8), res->fixed_match, plain_len);

	if (!res->fixed_match)
		return -1;
	while (pos + 2 <= plain_len) {
		u8 eid = plain[pos++];
		u8 elen = plain[pos++];
		const u8 *edata = plain + pos;

		if (elen > plain_len - pos) {
			wpa_printf(MSG_INFO,
				   "PWL_HS_AP_PDF_INNER[%s]: secondary_ie[%u] truncated eid=0x%02x len=%u remaining=%zu",
				   ifname, sec_idx, eid, elen, plain_len - pos);
			return -1;
		}

		if (eid == PWL_HS_AP_EID) {
			u8 oui0 = elen >= 1 ? edata[0] : 0;
			u8 oui1 = elen >= 2 ? edata[1] : 0;
			u8 oui2 = elen >= 3 ? edata[2] : 0;
			u8 oui_type = elen >= 4 ? edata[3] : 0;
			size_t frag_len = elen >= 4 ? elen - 4 : 0;
			int oui_match = elen >= 4 && oui0 == PWL_HS_AP_OUI0 &&
				oui1 == PWL_HS_AP_OUI1 && oui2 == PWL_HS_AP_OUI2 &&
				oui_type == PWL_HS_AP_OUI_TYPE;

			if (!oui_match || !frag_len || sec_idx != 0)
				return -1;
			res->vendor_ie_count++;
			wpa_printf(MSG_INFO,
				   "PWL_HS_AP_PDF_INNER[%s]: vendor_ie[%u] eid=0x%02x len=%u oui=%02x:%02x:%02x oui_type=0x%02x oui_match=%d pwl_fragment_len=%zu",
				   ifname, sec_idx, eid, elen, oui0, oui1, oui2,
				   oui_type, oui_match, frag_len);
			if (oui_match && frag_len) {
				if (pwl_set_len + frag_len > sizeof(pwl_set)) {
					wpa_printf(MSG_INFO,
						   "PWL_HS_AP_PDF_INNER[%s]: PWL set overflow vendor_fragment_len=%zu current=%zu limit=%zu",
						   ifname, frag_len, pwl_set_len,
						   sizeof(pwl_set));
					return -1;
				}
				os_memcpy(pwl_set + pwl_set_len, edata + 4,
					  frag_len);
				pwl_set_len += frag_len;
			}
		} else if (eid == PWL_HS_AP_FID) {
			if (!may_fragment || !elen)
				return -1;
			res->fragment_ie_count++;
			wpa_printf(MSG_INFO,
				   "PWL_HS_AP_PDF_INNER[%s]: fragment_ie[%u] eid=0x%02x len=%u",
				   ifname, sec_idx, eid, elen);
			if (pwl_set_len + elen > sizeof(pwl_set)) {
				wpa_printf(MSG_INFO,
					   "PWL_HS_AP_PDF_INNER[%s]: PWL set overflow fragment_len=%u current=%zu limit=%zu",
					   ifname, elen, pwl_set_len,
					   sizeof(pwl_set));
				return -1;
			}
			os_memcpy(pwl_set + pwl_set_len, edata, elen);
			pwl_set_len += elen;
		} else {
			wpa_printf(MSG_INFO,
				   "PWL_HS_AP_PDF_INNER[%s]: unknown secondary_ie[%u] eid=0x%02x len=%u",
				   ifname, sec_idx, eid, elen);
			return -1;
		}

		may_fragment = elen == 255;
		pos += elen;
		sec_idx++;
	}
	if (pos != plain_len)
		return -1;

	res->pwl_set_len = pwl_set_len;
	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_PDF_INNER[%s]: reassembled_pwl_set_len=%zu vendor_ie_count=%u fragment_ie_count=%u",
		   ifname, pwl_set_len, res->vendor_ie_count,
		   res->fragment_ie_count);
	if (pwl_hs_ap_parse_pwl_set(ifname, pwl_set, pwl_set_len, res) < 0)
		return -1;
	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_PDF_IE[%s]: summary inferred_msg=%s(%u) stdie=%d auth_alg=%d auth_req=%d auth_req_len=%zu auth_res=%d auth_conf=%d bnotify=%d bres=%d pwl_ie_count=%u",
		   ifname, pwl_hs_ap_msg_type_txt(res->inferred_msg),
		   res->inferred_msg, res->stdie_seen, res->auth_alg_seen,
		   res->auth_req_seen, res->auth_req_len, res->auth_res_seen,
		   res->auth_conf_seen, res->bnotify_seen, res->bres_seen,
		   res->pwl_ie_count);

	return 0;
}

static void pwl_hs_ap_dispatch(struct hostapd_data *hapd, const u8 *src_addr,
                               const u8 *payload, size_t payload_len,
                               int stripped_eth, int stripped_snap)
{
	u8 plain[PWL_HS_AP_MAX_FRAMEBODY_LEN];
	u8 mic_input[PWL_HS_AP_OUTER_PREFIX_MAX_LEN + PWL_HS_AP_MAX_FRAMEBODY_LEN];
	u8 mic[PWL_HS_AP_MIC_LEN];
	struct pwl_hs_ap_inner_result inner;
	struct pwl_hs_ap_sta_ctx *sm;
	struct sta_info *sta;
	const u8 *pn, *key;
	size_t len;
	int new_group = 0;
	const char *reason = "invalid frame";
	const char *ifname = hapd && hapd->conf ? hapd->conf->iface : "?";

	(void) stripped_eth;
	(void) stripped_snap;
	if (!hapd || !src_addr || !payload)
		return;
	sta = ap_get_sta(hapd, src_addr);
	if (!sta || !(sta->flags & WLAN_STA_ASSOC)) {
		pwl_hs_ap_abort(hapd, src_addr, "unassociated STA");
		return;
	}
	sm = pwl_hs_ap_get_sta_ctx(src_addr, 0);
	if (sm && sm->hapd != hapd)
		return;
	if (payload_len < 2 + PWL_HS_AP_PN_LEN + PWL_HS_AP_MIC_LEN +
	    PWL_HS_AP_INNER_FIXED_LEN || payload_len > PWL_HS_AP_MAX_OUTER_LEN ||
	    payload[0] != PWL_HS_AP_PC_MSB || payload[1] != PWL_HS_AP_PC_LSB)
		goto fail;
	pn = payload + 2;
	len = payload_len - 2 - PWL_HS_AP_PN_LEN - PWL_HS_AP_MIC_LEN;
	key = pwl_ukey_get_outer_key();
	if (!key || pwl_sm4_ofb(key, pn, pn + PWL_HS_AP_PN_LEN, len, plain) != 1)
		goto fail;
	os_memcpy(mic_input, payload, 2 + PWL_HS_AP_PN_LEN);
	os_memcpy(mic_input + 2 + PWL_HS_AP_PN_LEN, plain, len);
	if (pwl_sm4_cbcmac(key + 16, mic_input, 2 + PWL_HS_AP_PN_LEN + len,
			   mic) != 1 ||
	    os_memcmp_const(mic, payload + payload_len - sizeof(mic), sizeof(mic)))
		goto fail;
	if (pwl_hs_ap_parse_inner_framebody(ifname, plain, len, &inner) < 0)
		goto fail;

	if (inner.inferred_msg == PWL_HS_AP_MSG1) {
		/* Completed associations never restart or re-encrypt a handshake. */
		if (sm && sm->state == PWL_HS_AP_SM_COMPLETED)
			return;
		if (pwl_hs_ap_validate_msg1(hapd, src_addr, &inner) < 0)
			goto fail;
		if (sm && sm->state == PWL_HS_AP_SM_MSG2_SENT) {
			if (sm->msg1_frame_len != payload_len ||
			    os_memcmp(sm->msg1_frame, payload, payload_len)) {
				reason = "MSG1 changed during handshake";
				goto fail;
			}
			/* Exact retransmission: cached ciphertext and PN, no timer reset. */
			if (pwl_hs_ap_resend_msg2(sm, "duplicate MSG1") < 0)
				goto fail;
			return;
		}
		if (sta->pwl_mgmt_pn_valid &&
		    os_memcmp(pn, sta->pwl_mgmt_pn_highwater, PWL_HS_AP_PN_LEN) <= 0) {
			reason = "MSG1 PN replay";
			goto fail;
		}
		sm = pwl_hs_ap_get_sta_ctx(src_addr, 1);
		if (!sm)
			goto fail;
		sm->hapd = hapd;
		if (pwl_ap_pn_add(pn, 1, sm->msg2_pn) < 0 ||
		    pwl_ap_pn_add(pn, 2, sm->msg3_pn) < 0) {
			reason = "PN overflow";
			goto fail;
		}
		os_memcpy(sm->msg1_pn, pn, PWL_HS_AP_PN_LEN);
		os_memcpy(sm->msg1_frame, payload, payload_len);
		sm->msg1_frame_len = payload_len;
		sm->negotiated_rsne = inner.msg1_rsne;
		/* Retain this reservation after failure to prevent PN reuse. */
		os_memcpy(sta->pwl_mgmt_pn_highwater, sm->msg3_pn, PWL_HS_AP_PN_LEN);
		sta->pwl_mgmt_pn_valid = 1;
		sm->msg1_count++;
		sm->last_auth_req_len = inner.auth_req_len;
		ap_sta_set_authorized(hapd, sta, 0);
		if (hostapd_set_authorized(hapd, sta, 0) < 0)
			goto fail;
		pwl_hs_ap_sm_set_state(ifname, sm, PWL_HS_AP_SM_MSG1_RCVD, "valid MSG1");
		if (pwl_hs_ap_send_msg2(hapd, src_addr, &inner) < 0) {
			reason = "MSG2 build/send failed";
			goto fail;
		}
		sm->msg2_count++;
		pwl_hs_ap_sm_set_state(ifname, sm, PWL_HS_AP_SM_MSG2_SENT, "MSG2 sent");
		return;
	}

	if (inner.inferred_msg == PWL_HS_AP_MSG3) {
		struct pwl_ap_rsne_fields rsne;
		if (!sm || (sm->state != PWL_HS_AP_SM_MSG2_SENT &&
			    sm->state != PWL_HS_AP_SM_COMPLETED) ||
		    os_memcmp(pn, sm->msg3_pn, PWL_HS_AP_PN_LEN) ||
		    !inner.auth_conf_seen || !inner.bres_seen ||
		    inner.pwl_ie_count != (inner.stdie_seen ? 3U : 2U) ||
		    (inner.stdie_seen &&
		     (pwl_ap_parse_msg1_stdie(inner.stdie, inner.stdie_len, &rsne) < 0 ||
		      rsne.rsn_capabilities != sm->negotiated_rsne.rsn_capabilities ||
		      rsne.group_mgmt_cipher_present != sm->negotiated_rsne.group_mgmt_cipher_present))) {
			reason = "invalid MSG3 tags/PN/RSNE";
			goto fail;
		}
		/* Verify duplicates too, but never reinstall or deauthorize. */
		if (pwl_hs_ap_confirm_ukey(ifname, sm, &inner) < 0) {
			reason = "AuthConf/BRes mismatch";
			goto fail;
		}
		if (sm->state == PWL_HS_AP_SM_COMPLETED)
			return;
		eloop_cancel_timeout(pwl_hs_ap_msg2_retry_timeout, sm, NULL);
		new_group = pwl_hs_ap_group.bootstrap || !pwl_hs_ap_group.key_installed;
		if (pwl_hs_ap_install_ofb_cmac_key(hapd, sm, ifname) < 0 ||
		    pwl_hs_ap_authorize_sta(hapd, src_addr, ifname) < 0) {
			reason = "PTK/GTK/authorization commit failed";
			goto fail;
		}
		os_memcpy(sm->control_pn, sm->msg2_pn, PWL_HS_AP_PN_LEN);
		os_memcpy(sm->control_rx_pn, sm->msg3_pn, PWL_HS_AP_PN_LEN);
		sm->msg3_count++;
		pwl_hs_ap_sm_set_state(ifname, sm, PWL_HS_AP_SM_COMPLETED,
				       "MSG3 AuthConf+BRes verified; PTK/GTK authorized");
		pwl_hs_ap_schedule_lifecycle(sm);
		return;
	}

	/* Existing simulated lifecycle is isolated from formal-UKey interop. */
	if (sm && sm->state == PWL_HS_AP_SM_COMPLETED && !pwl_ukey_is_real() &&
	    inner.pwl_ie_count == 1 &&
	    os_memcmp(pn, sm->control_rx_pn, PWL_HS_AP_PN_LEN) > 0) {
		int ret = -1;
		if (inner.ureq_len)
			ret = pwl_hs_ap_handle_ureq(sm, inner.ureq, inner.ureq_len);
		else if (inner.uconf_len)
			ret = pwl_hs_ap_handle_uconf(sm, inner.uconf, inner.uconf_len);
		else if (inner.bres_len)
			ret = pwl_hs_ap_handle_bres(sm, inner.bres, inner.bres_len);
		if (!ret)
			os_memcpy(sm->control_rx_pn, pn, PWL_HS_AP_PN_LEN);
		return;
	}
fail:
	new_group = new_group && sm && sm->initial_group_attempted;
	pwl_hs_ap_abort(hapd, src_addr, reason);
	if (new_group) {
		/* Only this transaction's GTK; established peers' shared GTK survives. */
		pwl_hs_ap_group.key_installed = 1; /* delete even a partial install */
		pwl_hs_ap_remove_group_key(hapd, ifname);
		(void) pwl_hs_ap_prepare_bootstrap_group_key(hapd);
	}
}

static void wapi_rx_receive(void *ctx, const u8 *src_addr,
			    const u8 *buf, size_t len)
{
	struct hostapd_data *hapd = ctx;
	const char *ifname = (hapd && hapd->conf) ? hapd->conf->iface : "?";
	const u16 pw_ethertype = PWL_HS_AP_ETHERTYPE;
	const size_t eth_hdr_len = 14;
	const size_t snap_len = 8;
	const u8 *payload = buf;
	size_t payload_len = len;
	int stripped_eth = 0;
	int stripped_snap = 0;
	int eth_match = 0;
	int snap_match = 0;

	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_RX_HIT[%s]: ============================================================",
		   ifname);
	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_RX_HIT[%s]: AP RECEIVED RAW 0x88B4 FRAME FROM STA " MACSTR " raw_len=%zu",
		   ifname, MAC2STR(src_addr), len);
	wpa_printf(MSG_INFO,
		   "PWL_HS_AP_RX_HIT[%s]: ============================================================",
		   ifname);
	wpa_hexdump(MSG_MSGDUMP, "PWL_HS_AP raw frame", buf, len);

	if (payload_len >= eth_hdr_len) {
		eth_match = WPA_GET_BE16(payload + 12) == pw_ethertype;
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_FRAME_DETAIL[%s]: carrier_ethernet_probe available=1 present=%d dst="
			   MACSTR " src=" MACSTR " ethertype=0x%04x match_88b4=%d",
			   ifname, eth_match, MAC2STR(payload),
			   MAC2STR(payload + ETH_ALEN), WPA_GET_BE16(payload + 12),
			   eth_match);
	} else {
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_FRAME_DETAIL[%s]: carrier_ethernet_probe available=0 present=0 raw_len=%zu",
			   ifname, payload_len);
	}

	if (eth_match) {
		if (os_memcmp(payload, hapd->own_addr, ETH_ALEN) ||
		    os_memcmp(payload + ETH_ALEN, src_addr, ETH_ALEN))
			return;
		payload += eth_hdr_len;
		payload_len -= eth_hdr_len;
		stripped_eth = 1;
	}

	if (payload_len >= snap_len) {
		snap_match = payload[0] == 0xaa && payload[1] == 0xaa &&
			payload[2] == 0x03 && payload[3] == 0x00 &&
			payload[4] == 0x00 && payload[5] == 0x00 &&
			WPA_GET_BE16(payload + 6) == pw_ethertype;
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_FRAME_DETAIL[%s]: carrier_snap_probe available=1 present=%d dsap=0x%02x ssap=0x%02x control=0x%02x snap_oui=%02x:%02x:%02x ethertype=0x%04x match_88b4=%d",
			   ifname, snap_match, payload[0], payload[1],
			   payload[2], payload[3], payload[4], payload[5],
			   WPA_GET_BE16(payload + 6), snap_match);
	} else {
		wpa_printf(MSG_INFO,
			   "PWL_HS_AP_FRAME_DETAIL[%s]: carrier_snap_probe available=0 present=0 payload_len=%zu",
			   ifname, payload_len);
	}

	if (snap_match) {
		payload += snap_len;
		payload_len -= snap_len;
		stripped_snap = 1;
	}

	wpa_printf(MSG_INFO,
		   "PWL_HS_AP[%s]: RX summary payload_len=%zu stripped_eth=%d stripped_snap=%d parser=pdf_outer_inner",
		   ifname, payload_len, stripped_eth, stripped_snap);

	pwl_hs_ap_dispatch(hapd, src_addr, payload, payload_len,
			   stripped_eth, stripped_snap);
}
//1201 end

int hostapd_for_each_interface(struct hapd_interfaces *interfaces,
			       int (*cb)(struct hostapd_iface *iface,
					 void *ctx), void *ctx)
{
	size_t i;
	int ret;

	for (i = 0; i < interfaces->count; i++) {
		if (!interfaces->iface[i])
			continue;
		ret = cb(interfaces->iface[i], ctx);
		if (ret)
			return ret;
	}

	return 0;
}


struct hostapd_data * hostapd_mbssid_get_tx_bss(struct hostapd_data *hapd)
{
	if (hapd->iconf->mbssid)
		return hapd->iface->bss[0];

	return hapd;
}


int hostapd_mbssid_get_bss_index(struct hostapd_data *hapd)
{
	if (hapd->iconf->mbssid) {
		size_t i;

		for (i = 1; i < hapd->iface->num_bss; i++)
			if (hapd->iface->bss[i] == hapd)
				return i;
	}

	return 0;
}


void hostapd_reconfig_encryption(struct hostapd_data *hapd)
{
	if (hapd->wpa_auth)
		return;

	hostapd_set_privacy(hapd, 0);
#ifdef CONFIG_WEP
	hostapd_setup_encryption(hapd->conf->iface, hapd);
#endif /* CONFIG_WEP */
}


static void hostapd_reload_bss(struct hostapd_data *hapd)
{
	struct hostapd_ssid *ssid;

	if (!hapd->started)
		return;

	if (hapd->conf->wmm_enabled < 0)
		hapd->conf->wmm_enabled = hapd->iconf->ieee80211n |
			hapd->iconf->ieee80211ax;

#ifndef CONFIG_NO_RADIUS
	radius_client_reconfig(hapd->radius, hapd->conf->radius);
#endif /* CONFIG_NO_RADIUS */

	ssid = &hapd->conf->ssid;

	hostapd_set_freq(hapd, hapd->iconf->hw_mode, hapd->iface->freq,
			 hapd->iconf->channel,
			 hapd->iconf->enable_edmg,
			 hapd->iconf->edmg_channel,
			 hapd->iconf->ieee80211n,
			 hapd->iconf->ieee80211ac,
			 hapd->iconf->ieee80211ax,
			 hapd->iconf->ieee80211be,
			 hapd->iconf->secondary_channel,
			 hostapd_get_oper_chwidth(hapd->iconf),
			 hostapd_get_oper_centr_freq_seg0_idx(hapd->iconf),
			 hostapd_get_oper_centr_freq_seg1_idx(hapd->iconf));

	if (hapd->iface->current_mode) {
		if (hostapd_prepare_rates(hapd->iface, hapd->iface->current_mode)) {
			wpa_printf(MSG_ERROR, "Failed to prepare rates table.");
			hostapd_logger(hapd, NULL, HOSTAPD_MODULE_IEEE80211,
				       HOSTAPD_LEVEL_WARNING,
				       "Failed to prepare rates table.");
		}
	}

	if (!ssid->wpa_psk_set && ssid->wpa_psk && !ssid->wpa_psk->next &&
	    ssid->wpa_passphrase_set && ssid->wpa_passphrase) {
		/*
		 * Force PSK to be derived again since SSID or passphrase may
		 * have changed.
		 */
		hostapd_config_clear_wpa_psk(&hapd->conf->ssid.wpa_psk);
	}
	if (hostapd_setup_wpa_psk(hapd->conf)) {
		wpa_printf(MSG_ERROR, "Failed to re-configure WPA PSK "
			   "after reloading configuration");
	}

	if (hapd->conf->ieee802_1x || hapd->conf->wpa)
		hostapd_set_drv_ieee8021x(hapd, hapd->conf->iface, 1);
	else
		hostapd_set_drv_ieee8021x(hapd, hapd->conf->iface, 0);

	if ((hapd->conf->wpa || hapd->conf->osen) && hapd->wpa_auth == NULL) {
		hostapd_setup_wpa(hapd);
		if (hapd->wpa_auth)
			wpa_init_keys(hapd->wpa_auth);
	} else if (hapd->conf->wpa) {
		const u8 *wpa_ie;
		size_t wpa_ie_len;
		hostapd_reconfig_wpa(hapd);
		wpa_ie = wpa_auth_get_wpa_ie(hapd->wpa_auth, &wpa_ie_len);
		if (hostapd_set_generic_elem(hapd, wpa_ie, wpa_ie_len))
			wpa_printf(MSG_ERROR, "Failed to configure WPA IE for "
				   "the kernel driver.");
	} else if (hapd->wpa_auth) {
		wpa_deinit(hapd->wpa_auth);
		hapd->wpa_auth = NULL;
		hostapd_set_privacy(hapd, 0);
#ifdef CONFIG_WEP
		hostapd_setup_encryption(hapd->conf->iface, hapd);
#endif /* CONFIG_WEP */
		hostapd_set_generic_elem(hapd, (u8 *) "", 0);
	}

	ieee802_11_set_beacon(hapd);
	hostapd_update_wps(hapd);

	if (hapd->conf->ssid.ssid_set &&
	    hostapd_set_ssid(hapd, hapd->conf->ssid.ssid,
			     hapd->conf->ssid.ssid_len)) {
		wpa_printf(MSG_ERROR, "Could not set SSID for kernel driver");
		/* try to continue */
	}
	wpa_printf(MSG_DEBUG, "Reconfigured interface %s", hapd->conf->iface);
}


static void hostapd_clear_old_bss(struct hostapd_data *bss)
{
	wpa_printf(MSG_DEBUG, "BSS %s changed - clear old state",
		   bss->conf->iface);

	/*
	 * Deauthenticate all stations since the new configuration may not
	 * allow them to use the BSS anymore.
	 */
	hostapd_flush_old_stations(bss, WLAN_REASON_PREV_AUTH_NOT_VALID);
#ifdef CONFIG_WEP
	hostapd_broadcast_wep_clear(bss);
#endif /* CONFIG_WEP */

#ifndef CONFIG_NO_RADIUS
	/* TODO: update dynamic data based on changed configuration
	 * items (e.g., open/close sockets, etc.) */
	radius_client_flush(bss->radius, 0);
#endif /* CONFIG_NO_RADIUS */
}


static void hostapd_clear_old(struct hostapd_iface *iface)
{
	size_t j;

	for (j = 0; j < iface->num_bss; j++)
		hostapd_clear_old_bss(iface->bss[j]);
}


static int hostapd_iface_conf_changed(struct hostapd_config *newconf,
				      struct hostapd_config *oldconf)
{
	size_t i;

	if (newconf->config_id != oldconf->config_id)
		if (strcmp(newconf->config_id, oldconf->config_id))
			return 1;

	if (newconf->num_bss != oldconf->num_bss)
		return 1;

	for (i = 0; i < newconf->num_bss; i++) {
		if (os_strcmp(newconf->bss[i]->iface,
			      oldconf->bss[i]->iface) != 0)
			return 1;
	}

	return 0;
}


static inline int hostapd_iface_num_sta(struct hostapd_iface *iface)
{
	int num_sta = 0;
	int i;

	for (i = 0; i < iface->num_bss; i++)
		num_sta += iface->bss[i]->num_sta;

	return num_sta;
}


int hostapd_check_max_sta(struct hostapd_data *hapd)
{
	if (hapd->num_sta >= hapd->conf->max_num_sta)
		return 1;

	if (hapd->iconf->max_num_sta &&
	    hostapd_iface_num_sta(hapd->iface) >= hapd->iconf->max_num_sta)
		return 1;

	return 0;
}

int hostapd_reload_config(struct hostapd_iface *iface, int reconf)
{
	struct hapd_interfaces *interfaces = iface->interfaces;
	struct hostapd_data *hapd = iface->bss[0];
	struct hostapd_config *newconf, *oldconf;
	size_t j;
	int i;

	if (iface->config_fname == NULL) {
		/* Only in-memory config in use - assume it has been updated */
		hostapd_clear_old(iface);
		for (j = 0; j < iface->num_bss; j++)
			hostapd_reload_bss(iface->bss[j]);
		return 0;
	}

	if (iface->interfaces == NULL ||
	    iface->interfaces->config_read_cb == NULL)
		return -1;
	newconf = iface->interfaces->config_read_cb(iface->config_fname);
	if (newconf == NULL)
		return -1;

	oldconf = hapd->iconf;
	if (hostapd_iface_conf_changed(newconf, oldconf)) {
		char *fname;
		int res;

		if (reconf)
			return -1;

		hostapd_clear_old(iface);

		wpa_printf(MSG_DEBUG,
			   "Configuration changes include interface/BSS modification - force full disable+enable sequence");
		fname = os_strdup(iface->config_fname);
		if (!fname) {
			hostapd_config_free(newconf);
			return -1;
		}
		hostapd_remove_iface(interfaces, hapd->conf->iface);
		iface = hostapd_init(interfaces, fname);
		os_free(fname);
		hostapd_config_free(newconf);
		if (!iface) {
			wpa_printf(MSG_ERROR,
				   "Failed to initialize interface on config reload");
			return -1;
		}
		iface->interfaces = interfaces;
		interfaces->iface[interfaces->count] = iface;
		interfaces->count++;
		res = hostapd_enable_iface(iface);
		if (res < 0)
			wpa_printf(MSG_ERROR,
				   "Failed to enable interface on config reload");
		return res;
	} else {
		for (j = 0; j < iface->num_bss; j++) {
			hapd = iface->bss[j];
			if (!hapd->config_id || strcmp(hapd->config_id, newconf->bss[j]->config_id)) {
				hostapd_flush_old_stations(iface->bss[j],
							   WLAN_REASON_PREV_AUTH_NOT_VALID);
#ifdef CONFIG_WEP
				hostapd_broadcast_wep_clear(iface->bss[j]);
#endif

#ifndef CONFIG_NO_RADIUS
				/* TODO: update dynamic data based on changed configuration
				 * items (e.g., open/close sockets, etc.) */
				radius_client_flush(iface->bss[j]->radius, 0);
#endif /* CONFIG_NO_RADIUS */
				wpa_printf(MSG_INFO, "bss %zu changed", j);
			}
		}
	}
	iface->conf = newconf;

	for (i = 0; i < iface->num_hw_features; i++) {
		struct hostapd_hw_modes *mode = &iface->hw_features[i];
		if (mode->mode == iface->conf->hw_mode) {
			iface->current_mode = mode;
			break;
		}
	}

	if (iface->conf->channel)
		iface->freq = hostapd_hw_get_freq(hapd, iface->conf->channel);

	for (j = 0; j < iface->num_bss; j++) {
		hapd = iface->bss[j];
		if (hapd->config_id) {
			os_free(hapd->config_id);
			hapd->config_id = NULL;
		}
		if (newconf->bss[j]->config_id)
			hapd->config_id = strdup(newconf->bss[j]->config_id);
		if (!hapd->conf->config_id || !newconf->bss[j]->config_id ||
		    os_strcmp(hapd->conf->config_id,
			      newconf->bss[j]->config_id) != 0)
			hostapd_clear_old_bss(hapd);
		hapd->iconf = newconf;
		hapd->conf = newconf->bss[j];
		hostapd_reload_bss(hapd);
	}

	hostapd_config_free(oldconf);


	return 0;
}


#ifdef CONFIG_WEP

static void hostapd_broadcast_key_clear_iface(struct hostapd_data *hapd,
					      const char *ifname)
{
	int i;

	if (!ifname || !hapd->drv_priv)
		return;
	for (i = 0; i < NUM_WEP_KEYS; i++) {
		if (hostapd_drv_set_key(ifname, hapd, WPA_ALG_NONE, NULL, i, 0,
					0, NULL, 0, NULL, 0, KEY_FLAG_GROUP)) {
			wpa_printf(MSG_DEBUG, "Failed to clear default "
				   "encryption keys (ifname=%s keyidx=%d)",
				   ifname, i);
		}
	}
	if (hapd->conf->ieee80211w) {
		for (i = NUM_WEP_KEYS; i < NUM_WEP_KEYS + 2; i++) {
			if (hostapd_drv_set_key(ifname, hapd, WPA_ALG_NONE,
						NULL, i, 0, 0, NULL,
						0, NULL, 0, KEY_FLAG_GROUP)) {
				wpa_printf(MSG_DEBUG, "Failed to clear "
					   "default mgmt encryption keys "
					   "(ifname=%s keyidx=%d)", ifname, i);
			}
		}
	}
}


static int hostapd_broadcast_wep_clear(struct hostapd_data *hapd)
{
	hostapd_broadcast_key_clear_iface(hapd, hapd->conf->iface);
	return 0;
}


static int hostapd_broadcast_wep_set(struct hostapd_data *hapd)
{
	int errors = 0, idx;
	struct hostapd_ssid *ssid = &hapd->conf->ssid;

	idx = ssid->wep.idx;
	if (ssid->wep.default_len && ssid->wep.key[idx] &&
	    hostapd_drv_set_key(hapd->conf->iface,
				hapd, WPA_ALG_WEP, broadcast_ether_addr, idx, 0,
				1, NULL, 0, ssid->wep.key[idx],
				ssid->wep.len[idx],
				KEY_FLAG_GROUP_RX_TX_DEFAULT)) {
		wpa_printf(MSG_WARNING, "Could not set WEP encryption.");
		errors++;
	}

	return errors;
}

#endif /* CONFIG_WEP */


static void hostapd_clear_drv_priv(struct hostapd_data *hapd)
{
	unsigned int i;

	for (i = 0; i < hapd->iface->interfaces->count; i++) {
		struct hostapd_iface *iface = hapd->iface->interfaces->iface[i];

		if (hapd->iface == iface)
			continue;

		if (iface->bss && iface->bss[0] &&
		    iface->bss[0]->mld_first_bss == hapd)
			iface->bss[0]->drv_priv = NULL;
	}

	hapd->drv_priv = NULL;
}


void hostapd_free_hapd_data(struct hostapd_data *hapd)
{
	os_free(hapd->probereq_cb);
	hapd->probereq_cb = NULL;
	hapd->num_probereq_cb = 0;

#ifdef CONFIG_P2P
	wpabuf_free(hapd->p2p_beacon_ie);
	hapd->p2p_beacon_ie = NULL;
	wpabuf_free(hapd->p2p_probe_resp_ie);
	hapd->p2p_probe_resp_ie = NULL;
#endif /* CONFIG_P2P */

	if (!hapd->started) {
		wpa_printf(MSG_ERROR, "%s: Interface %s wasn't started",
			   __func__, hapd->conf ? hapd->conf->iface : "N/A");
		return;
	}
	hapd->started = 0;
	hapd->beacon_set_done = 0;

	wpa_printf(MSG_DEBUG, "%s(%s)", __func__, hapd->conf->iface);
	hostapd_ubus_free_bss(hapd);
	accounting_deinit(hapd);
	hostapd_deinit_wpa(hapd);
	vlan_deinit(hapd);
	hostapd_acl_deinit(hapd);
#ifndef CONFIG_NO_RADIUS
	if (!hapd->mld_first_bss) {
		radius_client_deinit(hapd->radius);
		radius_das_deinit(hapd->radius_das);
	}
	hapd->radius = NULL;
	hapd->radius_das = NULL;
#endif /* CONFIG_NO_RADIUS */

	hostapd_deinit_wps(hapd);
	ieee802_1x_dealloc_kay_sm_hapd(hapd);
#ifdef CONFIG_DPP
	hostapd_dpp_deinit(hapd);
	gas_query_ap_deinit(hapd->gas);
	hapd->gas = NULL;
#endif /* CONFIG_DPP */

	authsrv_deinit(hapd);

	if (hapd->interface_added) {
		hapd->interface_added = 0;
		if (hostapd_if_remove(hapd, WPA_IF_AP_BSS, hapd->conf->iface)) {
			wpa_printf(MSG_WARNING,
				   "Failed to remove BSS interface %s",
				   hapd->conf->iface);
			hapd->interface_added = 1;
		} else {
			/*
			 * Since this was a dynamically added interface, the
			 * driver wrapper may have removed its internal instance
			 * and hapd->drv_priv is not valid anymore.
			 */
			hostapd_clear_drv_priv(hapd);
		}
	}

	wpabuf_free(hapd->time_adv);
	hapd->time_adv = NULL;

#ifdef CONFIG_INTERWORKING
	gas_serv_deinit(hapd);
#endif /* CONFIG_INTERWORKING */

	bss_load_update_deinit(hapd);
	ndisc_snoop_deinit(hapd);
	dhcp_snoop_deinit(hapd);
	x_snoop_deinit(hapd);

#ifdef CONFIG_SQLITE
	bin_clear_free(hapd->tmp_eap_user.identity,
		       hapd->tmp_eap_user.identity_len);
	bin_clear_free(hapd->tmp_eap_user.password,
		       hapd->tmp_eap_user.password_len);
	os_memset(&hapd->tmp_eap_user, 0, sizeof(hapd->tmp_eap_user));
#endif /* CONFIG_SQLITE */

#ifdef CONFIG_MESH
	wpabuf_free(hapd->mesh_pending_auth);
	hapd->mesh_pending_auth = NULL;
	/* handling setup failure is already done */
	hapd->setup_complete_cb = NULL;
#endif /* CONFIG_MESH */

	hostapd_clean_rrm(hapd);
	fils_hlp_deinit(hapd);

#ifdef CONFIG_OCV
	eloop_cancel_timeout(hostapd_ocv_check_csa_sa_query, hapd, NULL);
#endif /* CONFIG_OCV */

#ifdef CONFIG_SAE
	{
		struct hostapd_sae_commit_queue *q;

		while ((q = dl_list_first(&hapd->sae_commit_queue,
					  struct hostapd_sae_commit_queue,
					  list))) {
			dl_list_del(&q->list);
			os_free(q);
		}
	}
	eloop_cancel_timeout(auth_sae_process_commit, hapd, NULL);
#endif /* CONFIG_SAE */

#ifdef CONFIG_IEEE80211AX
	eloop_cancel_timeout(hostapd_switch_color_timeout_handler, hapd, NULL);
#endif /* CONFIG_IEEE80211AX */
}


/**
 * hostapd_cleanup - Per-BSS cleanup (deinitialization)
 * @hapd: Pointer to BSS data
 *
 * This function is used to free all per-BSS data structures and resources.
 * Most of the modules that are initialized in hostapd_setup_bss() are
 * deinitialized here.
 */
static void hostapd_cleanup(struct hostapd_data *hapd)
{
	wpa_printf(MSG_DEBUG, "%s(hapd=%p (%s))", __func__, hapd,
		   hapd->conf ? hapd->conf->iface : "N/A");
	if (hapd->iface->interfaces &&
	    hapd->iface->interfaces->ctrl_iface_deinit) {
		wpa_msg(hapd->msg_ctx, MSG_INFO, WPA_EVENT_TERMINATING);
		hapd->iface->interfaces->ctrl_iface_deinit(hapd);
	}
	hostapd_free_hapd_data(hapd);

    //1201 start
  	if (hapd->wapi_l2) {
        l2_packet_deinit(hapd->wapi_l2);
        hapd->wapi_l2 = NULL;
    }
    //1201 end
}


static void sta_track_deinit(struct hostapd_iface *iface)
{
	struct hostapd_sta_info *info;

	if (!iface->num_sta_seen)
		return;

	while ((info = dl_list_first(&iface->sta_seen, struct hostapd_sta_info,
				     list))) {
		dl_list_del(&info->list);
		iface->num_sta_seen--;
		sta_track_del(info);
	}
}


void hostapd_cleanup_iface_partial(struct hostapd_iface *iface)
{
	wpa_printf(MSG_DEBUG, "%s(%p)", __func__, iface);
#ifdef NEED_AP_MLME
	hostapd_stop_setup_timers(iface);
#endif /* NEED_AP_MLME */
	if (iface->current_mode)
		acs_cleanup(iface);
	hostapd_free_hw_features(iface->hw_features, iface->num_hw_features);
	iface->hw_features = NULL;
	iface->current_mode = NULL;
	os_free(iface->current_rates);
	iface->current_rates = NULL;
	os_free(iface->basic_rates);
	iface->basic_rates = NULL;
	iface->cac_started = 0;
	ap_list_deinit(iface);
	sta_track_deinit(iface);
	airtime_policy_update_deinit(iface);
}


/**
 * hostapd_cleanup_iface - Complete per-interface cleanup
 * @iface: Pointer to interface data
 *
 * This function is called after per-BSS data structures are deinitialized
 * with hostapd_cleanup().
 */
static void hostapd_cleanup_iface(struct hostapd_iface *iface)
{
	wpa_printf(MSG_DEBUG, "%s(%p)", __func__, iface);
	eloop_cancel_timeout(channel_list_update_timeout, iface, NULL);
	eloop_cancel_timeout(hostapd_interface_setup_failure_handler, iface,
			     NULL);

	hostapd_cleanup_iface_partial(iface);
	hostapd_config_free(iface->conf);
	iface->conf = NULL;

	os_free(iface->config_fname);
	os_free(iface->bss);
	wpa_printf(MSG_DEBUG, "%s: free iface=%p", __func__, iface);
	os_free(iface);
}


#ifdef CONFIG_WEP

static void hostapd_clear_wep(struct hostapd_data *hapd)
{
	if (hapd->drv_priv && !hapd->iface->driver_ap_teardown && hapd->conf) {
		hostapd_set_privacy(hapd, 0);
		hostapd_broadcast_wep_clear(hapd);
	}
}


static int hostapd_setup_encryption(char *iface, struct hostapd_data *hapd)
{
	int i;

	hostapd_broadcast_wep_set(hapd);

	if (hapd->conf->ssid.wep.default_len) {
		hostapd_set_privacy(hapd, 1);
		return 0;
	}

	/*
	 * When IEEE 802.1X is not enabled, the driver may need to know how to
	 * set authentication algorithms for static WEP.
	 */
	hostapd_drv_set_authmode(hapd, hapd->conf->auth_algs);

	for (i = 0; i < 4; i++) {
		if (hapd->conf->ssid.wep.key[i] &&
		    hostapd_drv_set_key(iface, hapd, WPA_ALG_WEP, NULL, i, 0,
					i == hapd->conf->ssid.wep.idx, NULL, 0,
					hapd->conf->ssid.wep.key[i],
					hapd->conf->ssid.wep.len[i],
					i == hapd->conf->ssid.wep.idx ?
					KEY_FLAG_GROUP_RX_TX_DEFAULT :
					KEY_FLAG_GROUP_RX_TX)) {
			wpa_printf(MSG_WARNING, "Could not set WEP "
				   "encryption.");
			return -1;
		}
		if (hapd->conf->ssid.wep.key[i] &&
		    i == hapd->conf->ssid.wep.idx)
			hostapd_set_privacy(hapd, 1);
	}

	return 0;
}

#endif /* CONFIG_WEP */


static int hostapd_flush_old_stations(struct hostapd_data *hapd, u16 reason)
{
	int ret = 0;
	u8 addr[ETH_ALEN];

	if (hostapd_drv_none(hapd) || hapd->drv_priv == NULL)
		return 0;

	if (!hapd->iface->driver_ap_teardown) {
		wpa_dbg(hapd->msg_ctx, MSG_DEBUG,
			"Flushing old station entries");

		if (hostapd_flush(hapd)) {
			wpa_msg(hapd->msg_ctx, MSG_WARNING,
				"Could not connect to kernel driver");
			ret = -1;
		}
	}
	if (hapd->conf && hapd->conf->broadcast_deauth) {
		wpa_dbg(hapd->msg_ctx, MSG_DEBUG,
			"Deauthenticate all stations");
		os_memset(addr, 0xff, ETH_ALEN);
		hostapd_drv_sta_deauth(hapd, addr, reason);
	}
	hostapd_free_stas(hapd);

	return ret;
}


void hostapd_bss_deinit_no_free(struct hostapd_data *hapd)
{
	hostapd_free_stas(hapd);
	hostapd_flush_old_stations(hapd, WLAN_REASON_DEAUTH_LEAVING);
#ifdef CONFIG_WEP
	hostapd_clear_wep(hapd);
#endif /* CONFIG_WEP */
}


/**
 * hostapd_validate_bssid_configuration - Validate BSSID configuration
 * @iface: Pointer to interface data
 * Returns: 0 on success, -1 on failure
 *
 * This function is used to validate that the configured BSSIDs are valid.
 */
static int hostapd_validate_bssid_configuration(struct hostapd_iface *iface)
{
	u8 mask[ETH_ALEN] = { 0 };
	struct hostapd_data *hapd = iface->bss[0];
	unsigned int i = iface->conf->num_bss, bits = 0, j;
	int auto_addr = 0;

	if (hostapd_drv_none(hapd))
		return 0;

	if (iface->conf->use_driver_iface_addr)
		return 0;

	/* Generate BSSID mask that is large enough to cover the BSSIDs. */

	/* Determine the bits necessary to cover the number of BSSIDs. */
	for (i--; i; i >>= 1)
		bits++;

	/* Determine the bits necessary to any configured BSSIDs,
	   if they are higher than the number of BSSIDs. */
	for (j = 0; j < iface->conf->num_bss; j++) {
		if (is_zero_ether_addr(iface->conf->bss[j]->bssid)) {
			if (j)
				auto_addr++;
			continue;
		}

		for (i = 0; i < ETH_ALEN; i++) {
			mask[i] |=
				iface->conf->bss[j]->bssid[i] ^
				hapd->own_addr[i];
		}
	}

	if (!auto_addr)
		goto skip_mask_ext;

	for (i = 0; i < ETH_ALEN && mask[i] == 0; i++)
		;
	j = 0;
	if (i < ETH_ALEN) {
		j = (5 - i) * 8;

		while (mask[i] != 0) {
			mask[i] >>= 1;
			j++;
		}
	}

	if (bits < j)
		bits = j;

	if (bits > 40) {
		wpa_printf(MSG_ERROR, "Too many bits in the BSSID mask (%u)",
			   bits);
		return -1;
	}

	os_memset(mask, 0xff, ETH_ALEN);
	j = bits / 8;
	for (i = 5; i > 5 - j; i--)
		mask[i] = 0;
	j = bits % 8;
	while (j) {
		j--;
		mask[i] <<= 1;
	}

skip_mask_ext:
	wpa_printf(MSG_DEBUG, "BSS count %lu, BSSID mask " MACSTR " (%d bits)",
		   (unsigned long) iface->conf->num_bss, MAC2STR(mask), bits);

	if (!auto_addr)
		return 0;

	for (i = 0; i < ETH_ALEN; i++) {
		if ((hapd->own_addr[i] & mask[i]) != hapd->own_addr[i]) {
			wpa_printf(MSG_ERROR, "Invalid BSSID mask " MACSTR
				   " for start address " MACSTR ".",
				   MAC2STR(mask), MAC2STR(hapd->own_addr));
			wpa_printf(MSG_ERROR, "Start address must be the "
				   "first address in the block (i.e., addr "
				   "AND mask == addr).");
			return -1;
		}
	}

	return 0;
}


static int mac_in_conf(struct hostapd_config *conf, const void *a)
{
	size_t i;

	for (i = 0; i < conf->num_bss; i++) {
		if (hostapd_mac_comp(conf->bss[i]->bssid, a) == 0) {
			return 1;
		}
	}

	return 0;
}


#ifndef CONFIG_NO_RADIUS

static int hostapd_das_nas_mismatch(struct hostapd_data *hapd,
				    struct radius_das_attrs *attr)
{
	if (attr->nas_identifier &&
	    (!hapd->conf->nas_identifier ||
	     os_strlen(hapd->conf->nas_identifier) !=
	     attr->nas_identifier_len ||
	     os_memcmp(hapd->conf->nas_identifier, attr->nas_identifier,
		       attr->nas_identifier_len) != 0)) {
		wpa_printf(MSG_DEBUG, "RADIUS DAS: NAS-Identifier mismatch");
		return 1;
	}

	if (attr->nas_ip_addr &&
	    (hapd->conf->own_ip_addr.af != AF_INET ||
	     os_memcmp(&hapd->conf->own_ip_addr.u.v4, attr->nas_ip_addr, 4) !=
	     0)) {
		wpa_printf(MSG_DEBUG, "RADIUS DAS: NAS-IP-Address mismatch");
		return 1;
	}

#ifdef CONFIG_IPV6
	if (attr->nas_ipv6_addr &&
	    (hapd->conf->own_ip_addr.af != AF_INET6 ||
	     os_memcmp(&hapd->conf->own_ip_addr.u.v6, attr->nas_ipv6_addr, 16)
	     != 0)) {
		wpa_printf(MSG_DEBUG, "RADIUS DAS: NAS-IPv6-Address mismatch");
		return 1;
	}
#endif /* CONFIG_IPV6 */

	return 0;
}


static struct sta_info * hostapd_das_find_sta(struct hostapd_data *hapd,
					      struct radius_das_attrs *attr,
					      int *multi)
{
	struct sta_info *selected, *sta;
	char buf[128];
	int num_attr = 0;
	int count;

	*multi = 0;

	for (sta = hapd->sta_list; sta; sta = sta->next)
		sta->radius_das_match = 1;

	if (attr->sta_addr) {
		num_attr++;
		sta = ap_get_sta(hapd, attr->sta_addr);
		if (!sta) {
			wpa_printf(MSG_DEBUG,
				   "RADIUS DAS: No Calling-Station-Id match");
			return NULL;
		}

		selected = sta;
		for (sta = hapd->sta_list; sta; sta = sta->next) {
			if (sta != selected)
				sta->radius_das_match = 0;
		}
		wpa_printf(MSG_DEBUG, "RADIUS DAS: Calling-Station-Id match");
	}

	if (attr->acct_session_id) {
		num_attr++;
		if (attr->acct_session_id_len != 16) {
			wpa_printf(MSG_DEBUG,
				   "RADIUS DAS: Acct-Session-Id cannot match");
			return NULL;
		}
		count = 0;

		for (sta = hapd->sta_list; sta; sta = sta->next) {
			if (!sta->radius_das_match)
				continue;
			os_snprintf(buf, sizeof(buf), "%016llX",
				    (unsigned long long) sta->acct_session_id);
			if (os_memcmp(attr->acct_session_id, buf, 16) != 0)
				sta->radius_das_match = 0;
			else
				count++;
		}

		if (count == 0) {
			wpa_printf(MSG_DEBUG,
				   "RADIUS DAS: No matches remaining after Acct-Session-Id check");
			return NULL;
		}
		wpa_printf(MSG_DEBUG, "RADIUS DAS: Acct-Session-Id match");
	}

	if (attr->acct_multi_session_id) {
		num_attr++;
		if (attr->acct_multi_session_id_len != 16) {
			wpa_printf(MSG_DEBUG,
				   "RADIUS DAS: Acct-Multi-Session-Id cannot match");
			return NULL;
		}
		count = 0;

		for (sta = hapd->sta_list; sta; sta = sta->next) {
			if (!sta->radius_das_match)
				continue;
			if (!sta->eapol_sm ||
			    !sta->eapol_sm->acct_multi_session_id) {
				sta->radius_das_match = 0;
				continue;
			}
			os_snprintf(buf, sizeof(buf), "%016llX",
				    (unsigned long long)
				    sta->eapol_sm->acct_multi_session_id);
			if (os_memcmp(attr->acct_multi_session_id, buf, 16) !=
			    0)
				sta->radius_das_match = 0;
			else
				count++;
		}

		if (count == 0) {
			wpa_printf(MSG_DEBUG,
				   "RADIUS DAS: No matches remaining after Acct-Multi-Session-Id check");
			return NULL;
		}
		wpa_printf(MSG_DEBUG,
			   "RADIUS DAS: Acct-Multi-Session-Id match");
	}

	if (attr->cui) {
		num_attr++;
		count = 0;

		for (sta = hapd->sta_list; sta; sta = sta->next) {
			struct wpabuf *cui;

			if (!sta->radius_das_match)
				continue;
			cui = ieee802_1x_get_radius_cui(sta->eapol_sm);
			if (!cui || wpabuf_len(cui) != attr->cui_len ||
			    os_memcmp(wpabuf_head(cui), attr->cui,
				      attr->cui_len) != 0)
				sta->radius_das_match = 0;
			else
				count++;
		}

		if (count == 0) {
			wpa_printf(MSG_DEBUG,
				   "RADIUS DAS: No matches remaining after Chargeable-User-Identity check");
			return NULL;
		}
		wpa_printf(MSG_DEBUG,
			   "RADIUS DAS: Chargeable-User-Identity match");
	}

	if (attr->user_name) {
		num_attr++;
		count = 0;

		for (sta = hapd->sta_list; sta; sta = sta->next) {
			u8 *identity;
			size_t identity_len;

			if (!sta->radius_das_match)
				continue;
			identity = ieee802_1x_get_identity(sta->eapol_sm,
							   &identity_len);
			if (!identity ||
			    identity_len != attr->user_name_len ||
			    os_memcmp(identity, attr->user_name, identity_len)
			    != 0)
				sta->radius_das_match = 0;
			else
				count++;
		}

		if (count == 0) {
			wpa_printf(MSG_DEBUG,
				   "RADIUS DAS: No matches remaining after User-Name check");
			return NULL;
		}
		wpa_printf(MSG_DEBUG,
			   "RADIUS DAS: User-Name match");
	}

	if (num_attr == 0) {
		/*
		 * In theory, we could match all current associations, but it
		 * seems safer to just reject requests that do not include any
		 * session identification attributes.
		 */
		wpa_printf(MSG_DEBUG,
			   "RADIUS DAS: No session identification attributes included");
		return NULL;
	}

	selected = NULL;
	for (sta = hapd->sta_list; sta; sta = sta->next) {
		if (sta->radius_das_match) {
			if (selected) {
				*multi = 1;
				return NULL;
			}
			selected = sta;
		}
	}

	return selected;
}


static int hostapd_das_disconnect_pmksa(struct hostapd_data *hapd,
					struct radius_das_attrs *attr)
{
	if (!hapd->wpa_auth)
		return -1;
	return wpa_auth_radius_das_disconnect_pmksa(hapd->wpa_auth, attr);
}


static enum radius_das_res
hostapd_das_disconnect(void *ctx, struct radius_das_attrs *attr)
{
	struct hostapd_data *hapd = ctx;
	struct sta_info *sta;
	int multi;

	if (hostapd_das_nas_mismatch(hapd, attr))
		return RADIUS_DAS_NAS_MISMATCH;

	sta = hostapd_das_find_sta(hapd, attr, &multi);
	if (sta == NULL) {
		if (multi) {
			wpa_printf(MSG_DEBUG,
				   "RADIUS DAS: Multiple sessions match - not supported");
			return RADIUS_DAS_MULTI_SESSION_MATCH;
		}
		if (hostapd_das_disconnect_pmksa(hapd, attr) == 0) {
			wpa_printf(MSG_DEBUG,
				   "RADIUS DAS: PMKSA cache entry matched");
			return RADIUS_DAS_SUCCESS;
		}
		wpa_printf(MSG_DEBUG, "RADIUS DAS: No matching session found");
		return RADIUS_DAS_SESSION_NOT_FOUND;
	}

	wpa_printf(MSG_DEBUG, "RADIUS DAS: Found a matching session " MACSTR
		   " - disconnecting", MAC2STR(sta->addr));
	wpa_auth_pmksa_remove(hapd->wpa_auth, sta->addr);

	hostapd_drv_sta_deauth(hapd, sta->addr,
			       WLAN_REASON_PREV_AUTH_NOT_VALID);
	ap_sta_deauthenticate(hapd, sta, WLAN_REASON_PREV_AUTH_NOT_VALID);

	return RADIUS_DAS_SUCCESS;
}


#ifdef CONFIG_HS20
static enum radius_das_res
hostapd_das_coa(void *ctx, struct radius_das_attrs *attr)
{
	struct hostapd_data *hapd = ctx;
	struct sta_info *sta;
	int multi;

	if (hostapd_das_nas_mismatch(hapd, attr))
		return RADIUS_DAS_NAS_MISMATCH;

	sta = hostapd_das_find_sta(hapd, attr, &multi);
	if (!sta) {
		if (multi) {
			wpa_printf(MSG_DEBUG,
				   "RADIUS DAS: Multiple sessions match - not supported");
			return RADIUS_DAS_MULTI_SESSION_MATCH;
		}
		wpa_printf(MSG_DEBUG, "RADIUS DAS: No matching session found");
		return RADIUS_DAS_SESSION_NOT_FOUND;
	}

	wpa_printf(MSG_DEBUG, "RADIUS DAS: Found a matching session " MACSTR
		   " - CoA", MAC2STR(sta->addr));

	if (attr->hs20_t_c_filtering) {
		if (attr->hs20_t_c_filtering[0] & BIT(0)) {
			wpa_printf(MSG_DEBUG,
				   "HS 2.0: Unexpected Terms and Conditions filtering required in CoA-Request");
			return RADIUS_DAS_COA_FAILED;
		}

		hs20_t_c_filtering(hapd, sta, 0);
	}

	return RADIUS_DAS_SUCCESS;
}
#else /* CONFIG_HS20 */
#define hostapd_das_coa NULL
#endif /* CONFIG_HS20 */


#ifdef CONFIG_SQLITE

static int db_table_exists(sqlite3 *db, const char *name)
{
	char cmd[128];

	os_snprintf(cmd, sizeof(cmd), "SELECT 1 FROM %s;", name);
	return sqlite3_exec(db, cmd, NULL, NULL, NULL) == SQLITE_OK;
}


static int db_table_create_radius_attributes(sqlite3 *db)
{
	char *err = NULL;
	const char *sql =
		"CREATE TABLE radius_attributes("
		" id INTEGER PRIMARY KEY,"
		" sta TEXT,"
		" reqtype TEXT,"
		" attr TEXT"
		");"
		"CREATE INDEX idx_sta_reqtype ON radius_attributes(sta,reqtype);";

	wpa_printf(MSG_DEBUG,
		   "Adding database table for RADIUS attribute information");
	if (sqlite3_exec(db, sql, NULL, NULL, &err) != SQLITE_OK) {
		wpa_printf(MSG_ERROR, "SQLite error: %s", err);
		sqlite3_free(err);
		return -1;
	}

	return 0;
}

#endif /* CONFIG_SQLITE */

#endif /* CONFIG_NO_RADIUS */


static int hostapd_start_beacon(struct hostapd_data *hapd,
				bool flush_old_stations)
{
	struct hostapd_bss_config *conf = hapd->conf;

	if (!conf->start_disabled && ieee802_11_set_beacon(hapd) < 0)
		return -1;

	if (flush_old_stations && !conf->start_disabled &&
	    conf->broadcast_deauth) {
		u8 addr[ETH_ALEN];

		/* Should any previously associated STA not have noticed that
		 * the AP had stopped and restarted, send one more
		 * deauthentication notification now that the AP is ready to
		 * operate. */
		wpa_dbg(hapd->msg_ctx, MSG_DEBUG,
			"Deauthenticate all stations at BSS start");
		os_memset(addr, 0xff, ETH_ALEN);
		hostapd_drv_sta_deauth(hapd, addr,
				       WLAN_REASON_PREV_AUTH_NOT_VALID);
	}

	if (hapd->driver && hapd->driver->set_operstate)
		hapd->driver->set_operstate(hapd->drv_priv, 1);

	hostapd_ubus_add_bss(hapd);

	return 0;
}


/**
 * hostapd_setup_bss - Per-BSS setup (initialization)
 * @hapd: Pointer to BSS data
 * @first: Whether this BSS is the first BSS of an interface; -1 = not first,
 *	but interface may exist
 * @start_beacon: Whether Beacon frame template should be configured and
 *	transmission of Beaconf rames started at this time. This is used when
 *	MBSSID element is enabled where the information regarding all BSSes
 *	should be retrieved before configuring the Beacon frame template. The
 *	calling functions are responsible for configuring the Beacon frame
 *	explicitly if this is set to false.
 *
 * This function is used to initialize all per-BSS data structures and
 * resources. This gets called in a loop for each BSS when an interface is
 * initialized. Most of the modules that are initialized here will be
 * deinitialized in hostapd_cleanup().
 */
static int hostapd_setup_bss(struct hostapd_data *hapd, int first,
			     bool start_beacon)
{
	struct hostapd_bss_config *conf = hapd->conf;
	u8 ssid[SSID_MAX_LEN + 1];
	int ssid_len, set_ssid;
	char force_ifname[IFNAMSIZ];
	u8 if_addr[ETH_ALEN];
	int flush_old_stations = 1;

	if (hapd->mld_first_bss)
		wpa_printf(MSG_DEBUG,
			   "MLD: %s: Setting non-first BSS", __func__);

	wpa_printf(MSG_DEBUG, "%s(hapd=%p (%s), first=%d)",
		   __func__, hapd, conf->iface, first);

#ifdef EAP_SERVER_TNC
	if (conf->tnc && tncs_global_init() < 0) {
		wpa_printf(MSG_ERROR, "Failed to initialize TNCS");
		return -1;
	}
#endif /* EAP_SERVER_TNC */

	if (hapd->started) {
		wpa_printf(MSG_ERROR, "%s: Interface %s was already started",
			   __func__, conf->iface);
		return -1;
	}
	hapd->started = 1;

	if (!first || first == -1) {
		u8 *addr = hapd->own_addr;

		if (!is_zero_ether_addr(conf->bssid)) {
			/* Allocate the configured BSSID. */
			os_memcpy(hapd->own_addr, conf->bssid, ETH_ALEN);

			if (hostapd_mac_comp(hapd->own_addr,
					     hapd->iface->bss[0]->own_addr) ==
			    0) {
				wpa_printf(MSG_ERROR, "BSS '%s' may not have "
					   "BSSID set to the MAC address of "
					   "the radio", conf->iface);
				return -1;
			}
		} else if (hapd->iconf->use_driver_iface_addr) {
			addr = NULL;
		} else {
			/* Allocate the next available BSSID. */
			do {
				inc_byte_array(hapd->own_addr, ETH_ALEN);
			} while (mac_in_conf(hapd->iconf, hapd->own_addr));
		}

		hapd->interface_added = 1;
		if (hostapd_if_add(hapd->iface->bss[0], WPA_IF_AP_BSS,
				   conf->iface, addr, hapd,
				   &hapd->drv_priv, force_ifname, if_addr,
				   conf->bridge[0] ? conf->bridge : NULL,
				   first == -1)) {
			wpa_printf(MSG_ERROR, "Failed to add BSS (BSSID="
				   MACSTR ")", MAC2STR(hapd->own_addr));
			hapd->interface_added = 0;
			return -1;
		}

		if (!addr)
			os_memcpy(hapd->own_addr, if_addr, ETH_ALEN);
	}

	if (conf->wmm_enabled < 0)
		conf->wmm_enabled = hapd->iconf->ieee80211n |
			hapd->iconf->ieee80211ax;

#ifdef CONFIG_IEEE80211R_AP
	if (is_zero_ether_addr(conf->r1_key_holder))
		os_memcpy(conf->r1_key_holder, hapd->own_addr, ETH_ALEN);
#endif /* CONFIG_IEEE80211R_AP */

#ifdef CONFIG_MESH
	if ((hapd->conf->mesh & MESH_ENABLED) && hapd->iface->mconf == NULL)
		flush_old_stations = 0;
#endif /* CONFIG_MESH */

	if (flush_old_stations)
		hostapd_flush(hapd);
	hostapd_set_privacy(hapd, 0);

#ifdef CONFIG_WEP
	if (!hostapd_drv_nl80211(hapd))
		hostapd_broadcast_wep_clear(hapd);
	if (hostapd_setup_encryption(conf->iface, hapd))
		return -1;
#endif /* CONFIG_WEP */

	/*
	 * Fetch the SSID from the system and use it or,
	 * if one was specified in the config file, verify they
	 * match.
	 */
	ssid_len = hostapd_get_ssid(hapd, ssid, sizeof(ssid));
	if (ssid_len < 0) {
		wpa_printf(MSG_ERROR, "Could not read SSID from system");
		return -1;
	}
	if (conf->ssid.ssid_set) {
		/*
		 * If SSID is specified in the config file and it differs
		 * from what is being used then force installation of the
		 * new SSID.
		 */
		set_ssid = (conf->ssid.ssid_len != (size_t) ssid_len ||
			    os_memcmp(conf->ssid.ssid, ssid, ssid_len) != 0);
	} else {
		/*
		 * No SSID in the config file; just use the one we got
		 * from the system.
		 */
		set_ssid = 0;
		conf->ssid.ssid_len = ssid_len;
		os_memcpy(conf->ssid.ssid, ssid, conf->ssid.ssid_len);
	}

	/*
	 * Short SSID calculation is identical to FCS and it is defined in
	 * IEEE P802.11-REVmd/D3.0, 9.4.2.170.3 (Calculating the Short-SSID).
	 */
	conf->ssid.short_ssid = ieee80211_crc32(conf->ssid.ssid,
						conf->ssid.ssid_len);

	if (!hostapd_drv_none(hapd)) {
		wpa_printf(MSG_DEBUG, "Using interface %s with hwaddr " MACSTR
			   " and ssid \"%s\"",
			   conf->iface, MAC2STR(hapd->own_addr),
			   wpa_ssid_txt(conf->ssid.ssid, conf->ssid.ssid_len));
	}

	if (hostapd_setup_wpa_psk(conf)) {
		wpa_printf(MSG_ERROR, "WPA-PSK setup failed.");
		return -1;
	}

	/* Set SSID for the kernel driver (to be used in beacon and probe
	 * response frames) */
	if (set_ssid && hostapd_set_ssid(hapd, conf->ssid.ssid,
					 conf->ssid.ssid_len)) {
		wpa_printf(MSG_ERROR, "Could not set SSID for kernel driver");
		return -1;
	}

	if (wpa_debug_level <= MSG_MSGDUMP)
		conf->radius->msg_dumps = 1;
#ifndef CONFIG_NO_RADIUS

#ifdef CONFIG_SQLITE
	if (conf->radius_req_attr_sqlite) {
		if (sqlite3_open(conf->radius_req_attr_sqlite,
				 &hapd->rad_attr_db)) {
			wpa_printf(MSG_ERROR, "Could not open SQLite file '%s'",
				   conf->radius_req_attr_sqlite);
			return -1;
		}

		wpa_printf(MSG_DEBUG, "Opening RADIUS attribute database: %s",
			   conf->radius_req_attr_sqlite);
		if (!db_table_exists(hapd->rad_attr_db, "radius_attributes") &&
		    db_table_create_radius_attributes(hapd->rad_attr_db) < 0)
			return -1;
	}
#endif /* CONFIG_SQLITE */

	if (!hapd->mld_first_bss) {
		hapd->radius = radius_client_init(hapd, conf->radius);
		if (!hapd->radius) {
			wpa_printf(MSG_ERROR,
				   "RADIUS client initialization failed.");
			return -1;
		}

		if (conf->radius_das_port) {
			struct radius_das_conf das_conf;

			os_memset(&das_conf, 0, sizeof(das_conf));
			das_conf.port = conf->radius_das_port;
			das_conf.nas_identifier = conf->nas_identifier;
			das_conf.shared_secret = conf->radius_das_shared_secret;
			das_conf.shared_secret_len =
				conf->radius_das_shared_secret_len;
			das_conf.client_addr = &conf->radius_das_client_addr;
			das_conf.time_window = conf->radius_das_time_window;
			das_conf.require_event_timestamp =
				conf->radius_das_require_event_timestamp;
			das_conf.require_message_authenticator =
				conf->radius_das_require_message_authenticator;
			das_conf.ctx = hapd;
			das_conf.disconnect = hostapd_das_disconnect;
			das_conf.coa = hostapd_das_coa;
			hapd->radius_das = radius_das_init(&das_conf);
			if (!hapd->radius_das) {
				wpa_printf(MSG_ERROR,
					   "RADIUS DAS initialization failed.");
				return -1;
			}
		}
	} else {
		wpa_printf(MSG_DEBUG,
			   "MLD: Using RADIUS client of the first BSS");
		hapd->radius = hapd->mld_first_bss->radius;
		hapd->radius_das = hapd->mld_first_bss->radius_das;
	}
#endif /* CONFIG_NO_RADIUS */

	if (hostapd_acl_init(hapd)) {
		wpa_printf(MSG_ERROR, "ACL initialization failed.");
		return -1;
	}
	if (hostapd_init_wps(hapd, conf))
		return -1;

#ifdef CONFIG_DPP
	hapd->gas = gas_query_ap_init(hapd, hapd->msg_ctx);
	if (!hapd->gas)
		return -1;
	if (hostapd_dpp_init(hapd))
		return -1;
#endif /* CONFIG_DPP */

	if (authsrv_init(hapd) < 0)
		return -1;

	if (ieee802_1x_init(hapd)) {
		wpa_printf(MSG_ERROR, "IEEE 802.1X initialization failed.");
		return -1;
	}

	if ((conf->wpa || conf->osen) && hostapd_setup_wpa(hapd))
		return -1;

	if (accounting_init(hapd)) {
		wpa_printf(MSG_ERROR, "Accounting initialization failed.");
		return -1;
	}

#ifdef CONFIG_INTERWORKING
	if (gas_serv_init(hapd)) {
		wpa_printf(MSG_ERROR, "GAS server initialization failed");
		return -1;
	}
#endif /* CONFIG_INTERWORKING */

	if (conf->qos_map_set_len &&
	    hostapd_drv_set_qos_map(hapd, conf->qos_map_set,
				    conf->qos_map_set_len)) {
		wpa_printf(MSG_ERROR, "Failed to initialize QoS Map");
		return -1;
	}

	if (conf->bss_load_update_period && bss_load_update_init(hapd)) {
		wpa_printf(MSG_ERROR, "BSS Load initialization failed");
		return -1;
	}

	if (conf->bridge[0]) {
		/* Set explicitly configured bridge parameters that might have
		 * been lost if the interface has been removed out of the
		 * bridge. */

		/* multicast to unicast on bridge ports */
		if (conf->bridge_multicast_to_unicast)
			hostapd_drv_br_port_set_attr(
				hapd, DRV_BR_PORT_ATTR_MCAST2UCAST, 1);

		/* hairpin mode */
		if (conf->bridge_hairpin)
			hostapd_drv_br_port_set_attr(
				hapd, DRV_BR_PORT_ATTR_HAIRPIN_MODE, 1);
	}

	if (conf->proxy_arp) {
		if (x_snoop_init(hapd)) {
			wpa_printf(MSG_ERROR,
				   "Generic snooping infrastructure initialization failed");
			return -1;
		}

		if (dhcp_snoop_init(hapd)) {
			wpa_printf(MSG_ERROR,
				   "DHCP snooping initialization failed");
			return -1;
		}

		if (ndisc_snoop_init(hapd)) {
			wpa_printf(MSG_ERROR,
				   "Neighbor Discovery snooping initialization failed");
			return -1;
		}
	}

	if (!hostapd_drv_none(hapd) && vlan_init(hapd)) {
		wpa_printf(MSG_ERROR, "VLAN initialization failed.");
		return -1;
	}

	/*
	 * Install a random TX-default GTK before the BSS becomes operational.
	 * This prevents pre-association ARP/IPv6/DHCP broadcasts from leaving
	 * plaintext when there is no STA context yet.  Failure aborts startup.
	 */
	if (first == 1 && pwl_hs_ap_prepare_bootstrap_group_key(hapd) < 0)
		return -1;

	if (start_beacon && hostapd_start_beacon(hapd, flush_old_stations) < 0)
		return -1;

	if (hapd->wpa_auth && wpa_init_keys(hapd->wpa_auth) < 0)
		return -1;


    //1201 桥接模式优先用 br-lan，这是唯一能收到帧的方式
    const char *iface_wapi;
      if (hapd->conf->bridge[0]) {
        // 有网桥，用网桥接口（你的环境就是这个！）
        iface_wapi = hapd->conf->bridge;
        } else {
        // 无网桥，用无线口
        iface_wapi = hapd->conf->iface;
    }

	// 初始化 l2_packet，监听 br-lan
	hapd->wapi_l2 = l2_packet_init(
		iface_wapi,
		NULL,
		0x88B4,
		wapi_rx_receive,
		hapd,
		1
	);

	if (hapd->wapi_l2) {
		wpa_printf(MSG_INFO, "WAPI: 0x88B4 监听初始化成功");
	} else {
		wpa_printf(MSG_ERROR, "WAPI: 监听初始化失败");
	}
    //1201 end

	return 0;
}


static void hostapd_tx_queue_params(struct hostapd_iface *iface)
{
	struct hostapd_data *hapd = iface->bss[0];
	int i;
	struct hostapd_tx_queue_params *p;

#ifdef CONFIG_MESH
	if ((hapd->conf->mesh & MESH_ENABLED) && iface->mconf == NULL)
		return;
#endif /* CONFIG_MESH */

	for (i = 0; i < NUM_TX_QUEUES; i++) {
		p = &iface->conf->tx_queue[i];

		if (hostapd_set_tx_queue_params(hapd, i, p->aifs, p->cwmin,
						p->cwmax, p->burst)) {
			wpa_printf(MSG_DEBUG, "Failed to set TX queue "
				   "parameters for queue %d.", i);
			/* Continue anyway */
		}
	}
}


static int hostapd_set_acl_list(struct hostapd_data *hapd,
				struct mac_acl_entry *mac_acl,
				int n_entries, u8 accept_acl)
{
	struct hostapd_acl_params *acl_params;
	int i, err;

	acl_params = os_zalloc(sizeof(*acl_params) +
			       (n_entries * sizeof(acl_params->mac_acl[0])));
	if (!acl_params)
		return -ENOMEM;

	for (i = 0; i < n_entries; i++)
		os_memcpy(acl_params->mac_acl[i].addr, mac_acl[i].addr,
			  ETH_ALEN);

	acl_params->acl_policy = accept_acl;
	acl_params->num_mac_acl = n_entries;

	err = hostapd_drv_set_acl(hapd, acl_params);

	os_free(acl_params);

	return err;
}


int hostapd_set_acl(struct hostapd_data *hapd)
{
	struct hostapd_config *conf = hapd->iconf;
	int err = 0;
	u8 accept_acl;

	if (hapd->iface->drv_max_acl_mac_addrs == 0)
		return 0;

	if (conf->bss[0]->macaddr_acl == DENY_UNLESS_ACCEPTED) {
		accept_acl = 1;
		err = hostapd_set_acl_list(hapd, conf->bss[0]->accept_mac,
					   conf->bss[0]->num_accept_mac,
					   accept_acl);
		if (err) {
			wpa_printf(MSG_DEBUG, "Failed to set accept acl");
			return -1;
		}
	} else if (conf->bss[0]->macaddr_acl == ACCEPT_UNLESS_DENIED) {
		accept_acl = 0;
		err = hostapd_set_acl_list(hapd, conf->bss[0]->deny_mac,
					   conf->bss[0]->num_deny_mac,
					   accept_acl);
		if (err) {
			wpa_printf(MSG_DEBUG, "Failed to set deny acl");
			return -1;
		}
	}
	return err;
}


static int start_ctrl_iface_bss(struct hostapd_data *hapd)
{
	if (!hapd->iface->interfaces ||
	    !hapd->iface->interfaces->ctrl_iface_init)
		return 0;

	if (hapd->iface->interfaces->ctrl_iface_init(hapd)) {
		wpa_printf(MSG_ERROR,
			   "Failed to setup control interface for %s",
			   hapd->conf->iface);
		return -1;
	}

	return 0;
}


static int start_ctrl_iface(struct hostapd_iface *iface)
{
	size_t i;

	if (!iface->interfaces || !iface->interfaces->ctrl_iface_init)
		return 0;

	for (i = 0; i < iface->num_bss; i++) {
		struct hostapd_data *hapd = iface->bss[i];
		if (iface->interfaces->ctrl_iface_init(hapd)) {
			wpa_printf(MSG_ERROR,
				   "Failed to setup control interface for %s",
				   hapd->conf->iface);
			return -1;
		}
	}

	return 0;
}


/* When NO_IR flag is set and AP is stopped, clean up BSS parameters without
 * deinitializing the driver and the control interfaces. A subsequent
 * REG_CHANGE event can bring the AP back up.
 */
static void hostapd_no_ir_cleanup(struct hostapd_data *bss)
{
	hostapd_bss_deinit_no_free(bss);
	hostapd_free_hapd_data(bss);
	hostapd_cleanup_iface_partial(bss->iface);
}


static int hostapd_no_ir_channel_list_updated(struct hostapd_iface *iface,
					      void *ctx)
{
	bool all_no_ir, is_6ghz;
	int i, j;
	struct hostapd_hw_modes *mode = NULL;

	if (hostapd_get_hw_features(iface))
		return 0;

	all_no_ir = true;
	is_6ghz = false;

	for (i = 0; i < iface->num_hw_features; i++) {
		mode = &iface->hw_features[i];

		if (mode->mode == iface->conf->hw_mode) {
			if (iface->freq > 0 &&
			    !hw_mode_get_channel(mode, iface->freq, NULL)) {
				mode = NULL;
				continue;
			}

			for (j = 0; j < mode->num_channels; j++) {
				if (!(mode->channels[j].flag &
				      HOSTAPD_CHAN_NO_IR))
					all_no_ir = false;

				if (is_6ghz_freq(mode->channels[j].freq))
					is_6ghz = true;
			}
			break;
		}
	}

	if (!mode || !is_6ghz)
		return 0;
	iface->current_mode = mode;

	if (iface->state == HAPD_IFACE_ENABLED) {
		if (!all_no_ir) {
			struct hostapd_channel_data *chan;

			chan = hw_get_channel_freq(iface->current_mode->mode,
						   iface->freq, NULL,
						   iface->hw_features,
						   iface->num_hw_features);

			if (!chan) {
				wpa_printf(MSG_ERROR,
					   "NO_IR: Could not derive chan from freq");
				return 0;
			}

			if (!(chan->flag & HOSTAPD_CHAN_NO_IR))
				return 0;
			wpa_printf(MSG_DEBUG,
				   "NO_IR: The current channel has NO_IR flag now, stop AP.");
		} else {
			wpa_printf(MSG_DEBUG,
				   "NO_IR: All chan in new chanlist are NO_IR, stop AP.");
		}

		hostapd_set_state(iface, HAPD_IFACE_NO_IR);
		iface->is_no_ir = true;
		hostapd_drv_stop_ap(iface->bss[0]);
		hostapd_no_ir_cleanup(iface->bss[0]);
		wpa_msg(iface->bss[0]->msg_ctx, MSG_INFO, AP_EVENT_NO_IR);
	} else if (iface->state == HAPD_IFACE_NO_IR) {
		if (all_no_ir) {
			wpa_printf(MSG_DEBUG,
				   "NO_IR: AP in NO_IR and all chan in the new chanlist are NO_IR. Ignore");
			return 0;
		}

		if (!iface->conf->acs) {
			struct hostapd_channel_data *chan;

			chan = hw_get_channel_freq(iface->current_mode->mode,
						   iface->freq, NULL,
						   iface->hw_features,
						   iface->num_hw_features);
			if (!chan) {
				wpa_printf(MSG_ERROR,
					   "NO_IR: Could not derive chan from freq");
				return 0;
			}

			/* If the last operating channel is NO_IR, trigger ACS.
			 */
			if (chan->flag & HOSTAPD_CHAN_NO_IR) {
				iface->freq = 0;
				iface->conf->channel = 0;
				if (acs_init(iface) != HOSTAPD_CHAN_ACS)
					wpa_printf(MSG_ERROR,
						   "NO_IR: Could not start ACS");
				return 0;
			}
		}

		setup_interface2(iface);
	}

	return 0;
}


static void channel_list_update_timeout(void *eloop_ctx, void *timeout_ctx)
{
	struct hostapd_iface *iface = eloop_ctx;

	if (!iface->wait_channel_update) {
		wpa_printf(MSG_INFO, "Channel list update timeout, but interface was not waiting for it");
		return;
	}

	/*
	 * It is possible that the existing channel list is acceptable, so try
	 * to proceed.
	 */
	wpa_printf(MSG_DEBUG, "Channel list update timeout - try to continue anyway");
	setup_interface2(iface);
}


void hostapd_channel_list_updated(struct hostapd_iface *iface, int initiator)
{
	if (initiator == REGDOM_SET_BY_DRIVER) {
		hostapd_for_each_interface(iface->interfaces,
					   hostapd_no_ir_channel_list_updated,
					   NULL);
		return;
	}

	if (!iface->wait_channel_update || initiator != REGDOM_SET_BY_USER)
		return;

	wpa_printf(MSG_DEBUG, "Channel list updated - continue setup");
	eloop_cancel_timeout(channel_list_update_timeout, iface, NULL);
	setup_interface2(iface);
}


static int setup_interface(struct hostapd_iface *iface)
{
	struct hostapd_data *hapd = iface->bss[0];
	size_t i;

	/*
	 * It is possible that setup_interface() is called after the interface
	 * was disabled etc., in which case driver_ap_teardown is possibly set
	 * to 1. Clear it here so any other key/station deletion, which is not
	 * part of a teardown flow, would also call the relevant driver
	 * callbacks.
	 */
	iface->driver_ap_teardown = 0;

	if (!iface->phy[0]) {
		const char *phy = hostapd_drv_get_radio_name(hapd);
		if (phy) {
			wpa_printf(MSG_DEBUG, "phy: %s", phy);
			os_strlcpy(iface->phy, phy, sizeof(iface->phy));
		}
	}

	/*
	 * Make sure that all BSSes get configured with a pointer to the same
	 * driver interface.
	 */
	for (i = 1; i < iface->num_bss; i++) {
		iface->bss[i]->driver = hapd->driver;
		iface->bss[i]->drv_priv = hapd->drv_priv;
	}

	if (hostapd_validate_bssid_configuration(iface))
		return -1;

	/*
	 * Initialize control interfaces early to allow external monitoring of
	 * channel setup operations that may take considerable amount of time
	 * especially for DFS cases.
	 */
	if (start_ctrl_iface(iface))
		return -1;

	if (hapd->iconf->country[0] && hapd->iconf->country[1]) {
		char country[4], previous_country[4];

		hostapd_set_state(iface, HAPD_IFACE_COUNTRY_UPDATE);
		if (hostapd_get_country(hapd, previous_country) < 0)
			previous_country[0] = '\0';

		os_memcpy(country, hapd->iconf->country, 3);
		country[3] = '\0';
		if (hostapd_set_country(hapd, country) < 0) {
			wpa_printf(MSG_ERROR, "Failed to set country code");
			return -1;
		}

		wpa_printf(MSG_DEBUG, "Previous country code %s, new country code %s",
			   previous_country, country);

		if (os_strncmp(previous_country, country, 2) != 0) {
			wpa_printf(MSG_DEBUG, "Continue interface setup after channel list update");
			iface->wait_channel_update = 1;
			eloop_register_timeout(5, 0,
					       channel_list_update_timeout,
					       iface, NULL);
			return 0;
		}
	}

	return setup_interface2(iface);
}


static int configured_fixed_chan_to_freq(struct hostapd_iface *iface)
{
	int freq, i, j;

	if (!iface->conf->channel)
		return 0;
	if (iface->conf->op_class) {
		freq = ieee80211_chan_to_freq(NULL, iface->conf->op_class,
					      iface->conf->channel);
		if (freq < 0) {
			wpa_printf(MSG_INFO,
				   "Could not convert op_class %u channel %u to operating frequency",
				   iface->conf->op_class, iface->conf->channel);
			return -1;
		}
		iface->freq = freq;
		return 0;
	}

	/* Old configurations using only 2.4/5/60 GHz bands may not specify the
	 * op_class parameter. Select a matching channel from the configured
	 * mode using the channel parameter for these cases.
	 */
	for (j = 0; j < iface->num_hw_features; j++) {
		struct hostapd_hw_modes *mode = &iface->hw_features[j];

		if (iface->conf->hw_mode != HOSTAPD_MODE_IEEE80211ANY &&
		    iface->conf->hw_mode != mode->mode)
			continue;
		for (i = 0; i < mode->num_channels; i++) {
			struct hostapd_channel_data *chan = &mode->channels[i];

			if (chan->chan == iface->conf->channel &&
			    !is_6ghz_freq(chan->freq)) {
				iface->freq = chan->freq;
				return 0;
			}
		}
	}

	wpa_printf(MSG_INFO, "Could not determine operating frequency");
	return -1;
}


static void hostapd_set_6ghz_sec_chan(struct hostapd_iface *iface)
{
	int bw;

	if (!is_6ghz_op_class(iface->conf->op_class))
		return;

	bw = op_class_to_bandwidth(iface->conf->op_class);
	/* Assign the secondary channel if absent in config for
	 * bandwidths > 20 MHz */
	if (bw >= 40 && !iface->conf->secondary_channel) {
		if (((iface->conf->channel - 1) / 4) % 2)
			iface->conf->secondary_channel = -1;
		else
			iface->conf->secondary_channel = 1;
	}
}


static int setup_interface2(struct hostapd_iface *iface)
{
	iface->wait_channel_update = 0;
	iface->is_no_ir = false;

	if (hostapd_get_hw_features(iface)) {
		/* Not all drivers support this yet, so continue without hw
		 * feature data. */
	} else {
		int ret;

		if (iface->conf->acs) {
			iface->freq = 0;
			iface->conf->channel = 0;
		}

		ret = configured_fixed_chan_to_freq(iface);
		if (ret < 0)
			goto fail;

		if (iface->conf->op_class) {
			enum oper_chan_width ch_width;

			ch_width = op_class_to_ch_width(iface->conf->op_class);
			hostapd_set_oper_chwidth(iface->conf, ch_width);
			hostapd_set_6ghz_sec_chan(iface);
		}

		ret = hostapd_select_hw_mode(iface);
		if (ret < 0) {
			wpa_printf(MSG_ERROR, "Could not select hw_mode and "
				   "channel. (%d)", ret);
			goto fail;
		}
		if (ret == 1) {
			wpa_printf(MSG_DEBUG, "Interface initialization will be completed in a callback (ACS)");
			return 0;
		}
		ret = hostapd_check_edmg_capab(iface);
		if (ret < 0)
			goto fail;
		ret = hostapd_check_he_6ghz_capab(iface);
		if (ret < 0)
			goto fail;
		ret = hostapd_check_ht_capab(iface);
		if (ret < 0)
			goto fail;
		if (ret == 1) {
			wpa_printf(MSG_DEBUG, "Interface initialization will "
				   "be completed in a callback");
			return 0;
		}

		if (iface->conf->ieee80211h)
			wpa_printf(MSG_DEBUG, "DFS support is enabled");
	}
	return hostapd_setup_interface_complete(iface, 0);

fail:
	if (iface->is_no_ir) {
		/* If AP is in NO_IR state, it can be reenabled by the driver
		 * regulatory update and EVENT_CHANNEL_LIST_CHANGED. */
		hostapd_set_state(iface, HAPD_IFACE_NO_IR);
		wpa_msg(iface->bss[0]->msg_ctx, MSG_INFO, AP_EVENT_NO_IR);
		return 0;
	}

	hostapd_set_state(iface, HAPD_IFACE_DISABLED);
	wpa_msg(iface->bss[0]->msg_ctx, MSG_INFO, AP_EVENT_DISABLED);
	if (iface->interfaces && iface->interfaces->terminate_on_error)
		eloop_terminate();
	return -1;
}


#ifdef CONFIG_FST

static const u8 * fst_hostapd_get_bssid_cb(void *ctx)
{
	struct hostapd_data *hapd = ctx;

	return hapd->own_addr;
}


static void fst_hostapd_get_channel_info_cb(void *ctx,
					    enum hostapd_hw_mode *hw_mode,
					    u8 *channel)
{
	struct hostapd_data *hapd = ctx;

	*hw_mode = ieee80211_freq_to_chan(hapd->iface->freq, channel);
}


static int fst_hostapd_get_hw_modes_cb(void *ctx,
				       struct hostapd_hw_modes **modes)
{
	struct hostapd_data *hapd = ctx;

	*modes = hapd->iface->hw_features;
	return hapd->iface->num_hw_features;
}


static void fst_hostapd_set_ies_cb(void *ctx, const struct wpabuf *fst_ies)
{
	struct hostapd_data *hapd = ctx;

	if (hapd->iface->fst_ies != fst_ies) {
		hapd->iface->fst_ies = fst_ies;
		if (ieee802_11_set_beacon(hapd))
			wpa_printf(MSG_WARNING, "FST: Cannot set beacon");
	}
}


static int fst_hostapd_send_action_cb(void *ctx, const u8 *da,
				      struct wpabuf *buf)
{
	struct hostapd_data *hapd = ctx;

	return hostapd_drv_send_action(hapd, hapd->iface->freq, 0, da,
				       wpabuf_head(buf), wpabuf_len(buf));
}


static const struct wpabuf * fst_hostapd_get_mb_ie_cb(void *ctx, const u8 *addr)
{
	struct hostapd_data *hapd = ctx;
	struct sta_info *sta = ap_get_sta(hapd, addr);

	return sta ? sta->mb_ies : NULL;
}


static void fst_hostapd_update_mb_ie_cb(void *ctx, const u8 *addr,
					const u8 *buf, size_t size)
{
	struct hostapd_data *hapd = ctx;
	struct sta_info *sta = ap_get_sta(hapd, addr);

	if (sta) {
		struct mb_ies_info info;

		if (!mb_ies_info_by_ies(&info, buf, size)) {
			wpabuf_free(sta->mb_ies);
			sta->mb_ies = mb_ies_by_info(&info);
		}
	}
}


static const u8 * fst_hostapd_get_sta(struct fst_get_peer_ctx **get_ctx,
				      bool mb_only)
{
	struct sta_info *s = (struct sta_info *) *get_ctx;

	if (mb_only) {
		for (; s && !s->mb_ies; s = s->next)
			;
	}

	if (s) {
		*get_ctx = (struct fst_get_peer_ctx *) s->next;

		return s->addr;
	}

	*get_ctx = NULL;
	return NULL;
}


static const u8 * fst_hostapd_get_peer_first(void *ctx,
					     struct fst_get_peer_ctx **get_ctx,
					     bool mb_only)
{
	struct hostapd_data *hapd = ctx;

	*get_ctx = (struct fst_get_peer_ctx *) hapd->sta_list;

	return fst_hostapd_get_sta(get_ctx, mb_only);
}


static const u8 * fst_hostapd_get_peer_next(void *ctx,
					    struct fst_get_peer_ctx **get_ctx,
					    bool mb_only)
{
	return fst_hostapd_get_sta(get_ctx, mb_only);
}


void fst_hostapd_fill_iface_obj(struct hostapd_data *hapd,
				struct fst_wpa_obj *iface_obj)
{
	os_memset(iface_obj, 0, sizeof(*iface_obj));
	iface_obj->ctx = hapd;
	iface_obj->get_bssid = fst_hostapd_get_bssid_cb;
	iface_obj->get_channel_info = fst_hostapd_get_channel_info_cb;
	iface_obj->get_hw_modes = fst_hostapd_get_hw_modes_cb;
	iface_obj->set_ies = fst_hostapd_set_ies_cb;
	iface_obj->send_action = fst_hostapd_send_action_cb;
	iface_obj->get_mb_ie = fst_hostapd_get_mb_ie_cb;
	iface_obj->update_mb_ie = fst_hostapd_update_mb_ie_cb;
	iface_obj->get_peer_first = fst_hostapd_get_peer_first;
	iface_obj->get_peer_next = fst_hostapd_get_peer_next;
}

#endif /* CONFIG_FST */

#ifdef CONFIG_OWE

static int hostapd_owe_iface_iter(struct hostapd_iface *iface, void *ctx)
{
	struct hostapd_data *hapd = ctx;
	size_t i;

	for (i = 0; i < iface->num_bss; i++) {
		struct hostapd_data *bss = iface->bss[i];

		if (os_strcmp(hapd->conf->owe_transition_ifname,
			      bss->conf->iface) != 0)
			continue;

		wpa_printf(MSG_DEBUG,
			   "OWE: ifname=%s found transition mode ifname=%s BSSID "
			   MACSTR " SSID %s",
			   hapd->conf->iface, bss->conf->iface,
			   MAC2STR(bss->own_addr),
			   wpa_ssid_txt(bss->conf->ssid.ssid,
					bss->conf->ssid.ssid_len));
		if (!bss->conf->ssid.ssid_set || !bss->conf->ssid.ssid_len ||
		    is_zero_ether_addr(bss->own_addr))
			continue;

		os_memcpy(hapd->conf->owe_transition_bssid, bss->own_addr,
			  ETH_ALEN);
		os_memcpy(hapd->conf->owe_transition_ssid,
			  bss->conf->ssid.ssid, bss->conf->ssid.ssid_len);
		hapd->conf->owe_transition_ssid_len = bss->conf->ssid.ssid_len;
		wpa_printf(MSG_DEBUG,
			   "OWE: Copied transition mode information");
		return 1;
	}

	return 0;
}


int hostapd_owe_trans_get_info(struct hostapd_data *hapd)
{
	if (hapd->conf->owe_transition_ssid_len > 0 &&
	    !is_zero_ether_addr(hapd->conf->owe_transition_bssid))
		return 0;

	/* Find transition mode SSID/BSSID information from a BSS operated by
	 * this hostapd instance. */
	if (!hapd->iface->interfaces ||
	    !hapd->iface->interfaces->for_each_interface)
		return hostapd_owe_iface_iter(hapd->iface, hapd);
	else
		return hapd->iface->interfaces->for_each_interface(
			hapd->iface->interfaces, hostapd_owe_iface_iter, hapd);
}


static int hostapd_owe_iface_iter2(struct hostapd_iface *iface, void *ctx)
{
	size_t i;

	for (i = 0; i < iface->num_bss; i++) {
		struct hostapd_data *bss = iface->bss[i];
		int res;

		if (!bss->conf->owe_transition_ifname[0])
			continue;
		if (bss->iface->state != HAPD_IFACE_ENABLED) {
			wpa_printf(MSG_DEBUG,
				   "OWE: Interface %s state %s - defer beacon update",
				   bss->conf->iface,
				   hostapd_state_text(bss->iface->state));
			continue;
		}
		res = hostapd_owe_trans_get_info(bss);
		if (res == 0)
			continue;
		wpa_printf(MSG_DEBUG,
			   "OWE: Matching transition mode interface enabled - update beacon data for %s",
			   bss->conf->iface);
		ieee802_11_set_beacon(bss);
	}

	return 0;
}

#endif /* CONFIG_OWE */


static void hostapd_owe_update_trans(struct hostapd_iface *iface)
{
#ifdef CONFIG_OWE
	/* Check whether the enabled BSS can complete OWE transition mode
	 * configuration for any pending interface. */
	if (!iface->interfaces ||
	    !iface->interfaces->for_each_interface)
		hostapd_owe_iface_iter2(iface, NULL);
	else
		iface->interfaces->for_each_interface(
			iface->interfaces, hostapd_owe_iface_iter2, NULL);
#endif /* CONFIG_OWE */
}


static void hostapd_interface_setup_failure_handler(void *eloop_ctx,
						    void *timeout_ctx)
{
	struct hostapd_iface *iface = eloop_ctx;
	struct hostapd_data *hapd;

	if (iface->num_bss < 1 || !iface->bss || !iface->bss[0])
		return;
	hapd = iface->bss[0];
	if (hapd->setup_complete_cb)
		hapd->setup_complete_cb(hapd->setup_complete_cb_ctx);
}


static int hostapd_setup_interface_complete_sync(struct hostapd_iface *iface,
						 int err)
{
	struct hostapd_data *hapd = iface->bss[0];
	size_t j;
	u8 *prev_addr;
	int delay_apply_cfg = 0;
	int res_dfs_offload = 0;

	if (err)
		goto fail;

	hostapd_ubus_add_iface(iface);
	wpa_printf(MSG_DEBUG, "Completing interface initialization");
	if (iface->freq) {
#ifdef NEED_AP_MLME
		int res;
#endif /* NEED_AP_MLME */

		wpa_printf(MSG_DEBUG, "Mode: %s  Channel: %d  "
			   "Frequency: %d MHz",
			   hostapd_hw_mode_txt(iface->conf->hw_mode),
			   iface->conf->channel, iface->freq);

#ifdef NEED_AP_MLME
		/* Handle DFS only if it is not offloaded to the driver */
		if (!(iface->drv_flags & WPA_DRIVER_FLAGS_DFS_OFFLOAD)) {
			/* Check DFS */
			res = hostapd_handle_dfs(iface);
			if (res <= 0) {
				if (res < 0)
					goto fail;
				return res;
			}
		} else {
			/* If DFS is offloaded to the driver */
			res_dfs_offload = hostapd_handle_dfs_offload(iface);
			if (res_dfs_offload <= 0) {
				if (res_dfs_offload < 0)
					goto fail;
			} else {
				wpa_printf(MSG_DEBUG,
					   "Proceed with AP/channel setup");
				/*
				 * If this is a DFS channel, move to completing
				 * AP setup.
				 */
				if (res_dfs_offload == 1)
					goto dfs_offload;
				/* Otherwise fall through. */
			}
		}
#endif /* NEED_AP_MLME */

#ifdef CONFIG_MESH
		if (iface->mconf != NULL) {
			wpa_printf(MSG_DEBUG,
				   "%s: Mesh configuration will be applied while joining the mesh network",
				   iface->bss[0]->conf->iface);
			delay_apply_cfg = 1;
		}
#endif /* CONFIG_MESH */

		if (!delay_apply_cfg &&
		    hostapd_set_freq(hapd, hapd->iconf->hw_mode, iface->freq,
				     hapd->iconf->channel,
				     hapd->iconf->enable_edmg,
				     hapd->iconf->edmg_channel,
				     hapd->iconf->ieee80211n,
				     hapd->iconf->ieee80211ac,
				     hapd->iconf->ieee80211ax,
				     hapd->iconf->ieee80211be,
				     hapd->iconf->secondary_channel,
				     hostapd_get_oper_chwidth(hapd->iconf),
				     hostapd_get_oper_centr_freq_seg0_idx(
					     hapd->iconf),
				     hostapd_get_oper_centr_freq_seg1_idx(
					     hapd->iconf))) {
			wpa_printf(MSG_ERROR, "Could not set channel for "
				   "kernel driver");
			goto fail;
		}
	}

	if (iface->current_mode) {
		if (hostapd_prepare_rates(iface, iface->current_mode)) {
			wpa_printf(MSG_ERROR, "Failed to prepare rates "
				   "table.");
			hostapd_logger(hapd, NULL, HOSTAPD_MODULE_IEEE80211,
				       HOSTAPD_LEVEL_WARNING,
				       "Failed to prepare rates table.");
			goto fail;
		}
	}

	if (hapd->iconf->rts_threshold >= -1 &&
	    hostapd_set_rts(hapd, hapd->iconf->rts_threshold) &&
	    hapd->iconf->rts_threshold >= -1) {
		wpa_printf(MSG_ERROR, "Could not set RTS threshold for "
			   "kernel driver");
		goto fail;
	}

	if (hapd->iconf->fragm_threshold >= -1 &&
	    hostapd_set_frag(hapd, hapd->iconf->fragm_threshold) &&
	    hapd->iconf->fragm_threshold != -1) {
		wpa_printf(MSG_ERROR, "Could not set fragmentation threshold "
			   "for kernel driver");
		goto fail;
	}

	prev_addr = hapd->own_addr;

	for (j = 0; j < iface->num_bss; j++) {
		hapd = iface->bss[j];
		if (j)
			os_memcpy(hapd->own_addr, prev_addr, ETH_ALEN);
		if (hostapd_setup_bss(hapd, j == 0, !iface->conf->mbssid)) {
			for (;;) {
				hapd = iface->bss[j];
				hostapd_bss_deinit_no_free(hapd);
				hostapd_free_hapd_data(hapd);
				if (j == 0)
					break;
				j--;
			}
			goto fail;
		}
		if (is_zero_ether_addr(hapd->conf->bssid))
			prev_addr = hapd->own_addr;
	}

	if (hapd->iconf->mbssid) {
		for (j = 0; hapd->iconf->mbssid && j < iface->num_bss; j++) {
			hapd = iface->bss[j];
			if (hostapd_start_beacon(hapd, true)) {
				for (;;) {
					hapd = iface->bss[j];
					hostapd_bss_deinit_no_free(hapd);
					hostapd_free_hapd_data(hapd);
					if (j == 0)
						break;
					j--;
				}
				goto fail;
			}
		}
	}

	hapd = iface->bss[0];

	hostapd_tx_queue_params(iface);

	ap_list_init(iface);

	hostapd_set_acl(hapd);

	if (hostapd_driver_commit(hapd) < 0) {
		wpa_printf(MSG_ERROR, "%s: Failed to commit driver "
			   "configuration", __func__);
		goto fail;
	}

	/*
	 * WPS UPnP module can be initialized only when the "upnp_iface" is up.
	 * If "interface" and "upnp_iface" are the same (e.g., non-bridge
	 * mode), the interface is up only after driver_commit, so initialize
	 * WPS after driver_commit.
	 */
	for (j = 0; j < iface->num_bss; j++) {
		if (hostapd_init_wps_complete(iface->bss[j]))
			goto fail;
	}

	if ((iface->drv_flags & WPA_DRIVER_FLAGS_DFS_OFFLOAD) &&
	    !res_dfs_offload) {
		/*
		 * If freq is DFS, and DFS is offloaded to the driver, then wait
		 * for CAC to complete.
		 */
		wpa_printf(MSG_DEBUG, "%s: Wait for CAC to complete", __func__);
		return res_dfs_offload;
	}

#ifdef NEED_AP_MLME
dfs_offload:
#endif /* NEED_AP_MLME */

#ifdef CONFIG_FST
	if (hapd->iconf->fst_cfg.group_id[0]) {
		struct fst_wpa_obj iface_obj;

		fst_hostapd_fill_iface_obj(hapd, &iface_obj);
		iface->fst = fst_attach(hapd->conf->iface, hapd->own_addr,
					&iface_obj, &hapd->iconf->fst_cfg);
		if (!iface->fst) {
			wpa_printf(MSG_ERROR, "Could not attach to FST %s",
				   hapd->iconf->fst_cfg.group_id);
			goto fail;
		}
	}
#endif /* CONFIG_FST */

	hostapd_set_state(iface, HAPD_IFACE_ENABLED);
	hostapd_owe_update_trans(iface);
	airtime_policy_update_init(iface);
	wpa_msg(iface->bss[0]->msg_ctx, MSG_INFO, AP_EVENT_ENABLED);
	if (hapd->setup_complete_cb)
		hapd->setup_complete_cb(hapd->setup_complete_cb_ctx);

#ifdef CONFIG_MESH
	if (delay_apply_cfg && !iface->mconf) {
		wpa_printf(MSG_ERROR, "Error while completing mesh init");
		goto fail;
	}
#endif /* CONFIG_MESH */

	wpa_printf(MSG_DEBUG, "%s: Setup of interface done.",
		   iface->bss[0]->conf->iface);
	if (iface->interfaces && iface->interfaces->terminate_on_error > 0)
		iface->interfaces->terminate_on_error--;

	for (j = 0; j < iface->num_bss; j++)
		hostapd_neighbor_set_own_report(iface->bss[j]);

	if (iface->interfaces && iface->interfaces->count > 1)
		ieee802_11_set_beacons(iface);

	return 0;

fail:
	wpa_printf(MSG_ERROR, "Interface initialization failed");
	hostapd_ubus_free_iface(iface);

	if (iface->is_no_ir) {
		hostapd_set_state(iface, HAPD_IFACE_NO_IR);
		wpa_msg(hapd->msg_ctx, MSG_INFO, AP_EVENT_NO_IR);
		return 0;
	}

	hostapd_set_state(iface, HAPD_IFACE_DISABLED);
	wpa_msg(hapd->msg_ctx, MSG_INFO, AP_EVENT_DISABLED);
#ifdef CONFIG_FST
	if (iface->fst) {
		fst_detach(iface->fst);
		iface->fst = NULL;
	}
#endif /* CONFIG_FST */

	if (iface->interfaces && iface->interfaces->terminate_on_error) {
		eloop_terminate();
	} else if (hapd->setup_complete_cb) {
		/*
		 * Calling hapd->setup_complete_cb directly may cause iface
		 * deinitialization which may be accessed later by the caller.
		 */
		eloop_register_timeout(0, 0,
				       hostapd_interface_setup_failure_handler,
				       iface, NULL);
	}

	return -1;
}
#if 1
int initializeDeviceBuffer(
		u8 *buffer,
		size_t buffer_size,
		u8 deviceID,   //设备ID
		u8 deviceType,    //设备类型
		u32 deviceCapability, // 使用 uint32_t 确保4字节
		u8 *rokeyID,       //设备标识
		const u8 *encryptionSuites,     //加密算法套件
		const u8 *macAddress     //MAC地址
	){
    u8 T;
    u8 L;
		if (buffer == NULL || !rokeyID || !encryptionSuites ||
            buffer_size < 27 + NUM_MyEncryption) {
			wpa_printf(MSG_INFO, "Error: Buffer is NULL or buffer_size is 0.");
			return -1;
		}
		if (macAddress == NULL) {
			wpa_printf(MSG_INFO, "Error: macAddress is NULL.");
			return -1;
		}

		u8 *ptr = buffer;
		size_t bytes_written = 0;

		// 1. 设备编号 (1字节)
		if (bytes_written + 1 > buffer_size) return -1;
		T = 0;
		*ptr++ = T;
		*ptr++ = deviceID;
		bytes_written += 2;

		// 2. 设备类型 (1字节)
		if (bytes_written + 1 > buffer_size) return -1;
		T = 1;
		*ptr++ = T;
		*ptr++ = deviceType;
		bytes_written += 2;

		// 3. 设备能力 (4字节)
		// 注意：这里直接拷贝 uint32_t，其字节序取决于当前系统的字节序。
		// 如果需要跨平台兼容，可能需要手动进行字节序转换（例如，转换为大端序）。
		if (bytes_written + sizeof(uint32_t) > buffer_size) return -1;
		T = 10;
		*ptr++ = T;
		WPA_PUT_BE32(ptr, deviceCapability);
		ptr += sizeof(uint32_t);
		bytes_written += sizeof(uint32_t)+1;

		// 4. 设备的ROKEY标识 (1字节)
		// 假设“一个字节的数组”意味着一个单字节的值
		if (bytes_written + 1 > buffer_size) return -1;
		T = 67;
		*ptr++ = T;
		L = 6;
		*ptr++ = L;
		memcpy(ptr,rokeyID,6);
		ptr += 6;
		bytes_written += 8;

		// 5. 指示设备所支持的加密算法套件
		// 先写入套件的数量 (1字节)，然后写入每个套件 (每个1字节)
		if (bytes_written + NUM_MyEncryption > buffer_size) return -1;
		T = 64;
		*ptr++ = T;
		L = 1;
		*ptr++ = L;
		memcpy(ptr, encryptionSuites, NUM_MyEncryption);
		ptr += NUM_MyEncryption;
		bytes_written += NUM_MyEncryption+2;

		// 6. 设备自身的MAC地址 (6字节)
		if (bytes_written + MAC_ADDRESS_LEN > buffer_size) return -1;
			T = 65;
		*ptr++ = T;
		L = 6;
		*ptr++ = L;
		memcpy(ptr, macAddress, MAC_ADDRESS_LEN);
		ptr += MAC_ADDRESS_LEN;
		bytes_written += MAC_ADDRESS_LEN+2;
		
		return (int)bytes_written;
	}
bool device_secure_init(u8 mac[], u32 cap, u8 DevNo, u8 DevType, u8 ROKHID[], u8 CIP[]) {
    //设备初始化参数赋值
    u8 device_buffer[MAX_BUFFER_SIZE];
    u8 pOutPara[MAX_BUFFER_SIZE];
    u32 puiOutPara[MAX_BUFFER_SIZE];
    u8 data_out[4 * 512];
    unsigned int cos_ret;
    unsigned int init_ret;
	    if (pwl_ukey_runtime_init() < 0 || pwl_ukey_open() < 0)
	        return 1;
    memset(device_buffer, 0, MAX_BUFFER_SIZE); // 清空缓冲区
    memset(pOutPara, 0, sizeof(pOutPara));
    memset(puiOutPara, 0, sizeof(puiOutPara));
    memset(data_out, 0, sizeof(data_out));
    int actual_size = initializeDeviceBuffer(
                                             device_buffer,
                                             MAX_BUFFER_SIZE,
                                             DevNo,
                                             DevType,
                                             cap,
                                             ROKHID,
                                             CIP,
                                             mac
                                             );
    if (actual_size != -1) {
        wpa_printf(MSG_INFO,
                   "PWL_HS_AP_UKEY_INIT: build InitSecDev input ok in_len=%d dev_no=%u dev_type=%u cap=0x%08x ap_mac="
                   MACSTR,
                   actual_size, DevNo, DevType, cap, MAC2STR(mac));
//        wpa_printf(MSG_INFO, "data is: ");
        //			for (int i = 0; i < actual_size; i++) {
        //				wpa_printf(MSG_INFO, "%02X ", (unsigned char)device_buffer[i]);
        //			}
        //    }
	        if (pwl_ukey_is_real()) {
	            cos_ret = PWL_GetCosVersion(sizeof(data_out), data_out);
	            data_out[sizeof(data_out) - 1] = '\0';
	            wpa_printf(MSG_INFO,
	                       "PWL_HS_AP_UKEY_INIT: PWL_GetCosVersion ret=%u buf_size=%u version='%s'",
	                       cos_ret, (unsigned int) sizeof(data_out), data_out);
	            wpa_printf(MSG_INFO,
	                       "PWL_HS_AP_UKEY_INIT: calling PWL_InitSecDev in_len=%d out_cap=%zu",
	                       actual_size, sizeof(pOutPara));
	            puiOutPara[0] = sizeof(pOutPara);
	            init_ret = PWL_InitSecDev(device_buffer, actual_size,
	                                      pOutPara, puiOutPara);
	        } else {
	            os_strlcpy((char *) data_out, "PWL simulated provider",
	                       sizeof(data_out));
	            cos_ret = 0;
	            os_memcpy(pOutPara, mac, ETH_ALEN);
	            puiOutPara[0] = ETH_ALEN;
	            init_ret = 0;
	            wpa_printf(MSG_INFO,
	                       "PWL_HS_AP_UKEY_INIT: simulated provider initialized");
	        }
        wpa_printf(MSG_INFO,
                   "PWL_HS_AP_UKEY_INIT: PWL_InitSecDev ret=%u out_len=%u",
                   init_ret, puiOutPara[0]);
        wpa_hexdump(MSG_MSGDUMP, "PWL_HS_AP_UKEY_INIT InitSecDev output",
                    pOutPara, puiOutPara[0] <= sizeof(pOutPara) ? puiOutPara[0] : sizeof(pOutPara));
        if (cos_ret == 0 && init_ret == 0 &&
            puiOutPara[0] >= MAC_ADDRESS_LEN &&
            puiOutPara[0] <= sizeof(pOutPara)) {
            wpa_printf(MSG_INFO, "PWL_HS_AP_UKEY_INIT: device mac=%02X:%02X:%02X:%02X:%02X:%02X",
                       pOutPara[0], pOutPara[1], pOutPara[2],
                       pOutPara[3], pOutPara[4], pOutPara[5]);
            return 0;
        }else {
            wpa_printf(MSG_ERROR,
                       "PWL_HS_AP_UKEY_INIT: PWL_InitSecDev failed ret=%u out_len=%u",
                       init_ret, puiOutPara[0]);
            return 1;
        }
    }
    wpa_printf(MSG_ERROR,
               "PWL_HS_AP_UKEY_INIT: failed to build InitSecDev input buffer");
    return 1;
}

//int SecParaBuffer(
//    u8 *buffer,
//    size_t buffer_size,
//    u8 deviceID,
//    u16 beaconPeriod,      // 2字节
//    u64 securityParamTime  // 8字节
//) {
//    u8 T;
//    u8 L;
//    if (buffer == NULL || buffer_size == 0) {
//        wap_printf(MSG_INFO, "Error: Buffer is NULL or buffer_size is 0.");
//        return -1;
//    }
//
//    // 计算所需总大小
//    // 1 (deviceID) + 2 (beaconPeriod) + 8 (securityParamTime) = 11 字节
//    const size_t required_size = 1 + sizeof(uint16_t) + sizeof(uint64_t);
//
//    if (buffer_size < required_size) {
//        wpa_printf(MSG_INFO, "Error: Buffer size (%ld) is too small. Required: %ld bytes.", buffer_size, required_size);
//        return -1;
//    }
//
//    u8 *ptr = buffer;
//    size_t bytes_written = 0;
//
//    // 1. 设备号 (1字节)
//    T = 0;
//    *ptr++ = T;
//    *ptr++ = deviceID;
//    bytes_written += 2;
//    // 2. Beacon的广播周期 (2字节)
//    T = 5;
//    *ptr++ = T;
//    memcpy(ptr, &beaconPeriod, sizeof(uint16_t));
//    ptr += sizeof(uint16_t);
//    bytes_written += sizeof(uint16_t)+1;
//
//    // 3. 请求设备的安全参数时间 (8字节)
//    // 注意：这里直接拷贝 uint64_t，其字节序取决于当前系统的字节序。。
//        T = 14;
//    *ptr++ = T;
//    memcpy(ptr, &securityParamTime, sizeof(uint64_t));
//    ptr += sizeof(uint64_t);
//    bytes_written += sizeof(uint64_t)+1;
//    return (int)bytes_written;
//}
//int  device_GetAPSec(u8 DevNo,u64 timestamp,u16 beacon_interval,u8 **output_packet,u32 **output_len){
//   u8 pInParaAP[MAX_BUFFER_SIZE];
//    int actual_size = SecParaBuffer(
//        pInParaAP,
//        MAX_BUFFER_SIZE,
//        DevNo,
//        beacon_interval,
//        timestamp
//    );
//    
//    u8 *packet_buffer = NULL;
//    u32 *len= NULL;
//    packet_buffer = os_malloc(MAX_RETURN_SIZE);
//    len =os_malloc(MAX_RETURN_SIZE);
//    os_memset(packet_buffer, 0, MAX_RETURN_SIZE);
//    os_memset(len, 0, MAX_RETURN_SIZE);
//    wpa_printf(MSG_INFO,"timestamp:%llu",timestamp);
//    if (actual_size != -1) {
//        wpa_printf(MSG_INFO, "into device_GetAPSec");
//        wpa_printf(MSG_INFO, "AP_data ok,Total bytes: %d", actual_size);
//}
//    PWL_GetAPSecPara(pInParaAP,actual_size,packet_buffer,len);
//    if (packet_buffer != NULL) {
//        wpa_printf(MSG_INFO,"data length : %d\n",len[0]);
//        wpa_hexdump(MSG_INFO,"Buffer Content",packet_buffer,len[0]);
//        *output_packet = packet_buffer;
//        *output_len = len;
//        return 0;
//}
//    return -1;
//}
//
//u64 get_milliseconds_timestamp(void) {
//    struct timespec ts;
//    u64 timestamp_ms = 0;
//
//    if (clock_gettime(CLOCK_REALTIME, &ts) == 0) {
//        timestamp_ms = (u64)ts.tv_sec * 1000ULL + ts.tv_nsec / 1000000ULL;
//    } else {
//        timestamp_ms = 0;
//    }
//
//    return timestamp_ms;
//}
#endif
/**
 * hostapd_setup_interface_complete - Complete interface setup
 *
 * This function is called when previous steps in the interface setup has been
 * completed. This can also start operations, e.g., DFS, that will require
 * additional processing before interface is ready to be enabled. Such
 * operations will call this function from eloop callbacks when finished.
 */
int hostapd_setup_interface_complete(struct hostapd_iface *iface, int err)
{
	struct hapd_interfaces *interfaces = iface->interfaces;
	struct hostapd_data *hapd = iface->bss[0];
    #if 1
    u8 DevN = 0x00;
    u8 DevT = 0x00;
    wpa_printf(MSG_INFO, "MY_KEY_MGMT: security_device_initialized=%d", iface->device_initialized);
    if(!iface->device_initialized){
        wpa_printf(MSG_INFO, "MY_KEY_MGMT: security_device_init");
        u32 cap = 0;
        u8 ROKHID[] = {0X00,0X00,0X00,0X00,0X00,0X00};
        u8 myEncryptionSuites[] = {0x01}; // 示例加密套件
        // 声明数组
        u8 mac[6];
        // 使用 memcpy 复制内容
        // 确保 hapd->own_addr 也是一个大小至少为 6 的 u8 数组
        memcpy(mac, hapd->own_addr, 6);
        if (device_secure_init(mac, cap, DevN, DevT, ROKHID, myEncryptionSuites)!= 0){
            wpa_printf(MSG_ERROR, "MY_KEY_MGMT: security_device_init failed for interface %s!", hapd->conf->iface);
            return -1;
        }
        wpa_printf(MSG_INFO, "MY_KEY_MGMT: security_device_init successful for interface %s.", hapd->conf->iface);
        iface->device_initialized = true;
        
        hapd->Pout_APSecPara = NULL;
        hapd->Poutlen_APSecPara = 0;
        hapd->beacon_generated = false;
    }
    else {
        wpa_printf(MSG_DEBUG, "MY_KEY_MGMT: Security device already initialized for interface %s, skipping.", hapd->conf->iface);
    }

//    if (iface->device_initialized && !hapd->beacon_generated) {
//        wpa_printf(MSG_INFO, "MY_KEY_MGMT: Calling generate_beacon_key_packet for interface %s.", hapd->conf->iface);
//        u16 beacon_interval = hapd->iconf->beacon_int;
//        u64 timestamp = get_milliseconds_timestamp();
//        if (device_GetAPSec(DevN, timestamp, beacon_interval,
//                                               &hapd->Pout_APSecPara, &hapd->Poutlen_APSecPara) != 0) {
//                    wpa_printf(MSG_ERROR, "MY_KEY_MGMT: Failed to generate beacon key/params packet for interface %s!", hapd->conf->iface);
//                    iface->device_initialized = false;
//                    return -1;
//                }
//        hapd->beacon_generated = true;
//        wpa_printf(MSG_INFO, "MY_KEY_MGMT: Beacon key/params packet generated successfully for interface %s (len: %zu).",
//                          hapd->conf->iface, hapd->Poutlen_APSecPara[0]);
//    } else if (!iface->device_initialized) {
//           wpa_printf(MSG_WARNING, "MY_KEY_MGMT: Security device not initialized for interface %s, skipping packet generation.", hapd->conf->iface);
//       } else {
//           wpa_printf(MSG_DEBUG, "MY_KEY_MGMT: Beacon key/params packet already generated for interface %s.", hapd->conf->iface);
   //   }
    #endif
    unsigned int i;
	int not_ready_in_sync_ifaces = 0;

	if (!iface->need_to_start_in_sync)
		return hostapd_setup_interface_complete_sync(iface, err);

	if (err) {
		wpa_printf(MSG_ERROR, "Interface initialization failed");
		iface->need_to_start_in_sync = 0;

		if (iface->is_no_ir) {
			hostapd_set_state(iface, HAPD_IFACE_NO_IR);
			wpa_msg(hapd->msg_ctx, MSG_INFO, AP_EVENT_NO_IR);
			return 0;
		}

		hostapd_set_state(iface, HAPD_IFACE_DISABLED);
		wpa_msg(hapd->msg_ctx, MSG_INFO, AP_EVENT_DISABLED);
		if (interfaces && interfaces->terminate_on_error)
			eloop_terminate();
		return -1;
	}

	if (iface->ready_to_start_in_sync) {
		/* Already in ready and waiting. should never happpen */
		return 0;
	}

	for (i = 0; i < interfaces->count; i++) {
		if (interfaces->iface[i]->need_to_start_in_sync &&
		    !interfaces->iface[i]->ready_to_start_in_sync)
			not_ready_in_sync_ifaces++;
	}

	/*
	 * Check if this is the last interface, if yes then start all the other
	 * waiting interfaces. If not, add this interface to the waiting list.
	 */
	if (not_ready_in_sync_ifaces > 1 && iface->state == HAPD_IFACE_DFS) {
		/*
		 * If this interface went through CAC, do not synchronize, just
		 * start immediately.
		 */
		iface->need_to_start_in_sync = 0;
		wpa_printf(MSG_INFO,
			   "%s: Finished CAC - bypass sync and start interface",
			   iface->bss[0]->conf->iface);
		return hostapd_setup_interface_complete_sync(iface, err);
	}

	if (not_ready_in_sync_ifaces > 1) {
		/* need to wait as there are other interfaces still coming up */
		iface->ready_to_start_in_sync = 1;
		wpa_printf(MSG_INFO,
			   "%s: Interface waiting to sync with other interfaces",
			   iface->bss[0]->conf->iface);
		return 0;
	}

	wpa_printf(MSG_INFO,
		   "%s: Last interface to sync - starting all interfaces",
		   iface->bss[0]->conf->iface);
	iface->need_to_start_in_sync = 0;
	hostapd_setup_interface_complete_sync(iface, err);
	for (i = 0; i < interfaces->count; i++) {
		if (interfaces->iface[i]->need_to_start_in_sync &&
		    interfaces->iface[i]->ready_to_start_in_sync) {
			hostapd_setup_interface_complete_sync(
				interfaces->iface[i], 0);
			/* Only once the interfaces are sync started */
			interfaces->iface[i]->need_to_start_in_sync = 0;
		}
	}

	return 0;
}


/**
 * hostapd_setup_interface - Setup of an interface
 * @iface: Pointer to interface data.
 * Returns: 0 on success, -1 on failure
 *
 * Initializes the driver interface, validates the configuration,
 * and sets driver parameters based on the configuration.
 * Flushes old stations, sets the channel, encryption,
 * beacons, and WDS links based on the configuration.
 *
 * If interface setup requires more time, e.g., to perform HT co-ex scans, ACS,
 * or DFS operations, this function returns 0 before such operations have been
 * completed. The pending operations are registered into eloop and will be
 * completed from eloop callbacks. Those callbacks end up calling
 * hostapd_setup_interface_complete() once setup has been completed.
 */
int hostapd_setup_interface(struct hostapd_iface *iface)
{
	int ret;

	if (!iface->conf)
		return -1;
	ret = setup_interface(iface);
	if (ret) {
		wpa_printf(MSG_ERROR, "%s: Unable to setup interface.",
			   iface->conf->bss[0]->iface);
		return -1;
	}

	return 0;
}


/**
 * hostapd_alloc_bss_data - Allocate and initialize per-BSS data
 * @hapd_iface: Pointer to interface data
 * @conf: Pointer to per-interface configuration
 * @bss: Pointer to per-BSS configuration for this BSS
 * Returns: Pointer to allocated BSS data
 *
 * This function is used to allocate per-BSS data structure. This data will be
 * freed after hostapd_cleanup() is called for it during interface
 * deinitialization.
 */
struct hostapd_data *
hostapd_alloc_bss_data(struct hostapd_iface *hapd_iface,
		       struct hostapd_config *conf,
		       struct hostapd_bss_config *bss)
{
	struct hostapd_data *hapd;

	hapd = os_zalloc(sizeof(*hapd));
	if (hapd == NULL)
		return NULL;

	hapd->new_assoc_sta_cb = hostapd_new_assoc_sta;
	hapd->iconf = conf;
	hapd->conf = bss;
	hapd->iface = hapd_iface;
	if (bss && bss->config_id)
		hapd->config_id = strdup(bss->config_id);
	else
		hapd->config_id = NULL;
	if (conf)
		hapd->driver = conf->driver;
	hapd->ctrl_sock = -1;
	dl_list_init(&hapd->ctrl_dst);
	dl_list_init(&hapd->nr_db);
	hapd->dhcp_sock = -1;
#ifdef CONFIG_IEEE80211R_AP
	dl_list_init(&hapd->l2_queue);
	dl_list_init(&hapd->l2_oui_queue);
#endif /* CONFIG_IEEE80211R_AP */
#ifdef CONFIG_SAE
	dl_list_init(&hapd->sae_commit_queue);
#endif /* CONFIG_SAE */

	return hapd;
}


static void hostapd_bss_deinit(struct hostapd_data *hapd)
{
	if (!hapd)
		return;
	wpa_printf(MSG_DEBUG, "%s: deinit bss %s", __func__,
		   hapd->conf ? hapd->conf->iface : "N/A");
	hostapd_bss_deinit_no_free(hapd);
	wpa_msg(hapd->msg_ctx, MSG_INFO, AP_EVENT_DISABLED);
#ifdef CONFIG_SQLITE
	if (hapd->rad_attr_db) {
		sqlite3_close(hapd->rad_attr_db);
		hapd->rad_attr_db = NULL;
	}
#endif /* CONFIG_SQLITE */
	hostapd_cleanup(hapd);
}


void hostapd_interface_deinit(struct hostapd_iface *iface)
{
	int j;

	wpa_printf(MSG_DEBUG, "%s(%p)", __func__, iface);
	if (iface == NULL)
		return;

	hostapd_set_state(iface, HAPD_IFACE_DISABLED);

	eloop_cancel_timeout(channel_list_update_timeout, iface, NULL);
	iface->wait_channel_update = 0;
	iface->is_no_ir = false;

#ifdef CONFIG_FST
	if (iface->fst) {
		fst_detach(iface->fst);
		iface->fst = NULL;
	}
#endif /* CONFIG_FST */

	for (j = (int) iface->num_bss - 1; j >= 0; j--) {
		if (!iface->bss)
			break;
		hostapd_bss_deinit(iface->bss[j]);
	}

#ifdef NEED_AP_MLME
	hostapd_stop_setup_timers(iface);
	eloop_cancel_timeout(ap_ht2040_timeout, iface, NULL);
#endif /* NEED_AP_MLME */
}


void hostapd_interface_free(struct hostapd_iface *iface)
{
	size_t j;
	wpa_printf(MSG_DEBUG, "%s(%p)", __func__, iface);
	for (j = 0; j < iface->num_bss; j++) {
		if (!iface->bss)
			break;
		wpa_printf(MSG_DEBUG, "%s: free hapd %p",
			   __func__, iface->bss[j]);
		os_free(iface->bss[j]);
	}
	hostapd_cleanup_iface(iface);
}


struct hostapd_iface * hostapd_alloc_iface(void)
{
	struct hostapd_iface *hapd_iface;

	hapd_iface = os_zalloc(sizeof(*hapd_iface));
	if (!hapd_iface)
		return NULL;

	dl_list_init(&hapd_iface->sta_seen);

	return hapd_iface;
}


/**
 * hostapd_init - Allocate and initialize per-interface data
 * @config_file: Path to the configuration file
 * Returns: Pointer to the allocated interface data or %NULL on failure
 *
 * This function is used to allocate main data structures for per-interface
 * data. The allocated data buffer will be freed by calling
 * hostapd_cleanup_iface().
 */
struct hostapd_iface * hostapd_init(struct hapd_interfaces *interfaces,
				    const char *config_file)
{
	struct hostapd_iface *hapd_iface = NULL;
	struct hostapd_config *conf = NULL;
	struct hostapd_data *hapd;
	size_t i;

	hapd_iface = hostapd_alloc_iface();
	if (hapd_iface == NULL)
		goto fail;

	hapd_iface->config_fname = os_strdup(config_file);
	if (hapd_iface->config_fname == NULL)
		goto fail;

	conf = interfaces->config_read_cb(hapd_iface->config_fname);
	if (conf == NULL)
		goto fail;
	hapd_iface->conf = conf;

	hapd_iface->num_bss = conf->num_bss;
	hapd_iface->bss = os_calloc(conf->num_bss,
				    sizeof(struct hostapd_data *));
	if (hapd_iface->bss == NULL)
		goto fail;

	for (i = 0; i < conf->num_bss; i++) {
		hapd = hapd_iface->bss[i] =
			hostapd_alloc_bss_data(hapd_iface, conf,
					       conf->bss[i]);
		if (hapd == NULL)
			goto fail;
		hapd->msg_ctx = hapd;
	}

	return hapd_iface;

fail:
	wpa_printf(MSG_ERROR, "Failed to set up interface with %s",
		   config_file);
	if (conf)
		hostapd_config_free(conf);
	if (hapd_iface) {
		os_free(hapd_iface->config_fname);
		os_free(hapd_iface->bss);
		wpa_printf(MSG_DEBUG, "%s: free iface %p",
			   __func__, hapd_iface);
		os_free(hapd_iface);
	}
	return NULL;
}


static int ifname_in_use(struct hapd_interfaces *interfaces, const char *ifname)
{
	size_t i, j;

	for (i = 0; i < interfaces->count; i++) {
		struct hostapd_iface *iface = interfaces->iface[i];
		for (j = 0; j < iface->num_bss; j++) {
			struct hostapd_data *hapd = iface->bss[j];
			if (os_strcmp(ifname, hapd->conf->iface) == 0)
				return 1;
		}
	}

	return 0;
}


/**
 * hostapd_interface_init_bss - Read configuration file and init BSS data
 *
 * This function is used to parse configuration file for a BSS. This BSS is
 * added to an existing interface sharing the same radio (if any) or a new
 * interface is created if this is the first interface on a radio. This
 * allocate memory for the BSS. No actual driver operations are started.
 *
 * This is similar to hostapd_interface_init(), but for a case where the
 * configuration is used to add a single BSS instead of all BSSes for a radio.
 */
struct hostapd_iface *
hostapd_interface_init_bss(struct hapd_interfaces *interfaces, const char *phy,
			   const char *config_fname, int debug)
{
	struct hostapd_iface *new_iface = NULL, *iface = NULL;
	struct hostapd_data *hapd;
	int k;
	size_t i, bss_idx;

	if (!phy || !*phy)
		return NULL;

	for (i = 0; i < interfaces->count; i++) {
		if (os_strcmp(interfaces->iface[i]->phy, phy) == 0) {
			iface = interfaces->iface[i];
			break;
		}
	}

	wpa_printf(MSG_INFO, "Configuration file: %s (phy %s)%s",
		   config_fname, phy, iface ? "" : " --> new PHY");
	if (iface) {
		struct hostapd_config *conf;
		struct hostapd_bss_config **tmp_conf;
		struct hostapd_data **tmp_bss;
		struct hostapd_bss_config *bss;
		const char *ifname;

		/* Add new BSS to existing iface */
		conf = interfaces->config_read_cb(config_fname);
		if (conf == NULL)
			return NULL;
		if (conf->num_bss > 1) {
			wpa_printf(MSG_ERROR, "Multiple BSSes specified in BSS-config");
			hostapd_config_free(conf);
			return NULL;
		}

		ifname = conf->bss[0]->iface;
		if (ifname[0] != '\0' && ifname_in_use(interfaces, ifname)) {
			wpa_printf(MSG_ERROR,
				   "Interface name %s already in use", ifname);
			hostapd_config_free(conf);
			return NULL;
		}

		tmp_conf = os_realloc_array(
			iface->conf->bss, iface->conf->num_bss + 1,
			sizeof(struct hostapd_bss_config *));
		tmp_bss = os_realloc_array(iface->bss, iface->num_bss + 1,
					   sizeof(struct hostapd_data *));
		if (tmp_bss)
			iface->bss = tmp_bss;
		if (tmp_conf) {
			iface->conf->bss = tmp_conf;
			iface->conf->last_bss = tmp_conf[0];
		}
		if (tmp_bss == NULL || tmp_conf == NULL) {
			hostapd_config_free(conf);
			return NULL;
		}
		bss = iface->conf->bss[iface->conf->num_bss] = conf->bss[0];
		iface->conf->num_bss++;

		hapd = hostapd_alloc_bss_data(iface, iface->conf, bss);
		if (hapd == NULL) {
			iface->conf->num_bss--;
			hostapd_config_free(conf);
			return NULL;
		}
		iface->conf->last_bss = bss;
		iface->bss[iface->num_bss] = hapd;
		hapd->msg_ctx = hapd;

		bss_idx = iface->num_bss++;
		conf->num_bss--;
		conf->bss[0] = NULL;
		hostapd_config_free(conf);
	} else {
		/* Add a new iface with the first BSS */
		new_iface = iface = hostapd_init(interfaces, config_fname);
		if (!iface)
			return NULL;
		os_strlcpy(iface->phy, phy, sizeof(iface->phy));
		iface->interfaces = interfaces;
		bss_idx = 0;
	}

	for (k = 0; k < debug; k++) {
		if (iface->bss[bss_idx]->conf->logger_stdout_level > 0)
			iface->bss[bss_idx]->conf->logger_stdout_level--;
	}

	if (iface->conf->bss[bss_idx]->iface[0] == '\0' &&
	    !hostapd_drv_none(iface->bss[bss_idx])) {
		wpa_printf(MSG_ERROR, "Interface name not specified in %s",
			   config_fname);
		if (new_iface)
			hostapd_interface_deinit_free(new_iface);
		return NULL;
	}

	return iface;
}


void hostapd_interface_deinit_free(struct hostapd_iface *iface)
{
	const struct wpa_driver_ops *driver;
	void *drv_priv;
	unsigned int i;

	wpa_printf(MSG_DEBUG, "%s(%p)", __func__, iface);
	if (iface == NULL)
		return;
	wpa_printf(MSG_DEBUG, "%s: num_bss=%u conf->num_bss=%u",
		   __func__, (unsigned int) iface->num_bss,
		   (unsigned int) iface->conf->num_bss);
	driver = iface->bss[0]->driver;
	drv_priv = iface->bss[0]->drv_priv;
	hostapd_ubus_free_iface(iface);
	for (i = 0; i < PWL_HS_AP_MAX_STA_CTX; i++) {
		pwl_hs_ap_remove_ofb_key(iface->bss[0],
					     &pwl_hs_ap_sta_ctxs[i],
					     iface->bss[0]->conf->iface);
		pwl_hs_ap_clear_ukey(&pwl_hs_ap_sta_ctxs[i]);
		forced_memzero(&pwl_hs_ap_sta_ctxs[i],
			       sizeof(pwl_hs_ap_sta_ctxs[i]));
	}
	pwl_hs_ap_remove_group_key(iface->bss[0],
				   iface->bss[0]->conf->iface);
		pwl_ukey_close();
	hostapd_interface_deinit(iface);
	wpa_printf(MSG_DEBUG, "%s: driver=%p drv_priv=%p -> hapd_deinit",
		   __func__, driver, drv_priv);
	if (driver && driver->hapd_deinit && drv_priv) {
		if (!iface->bss[0]->mld_first_bss)
			driver->hapd_deinit(drv_priv);
		hostapd_clear_drv_priv(iface->bss[0]);
	}
	hostapd_interface_free(iface);
}


static void hostapd_deinit_driver(const struct wpa_driver_ops *driver,
				  void *drv_priv,
				  struct hostapd_iface *hapd_iface)
{
	size_t j;

	wpa_printf(MSG_DEBUG, "%s: driver=%p drv_priv=%p -> hapd_deinit",
		   __func__, driver, drv_priv);
	if (driver && driver->hapd_deinit && drv_priv) {
		if (!hapd_iface->bss[0]->mld_first_bss)
			driver->hapd_deinit(drv_priv);
		for (j = 0; j < hapd_iface->num_bss; j++) {
			wpa_printf(MSG_DEBUG, "%s:bss[%d]->drv_priv=%p",
				   __func__, (int) j,
				   hapd_iface->bss[j]->drv_priv);
			if (hapd_iface->bss[j]->drv_priv == drv_priv) {
				hostapd_clear_drv_priv(hapd_iface->bss[j]);
				hapd_iface->extended_capa = NULL;
				hapd_iface->extended_capa_mask = NULL;
				hapd_iface->extended_capa_len = 0;
			}
		}
	}
}


int hostapd_enable_iface(struct hostapd_iface *hapd_iface)
{
	size_t j;

	if (!hapd_iface)
		return -1;

	if (hapd_iface->enable_iface_cb)
		return hapd_iface->enable_iface_cb(hapd_iface);

	if (hapd_iface->bss[0]->drv_priv != NULL) {
		wpa_printf(MSG_ERROR, "Interface %s already enabled",
			   hapd_iface->conf->bss[0]->iface);
		return -1;
	}

	wpa_printf(MSG_DEBUG, "Enable interface %s",
		   hapd_iface->conf->bss[0]->iface);

	for (j = 0; j < hapd_iface->num_bss; j++)
		hostapd_set_security_params(hapd_iface->conf->bss[j], 1);
	if (hostapd_config_check(hapd_iface->conf, 1) < 0) {
		wpa_printf(MSG_INFO, "Invalid configuration - cannot enable");
		return -1;
	}

	if (hapd_iface->interfaces == NULL ||
	    hapd_iface->interfaces->driver_init == NULL ||
	    hapd_iface->interfaces->driver_init(hapd_iface))
		return -1;

	if (hostapd_setup_interface(hapd_iface)) {
		hostapd_deinit_driver(hapd_iface->bss[0]->driver,
				      hapd_iface->bss[0]->drv_priv,
				      hapd_iface);
		return -1;
	}

	return 0;
}


int hostapd_reload_iface(struct hostapd_iface *hapd_iface)
{
	size_t j;

	wpa_printf(MSG_DEBUG, "Reload interface %s",
		   hapd_iface->conf->bss[0]->iface);
	for (j = 0; j < hapd_iface->num_bss; j++)
		hostapd_set_security_params(hapd_iface->conf->bss[j], 1);
	if (hostapd_config_check(hapd_iface->conf, 1) < 0) {
		wpa_printf(MSG_ERROR, "Updated configuration is invalid");
		return -1;
	}
	hostapd_clear_old(hapd_iface);
	for (j = 0; j < hapd_iface->num_bss; j++)
		hostapd_reload_bss(hapd_iface->bss[j]);

	return 0;
}


int hostapd_reload_bss_only(struct hostapd_data *bss)
{

	wpa_printf(MSG_DEBUG, "Reload BSS %s", bss->conf->iface);
	hostapd_set_security_params(bss->conf, 1);
	if (hostapd_config_check(bss->iconf, 1) < 0) {
		wpa_printf(MSG_ERROR, "Updated BSS configuration is invalid");
		return -1;
	}
	hostapd_clear_old_bss(bss);
	hostapd_reload_bss(bss);
	return 0;
}


int hostapd_disable_iface(struct hostapd_iface *hapd_iface)
{
	size_t j;
	const struct wpa_driver_ops *driver;
	void *drv_priv;

	if (hapd_iface == NULL)
		return -1;

	if (hapd_iface->disable_iface_cb)
		return hapd_iface->disable_iface_cb(hapd_iface);

	if (hapd_iface->bss[0]->drv_priv == NULL) {
		wpa_printf(MSG_INFO, "Interface %s already disabled",
			   hapd_iface->conf->bss[0]->iface);
		return -1;
	}

	wpa_msg(hapd_iface->bss[0]->msg_ctx, MSG_INFO, AP_EVENT_DISABLED);
	driver = hapd_iface->bss[0]->driver;
	drv_priv = hapd_iface->bss[0]->drv_priv;

	hapd_iface->driver_ap_teardown =
		!!(hapd_iface->drv_flags &
		   WPA_DRIVER_FLAGS_AP_TEARDOWN_SUPPORT);

#ifdef NEED_AP_MLME
	for (j = 0; j < hapd_iface->num_bss; j++)
		hostapd_cleanup_cs_params(hapd_iface->bss[j]);
#endif /* NEED_AP_MLME */

	/* same as hostapd_interface_deinit without deinitializing ctrl-iface */
	for (j = 0; j < hapd_iface->num_bss; j++) {
		struct hostapd_data *hapd = hapd_iface->bss[j];
		hostapd_bss_deinit_no_free(hapd);
		hostapd_free_hapd_data(hapd);
	}

	hostapd_deinit_driver(driver, drv_priv, hapd_iface);

	/* From hostapd_cleanup_iface: These were initialized in
	 * hostapd_setup_interface and hostapd_setup_interface_complete
	 */
	hostapd_cleanup_iface_partial(hapd_iface);

	wpa_printf(MSG_DEBUG, "Interface %s disabled",
		   hapd_iface->bss[0]->conf->iface);
	hostapd_set_state(hapd_iface, HAPD_IFACE_DISABLED);
	return 0;
}


static struct hostapd_iface *
hostapd_iface_alloc(struct hapd_interfaces *interfaces)
{
	struct hostapd_iface **iface, *hapd_iface;

	iface = os_realloc_array(interfaces->iface, interfaces->count + 1,
				 sizeof(struct hostapd_iface *));
	if (iface == NULL)
		return NULL;
	interfaces->iface = iface;
	hapd_iface = interfaces->iface[interfaces->count] =
		hostapd_alloc_iface();
	if (hapd_iface == NULL) {
		wpa_printf(MSG_ERROR, "%s: Failed to allocate memory for "
			   "the interface", __func__);
		return NULL;
	}
	interfaces->count++;
	hapd_iface->interfaces = interfaces;

	return hapd_iface;
}


static struct hostapd_config *
hostapd_config_alloc(struct hapd_interfaces *interfaces, const char *ifname,
		     const char *ctrl_iface, const char *driver)
{
	struct hostapd_bss_config *bss;
	struct hostapd_config *conf;

	/* Allocates memory for bss and conf */
	conf = hostapd_config_defaults();
	if (conf == NULL) {
		 wpa_printf(MSG_ERROR, "%s: Failed to allocate memory for "
				"configuration", __func__);
		 return NULL;
	}

	if (driver) {
		int j;

		for (j = 0; wpa_drivers[j]; j++) {
			if (os_strcmp(driver, wpa_drivers[j]->name) == 0) {
				conf->driver = wpa_drivers[j];
				goto skip;
			}
		}

		wpa_printf(MSG_ERROR,
			   "Invalid/unknown driver '%s' - registering the default driver",
			   driver);
	}

	conf->driver = wpa_drivers[0];
	if (conf->driver == NULL) {
		wpa_printf(MSG_ERROR, "No driver wrappers registered!");
		hostapd_config_free(conf);
		return NULL;
	}

skip:
	bss = conf->last_bss = conf->bss[0];

	os_strlcpy(bss->iface, ifname, sizeof(bss->iface));
	bss->ctrl_interface = os_strdup(ctrl_iface);
	if (bss->ctrl_interface == NULL) {
		hostapd_config_free(conf);
		return NULL;
	}

	/* Reading configuration file skipped, will be done in SET!
	 * From reading the configuration till the end has to be done in
	 * SET
	 */
	return conf;
}


static int hostapd_data_alloc(struct hostapd_iface *hapd_iface,
			      struct hostapd_config *conf)
{
	size_t i;
	struct hostapd_data *hapd;

	hapd_iface->bss = os_calloc(conf->num_bss,
				    sizeof(struct hostapd_data *));
	if (hapd_iface->bss == NULL)
		return -1;

	for (i = 0; i < conf->num_bss; i++) {
		hapd = hapd_iface->bss[i] =
			hostapd_alloc_bss_data(hapd_iface, conf, conf->bss[i]);
		if (hapd == NULL) {
			while (i > 0) {
				i--;
				os_free(hapd_iface->bss[i]);
				hapd_iface->bss[i] = NULL;
			}
			os_free(hapd_iface->bss);
			hapd_iface->bss = NULL;
			return -1;
		}
		hapd->msg_ctx = hapd;
	}

	hapd_iface->conf = conf;
	hapd_iface->num_bss = conf->num_bss;

	return 0;
}


int hostapd_add_iface(struct hapd_interfaces *interfaces, char *buf)
{
	struct hostapd_config *conf = NULL;
	struct hostapd_iface *hapd_iface = NULL, *new_iface = NULL;
	struct hostapd_data *hapd;
	char *ptr;
	size_t i, j;
	const char *conf_file = NULL, *phy_name = NULL;

	if (os_strncmp(buf, "bss_config=", 11) == 0) {
		char *pos;
		phy_name = buf + 11;
		pos = os_strchr(phy_name, ':');
		if (!pos)
			return -1;
		*pos++ = '\0';
		conf_file = pos;
		if (!os_strlen(conf_file))
			return -1;

		hapd_iface = hostapd_interface_init_bss(interfaces, phy_name,
							conf_file, 0);
		if (!hapd_iface)
			return -1;
		for (j = 0; j < interfaces->count; j++) {
			if (interfaces->iface[j] == hapd_iface)
				break;
		}
		if (j == interfaces->count) {
			struct hostapd_iface **tmp;
			tmp = os_realloc_array(interfaces->iface,
					       interfaces->count + 1,
					       sizeof(struct hostapd_iface *));
			if (!tmp) {
				hostapd_interface_deinit_free(hapd_iface);
				return -1;
			}
			interfaces->iface = tmp;
			interfaces->iface[interfaces->count++] = hapd_iface;
			new_iface = hapd_iface;
		}

		if (new_iface) {
			if (interfaces->driver_init(hapd_iface))
				goto fail;

			if (hostapd_setup_interface(hapd_iface)) {
				hostapd_deinit_driver(
					hapd_iface->bss[0]->driver,
					hapd_iface->bss[0]->drv_priv,
					hapd_iface);
				goto fail;
			}
		} else {
			/* Assign new BSS with bss[0]'s driver info */
			hapd = hapd_iface->bss[hapd_iface->num_bss - 1];
			hapd->driver = hapd_iface->bss[0]->driver;
			hapd->drv_priv = hapd_iface->bss[0]->drv_priv;
			os_memcpy(hapd->own_addr, hapd_iface->bss[0]->own_addr,
				  ETH_ALEN);

			if (start_ctrl_iface_bss(hapd) < 0 ||
			    (hapd_iface->state == HAPD_IFACE_ENABLED &&
			     hostapd_setup_bss(hapd, -1, true))) {
				hostapd_cleanup(hapd);
				hapd_iface->bss[hapd_iface->num_bss - 1] = NULL;
				hapd_iface->conf->num_bss--;
				hapd_iface->num_bss--;
				wpa_printf(MSG_DEBUG, "%s: free hapd %p %s",
					   __func__, hapd, hapd->conf->iface);
				hostapd_config_free_bss(hapd->conf);
				hapd->conf = NULL;
				os_free(hapd);
				return -1;
			}
		}
		hostapd_owe_update_trans(hapd_iface);
		return 0;
	}

	ptr = os_strchr(buf, ' ');
	if (ptr == NULL)
		return -1;
	*ptr++ = '\0';

	if (os_strncmp(ptr, "config=", 7) == 0)
		conf_file = ptr + 7;

	for (i = 0; i < interfaces->count; i++) {
		bool mld_ap = false;

#ifdef CONFIG_IEEE80211BE
		mld_ap = interfaces->iface[i]->conf->bss[0]->mld_ap;
#endif /* CONFIG_IEEE80211BE */

		if (!os_strcmp(interfaces->iface[i]->conf->bss[0]->iface,
			       buf) && !mld_ap) {
			wpa_printf(MSG_INFO, "Cannot add interface - it "
				   "already exists");
			return -1;
		}
	}

	hapd_iface = hostapd_iface_alloc(interfaces);
	if (hapd_iface == NULL) {
		wpa_printf(MSG_ERROR, "%s: Failed to allocate memory "
			   "for interface", __func__);
		goto fail;
	}
	new_iface = hapd_iface;

	if (conf_file && interfaces->config_read_cb) {
		conf = interfaces->config_read_cb(conf_file);
		if (conf && conf->bss)
			os_strlcpy(conf->bss[0]->iface, buf,
				   sizeof(conf->bss[0]->iface));
	} else {
		char *driver = os_strchr(ptr, ' ');

		if (driver)
			*driver++ = '\0';
		conf = hostapd_config_alloc(interfaces, buf, ptr, driver);
	}

	if (conf == NULL || conf->bss == NULL) {
		wpa_printf(MSG_ERROR, "%s: Failed to allocate memory "
			   "for configuration", __func__);
		goto fail;
	}

	if (hostapd_data_alloc(hapd_iface, conf) < 0) {
		wpa_printf(MSG_ERROR, "%s: Failed to allocate memory "
			   "for hostapd", __func__);
		goto fail;
	}
	conf = NULL;

	if (start_ctrl_iface(hapd_iface) < 0)
		goto fail;

	wpa_printf(MSG_INFO, "Add interface '%s'",
		   hapd_iface->conf->bss[0]->iface);

	return 0;

fail:
	if (conf)
		hostapd_config_free(conf);
	if (hapd_iface) {
		if (hapd_iface->bss) {
			for (i = 0; i < hapd_iface->num_bss; i++) {
				hapd = hapd_iface->bss[i];
				if (!hapd)
					continue;
				if (hapd_iface->interfaces &&
				    hapd_iface->interfaces->ctrl_iface_deinit)
					hapd_iface->interfaces->
						ctrl_iface_deinit(hapd);
				wpa_printf(MSG_DEBUG, "%s: free hapd %p (%s)",
					   __func__, hapd_iface->bss[i],
					   hapd->conf->iface);
				hostapd_cleanup(hapd);
				os_free(hapd);
				hapd_iface->bss[i] = NULL;
			}
			os_free(hapd_iface->bss);
			hapd_iface->bss = NULL;
		}
		if (new_iface) {
			interfaces->count--;
			interfaces->iface[interfaces->count] = NULL;
		}
		hostapd_cleanup_iface(hapd_iface);
	}
	return -1;
}


static int hostapd_remove_bss(struct hostapd_iface *iface, unsigned int idx)
{
	size_t i;

	wpa_printf(MSG_INFO, "Remove BSS '%s'", iface->conf->bss[idx]->iface);

	/* Remove hostapd_data only if it has already been initialized */
	if (idx < iface->num_bss) {
		struct hostapd_data *hapd = iface->bss[idx];

		hostapd_bss_deinit(hapd);
		wpa_printf(MSG_DEBUG, "%s: free hapd %p (%s)",
			   __func__, hapd, hapd->conf->iface);
		hostapd_config_free_bss(hapd->conf);
		hapd->conf = NULL;
		os_free(hapd);

		iface->num_bss--;

		for (i = idx; i < iface->num_bss; i++)
			iface->bss[i] = iface->bss[i + 1];
	} else {
		hostapd_config_free_bss(iface->conf->bss[idx]);
		iface->conf->bss[idx] = NULL;
	}

	iface->conf->num_bss--;
	for (i = idx; i < iface->conf->num_bss; i++)
		iface->conf->bss[i] = iface->conf->bss[i + 1];

	return 0;
}


int hostapd_remove_iface(struct hapd_interfaces *interfaces, char *buf)
{
	struct hostapd_iface *hapd_iface;
	size_t i, j, k = 0;

	for (i = 0; i < interfaces->count; i++) {
		hapd_iface = interfaces->iface[i];
		if (hapd_iface == NULL)
			return -1;
		if (!os_strcmp(hapd_iface->conf->bss[0]->iface, buf)) {
			wpa_printf(MSG_INFO, "Remove interface '%s'", buf);
			hapd_iface->driver_ap_teardown =
				!!(hapd_iface->drv_flags &
				   WPA_DRIVER_FLAGS_AP_TEARDOWN_SUPPORT);

			hostapd_interface_deinit_free(hapd_iface);
			k = i;
			while (k < (interfaces->count - 1)) {
				interfaces->iface[k] =
					interfaces->iface[k + 1];
				k++;
			}
			interfaces->count--;
			return 0;
		}

		for (j = 0; j < hapd_iface->conf->num_bss; j++) {
			if (!os_strcmp(hapd_iface->conf->bss[j]->iface, buf)) {
				hapd_iface->driver_ap_teardown =
					!(hapd_iface->drv_flags &
					  WPA_DRIVER_FLAGS_AP_TEARDOWN_SUPPORT);
				return hostapd_remove_bss(hapd_iface, j);
			}
		}
	}
	return -1;
}


/**
 * hostapd_new_assoc_sta - Notify that a new station associated with the AP
 * @hapd: Pointer to BSS data
 * @sta: Pointer to the associated STA data
 * @reassoc: 1 to indicate this was a re-association; 0 = first association
 *
 * This function will be called whenever a station associates with the AP. It
 * can be called from ieee802_11.c for drivers that export MLME to hostapd and
 * from drv_callbacks.c based on driver events for drivers that take care of
 * management frames (IEEE 802.11 authentication and association) internally.
 */
void hostapd_new_assoc_sta(struct hostapd_data *hapd, struct sta_info *sta,
			   int reassoc)
{
	if (hapd->tkip_countermeasures) {
		hostapd_drv_sta_deauth(hapd, sta->addr,
				       WLAN_REASON_MICHAEL_MIC_FAILURE);
		return;
	}

#ifdef CONFIG_IEEE80211BE
	if (hapd->conf->mld_ap && sta->mld_info.mld_sta &&
	    sta->mld_assoc_link_id != hapd->mld_link_id)
		return;
#endif /* CONFIG_IEEE80211BE */

	ap_sta_clear_disconnect_timeouts(hapd, sta);
	sta->post_csa_sa_query = 0;

#ifdef CONFIG_P2P
	if (sta->p2p_ie == NULL && !sta->no_p2p_set) {
		sta->no_p2p_set = 1;
		hapd->num_sta_no_p2p++;
		if (hapd->num_sta_no_p2p == 1)
			hostapd_p2p_non_p2p_sta_connected(hapd);
	}
#endif /* CONFIG_P2P */

	airtime_policy_new_sta(hapd, sta);

	/* Start accounting here, if IEEE 802.1X and WPA are not used.
	 * IEEE 802.1X/WPA code will start accounting after the station has
	 * been authorized. */
	if (!hapd->conf->ieee802_1x && !hapd->conf->wpa && !hapd->conf->osen) {
#ifdef CONFIG_MY_KEY_MGMT
		ap_sta_set_authorized(hapd, sta, 0);
		hostapd_set_authorized(hapd, sta, 0);
		wpa_printf(MSG_INFO,
			   "PWL_STAGE4_PORT_GATE[%s]: AP blocked STA " MACSTR
			   " after association pending MSG3/key install",
			   hapd->conf->iface, MAC2STR(sta->addr));
#else
		ap_sta_set_authorized(hapd, sta, 1);
		os_get_reltime(&sta->connected_time);
		accounting_sta_start(hapd, sta);
#endif
	}

	/* Start IEEE 802.1X authentication process for new stations */
	ieee802_1x_new_station(hapd, sta);
	if (reassoc) {
		if (sta->auth_alg != WLAN_AUTH_FT &&
		    sta->auth_alg != WLAN_AUTH_FILS_SK &&
		    sta->auth_alg != WLAN_AUTH_FILS_SK_PFS &&
		    sta->auth_alg != WLAN_AUTH_FILS_PK &&
		    !(sta->flags & (WLAN_STA_WPS | WLAN_STA_MAYBE_WPS)))
			wpa_auth_sm_event(sta->wpa_sm, WPA_REAUTH);
	} else
		wpa_auth_sta_associated(hapd->wpa_auth, sta->wpa_sm);

	if (hapd->iface->drv_flags & WPA_DRIVER_FLAGS_WIRED) {
		if (eloop_cancel_timeout(ap_handle_timer, hapd, sta) > 0) {
			wpa_printf(MSG_DEBUG,
				   "%s: %s: canceled wired ap_handle_timer timeout for "
				   MACSTR,
				   hapd->conf->iface, __func__,
				   MAC2STR(sta->addr));
		}
	} else if (!(hapd->iface->drv_flags &
		     WPA_DRIVER_FLAGS_INACTIVITY_TIMER)) {
		wpa_printf(MSG_DEBUG,
			   "%s: %s: reschedule ap_handle_timer timeout for "
			   MACSTR " (%d seconds - ap_max_inactivity)",
			   hapd->conf->iface, __func__, MAC2STR(sta->addr),
			   hapd->conf->ap_max_inactivity);
		eloop_cancel_timeout(ap_handle_timer, hapd, sta);
		eloop_register_timeout(hapd->conf->ap_max_inactivity, 0,
				       ap_handle_timer, hapd, sta);
	}

#ifdef CONFIG_MACSEC
	if (hapd->conf->wpa_key_mgmt == WPA_KEY_MGMT_NONE &&
	    hapd->conf->mka_psk_set)
		ieee802_1x_create_preshared_mka_hapd(hapd, sta);
	else
		ieee802_1x_alloc_kay_sm_hapd(hapd, sta);
#endif /* CONFIG_MACSEC */
}


const char * hostapd_state_text(enum hostapd_iface_state s)
{
	switch (s) {
	case HAPD_IFACE_UNINITIALIZED:
		return "UNINITIALIZED";
	case HAPD_IFACE_DISABLED:
		return "DISABLED";
	case HAPD_IFACE_COUNTRY_UPDATE:
		return "COUNTRY_UPDATE";
	case HAPD_IFACE_ACS:
		return "ACS";
	case HAPD_IFACE_HT_SCAN:
		return "HT_SCAN";
	case HAPD_IFACE_DFS:
		return "DFS";
	case HAPD_IFACE_ENABLED:
		return "ENABLED";
	case HAPD_IFACE_NO_IR:
		return "NO_IR";
	}

	return "UNKNOWN";
}


void hostapd_set_state(struct hostapd_iface *iface, enum hostapd_iface_state s)
{
	wpa_printf(MSG_INFO, "%s: interface state %s->%s",
		   iface->conf ? iface->conf->bss[0]->iface : "N/A",
		   hostapd_state_text(iface->state), hostapd_state_text(s));
	iface->state = s;
}


int hostapd_csa_in_progress(struct hostapd_iface *iface)
{
	unsigned int i;

	for (i = 0; i < iface->num_bss; i++)
		if (iface->bss[i]->csa_in_progress)
			return 1;
	return 0;
}


#ifdef NEED_AP_MLME

static void free_beacon_data(struct beacon_data *beacon)
{
	os_free(beacon->head);
	beacon->head = NULL;
	os_free(beacon->tail);
	beacon->tail = NULL;
	os_free(beacon->probe_resp);
	beacon->probe_resp = NULL;
	os_free(beacon->beacon_ies);
	beacon->beacon_ies = NULL;
	os_free(beacon->proberesp_ies);
	beacon->proberesp_ies = NULL;
	os_free(beacon->assocresp_ies);
	beacon->assocresp_ies = NULL;
}


static int hostapd_build_beacon_data(struct hostapd_data *hapd,
				     struct beacon_data *beacon)
{
	struct wpabuf *beacon_extra, *proberesp_extra, *assocresp_extra;
	struct wpa_driver_ap_params params;
	int ret;

	os_memset(beacon, 0, sizeof(*beacon));
	ret = ieee802_11_build_ap_params(hapd, &params);
	if (ret < 0)
		return ret;

	ret = hostapd_build_ap_extra_ies(hapd, &beacon_extra,
					 &proberesp_extra,
					 &assocresp_extra);
	if (ret)
		goto free_ap_params;

	ret = -1;
	beacon->head = os_memdup(params.head, params.head_len);
	if (!beacon->head)
		goto free_ap_extra_ies;

	beacon->head_len = params.head_len;

	beacon->tail = os_memdup(params.tail, params.tail_len);
	if (!beacon->tail)
		goto free_beacon;

	beacon->tail_len = params.tail_len;

	if (params.proberesp != NULL) {
		beacon->probe_resp = os_memdup(params.proberesp,
					       params.proberesp_len);
		if (!beacon->probe_resp)
			goto free_beacon;

		beacon->probe_resp_len = params.proberesp_len;
	}

	/* copy the extra ies */
	if (beacon_extra) {
		beacon->beacon_ies = os_memdup(beacon_extra->buf,
					       wpabuf_len(beacon_extra));
		if (!beacon->beacon_ies)
			goto free_beacon;

		beacon->beacon_ies_len = wpabuf_len(beacon_extra);
	}

	if (proberesp_extra) {
		beacon->proberesp_ies = os_memdup(proberesp_extra->buf,
						  wpabuf_len(proberesp_extra));
		if (!beacon->proberesp_ies)
			goto free_beacon;

		beacon->proberesp_ies_len = wpabuf_len(proberesp_extra);
	}

	if (assocresp_extra) {
		beacon->assocresp_ies = os_memdup(assocresp_extra->buf,
						  wpabuf_len(assocresp_extra));
		if (!beacon->assocresp_ies)
			goto free_beacon;

		beacon->assocresp_ies_len = wpabuf_len(assocresp_extra);
	}

	ret = 0;
free_beacon:
	/* if the function fails, the caller should not free beacon data */
	if (ret)
		free_beacon_data(beacon);

free_ap_extra_ies:
	hostapd_free_ap_extra_ies(hapd, beacon_extra, proberesp_extra,
				  assocresp_extra);
free_ap_params:
	ieee802_11_free_ap_params(&params);
	return ret;
}


/*
 * TODO: This flow currently supports only changing channel and width within
 * the same hw_mode. Any other changes to MAC parameters or provided settings
 * are not supported.
 */
static int hostapd_change_config_freq(struct hostapd_data *hapd,
				      struct hostapd_config *conf,
				      struct hostapd_freq_params *params,
				      struct hostapd_freq_params *old_params)
{
	int channel;
	u8 seg0 = 0, seg1 = 0;
	struct hostapd_hw_modes *mode;

	if (!params->channel) {
		/* check if the new channel is supported by hw */
		params->channel = hostapd_hw_get_channel(hapd, params->freq);
	}

	channel = params->channel;
	if (!channel)
		return -1;

	hostapd_determine_mode(hapd->iface);
	mode = hapd->iface->current_mode;

	/* if a pointer to old_params is provided we save previous state */
	if (old_params &&
	    hostapd_set_freq_params(old_params, conf->hw_mode,
				    hostapd_hw_get_freq(hapd, conf->channel),
				    conf->channel, conf->enable_edmg,
				    conf->edmg_channel, conf->ieee80211n,
				    conf->ieee80211ac, conf->ieee80211ax,
				    conf->ieee80211be, conf->secondary_channel,
				    hostapd_get_oper_chwidth(conf),
				    hostapd_get_oper_centr_freq_seg0_idx(conf),
				    hostapd_get_oper_centr_freq_seg1_idx(conf),
				    conf->vht_capab,
				    mode ? &mode->he_capab[IEEE80211_MODE_AP] :
				    NULL,
				    mode ? &mode->eht_capab[IEEE80211_MODE_AP] :
				    NULL))
		return -1;

	switch (params->bandwidth) {
	case 0:
	case 20:
		conf->ht_capab &= ~HT_CAP_INFO_SUPP_CHANNEL_WIDTH_SET;
		break;
	case 40:
	case 80:
	case 160:
	case 320:
		conf->ht_capab |= HT_CAP_INFO_SUPP_CHANNEL_WIDTH_SET;
		break;
	default:
		return -1;
	}

	switch (params->bandwidth) {
	case 0:
	case 20:
	case 40:
		hostapd_set_oper_chwidth(conf, CONF_OPER_CHWIDTH_USE_HT);
		break;
	case 80:
		if (params->center_freq2)
			hostapd_set_oper_chwidth(conf,
						 CONF_OPER_CHWIDTH_80P80MHZ);
		else
			hostapd_set_oper_chwidth(conf,
						 CONF_OPER_CHWIDTH_80MHZ);
		break;
	case 160:
		hostapd_set_oper_chwidth(conf, CONF_OPER_CHWIDTH_160MHZ);
		break;
	case 320:
		hostapd_set_oper_chwidth(conf, CONF_OPER_CHWIDTH_320MHZ);
		break;
	default:
		return -1;
	}

	conf->channel = channel;
	conf->ieee80211n = params->ht_enabled;
	conf->ieee80211ac = params->vht_enabled;
	conf->secondary_channel = params->sec_channel_offset;
	ieee80211_freq_to_chan(params->center_freq1,
			       &seg0);
	ieee80211_freq_to_chan(params->center_freq2,
			       &seg1);
	hostapd_set_oper_centr_freq_seg0_idx(conf, seg0);
	hostapd_set_oper_centr_freq_seg1_idx(conf, seg1);

	/* TODO: maybe call here hostapd_config_check here? */

	return 0;
}


static int hostapd_fill_csa_settings(struct hostapd_data *hapd,
				     struct csa_settings *settings)
{
	struct hostapd_iface *iface = hapd->iface;
	struct hostapd_freq_params old_freq;
	int ret;
#ifdef CONFIG_IEEE80211BE
	u16 old_punct_bitmap;
#endif /* CONFIG_IEEE80211BE */
	u8 chan, bandwidth;

	os_memset(&old_freq, 0, sizeof(old_freq));
	if (!iface || !iface->freq || hapd->csa_in_progress)
		return -1;

	switch (settings->freq_params.bandwidth) {
	case 80:
		if (settings->freq_params.center_freq2)
			bandwidth = CONF_OPER_CHWIDTH_80P80MHZ;
		else
			bandwidth = CONF_OPER_CHWIDTH_80MHZ;
		break;
	case 160:
		bandwidth = CONF_OPER_CHWIDTH_160MHZ;
		break;
	case 320:
		bandwidth = CONF_OPER_CHWIDTH_320MHZ;
		break;
	default:
		bandwidth = CONF_OPER_CHWIDTH_USE_HT;
		break;
	}

	if (ieee80211_freq_to_channel_ext(
		    settings->freq_params.freq,
		    settings->freq_params.sec_channel_offset,
		    bandwidth,
		    &hapd->iface->cs_oper_class,
		    &chan) == NUM_HOSTAPD_MODES) {
		wpa_printf(MSG_DEBUG,
			   "invalid frequency for channel switch (freq=%d, sec_channel_offset=%d, vht_enabled=%d, he_enabled=%d, eht_enabled=%d)",
			   settings->freq_params.freq,
			   settings->freq_params.sec_channel_offset,
			   settings->freq_params.vht_enabled,
			   settings->freq_params.he_enabled,
			   settings->freq_params.eht_enabled);
		return -1;
	}

	settings->freq_params.channel = chan;

	ret = hostapd_change_config_freq(iface->bss[0], iface->conf,
					 &settings->freq_params,
					 &old_freq);
	if (ret)
		return ret;

#ifdef CONFIG_IEEE80211BE
	old_punct_bitmap = iface->conf->punct_bitmap;
	iface->conf->punct_bitmap = settings->punct_bitmap;
#endif /* CONFIG_IEEE80211BE */
	ret = hostapd_build_beacon_data(hapd, &settings->beacon_after);

	/* change back the configuration */
#ifdef CONFIG_IEEE80211BE
	iface->conf->punct_bitmap = old_punct_bitmap;
#endif /* CONFIG_IEEE80211BE */
	hostapd_change_config_freq(iface->bss[0], iface->conf,
				   &old_freq, NULL);

	if (ret)
		return ret;

	/* set channel switch parameters for csa ie */
	hapd->cs_freq_params = settings->freq_params;
	hapd->cs_count = settings->cs_count;
	hapd->cs_block_tx = settings->block_tx;

	ret = hostapd_build_beacon_data(hapd, &settings->beacon_csa);
	if (ret) {
		free_beacon_data(&settings->beacon_after);
		return ret;
	}

	settings->counter_offset_beacon[0] = hapd->cs_c_off_beacon;
	settings->counter_offset_presp[0] = hapd->cs_c_off_proberesp;
	settings->counter_offset_beacon[1] = hapd->cs_c_off_ecsa_beacon;
	settings->counter_offset_presp[1] = hapd->cs_c_off_ecsa_proberesp;

	return 0;
}


void hostapd_cleanup_cs_params(struct hostapd_data *hapd)
{
	os_memset(&hapd->cs_freq_params, 0, sizeof(hapd->cs_freq_params));
	hapd->cs_count = 0;
	hapd->cs_block_tx = 0;
	hapd->cs_c_off_beacon = 0;
	hapd->cs_c_off_proberesp = 0;
	hapd->csa_in_progress = 0;
	hapd->cs_c_off_ecsa_beacon = 0;
	hapd->cs_c_off_ecsa_proberesp = 0;
}


void hostapd_chan_switch_config(struct hostapd_data *hapd,
				struct hostapd_freq_params *freq_params)
{
	if (freq_params->eht_enabled)
		hapd->iconf->ch_switch_eht_config |= CH_SWITCH_EHT_ENABLED;
	else
		hapd->iconf->ch_switch_eht_config |= CH_SWITCH_EHT_DISABLED;

	if (freq_params->he_enabled)
		hapd->iconf->ch_switch_he_config |= CH_SWITCH_HE_ENABLED;
	else
		hapd->iconf->ch_switch_he_config |= CH_SWITCH_HE_DISABLED;

	if (freq_params->vht_enabled)
		hapd->iconf->ch_switch_vht_config |= CH_SWITCH_VHT_ENABLED;
	else
		hapd->iconf->ch_switch_vht_config |= CH_SWITCH_VHT_DISABLED;

	hostapd_logger(hapd, NULL, HOSTAPD_MODULE_IEEE80211,
		       HOSTAPD_LEVEL_INFO,
		       "CHAN_SWITCH EHT config 0x%x HE config 0x%x VHT config 0x%x",
		       hapd->iconf->ch_switch_eht_config,
		       hapd->iconf->ch_switch_he_config,
		       hapd->iconf->ch_switch_vht_config);
}


int hostapd_switch_channel(struct hostapd_data *hapd,
			   struct csa_settings *settings)
{
	int ret;

	if (!(hapd->iface->drv_flags & WPA_DRIVER_FLAGS_AP_CSA)) {
		wpa_printf(MSG_INFO, "CSA is not supported");
		return -1;
	}

	ret = hostapd_fill_csa_settings(hapd, settings);
	if (ret)
		return ret;

	ret = hostapd_drv_switch_channel(hapd, settings);
	free_beacon_data(&settings->beacon_csa);
	free_beacon_data(&settings->beacon_after);

	if (ret) {
		/* if we failed, clean cs parameters */
		hostapd_cleanup_cs_params(hapd);
		return ret;
	}

	hapd->csa_in_progress = 1;
	return 0;
}


void
hostapd_switch_channel_fallback(struct hostapd_iface *iface,
				const struct hostapd_freq_params *freq_params)
{
	int seg0_idx = 0, seg1_idx = 0;
	enum oper_chan_width bw = CONF_OPER_CHWIDTH_USE_HT;

	wpa_printf(MSG_DEBUG, "Restarting all CSA-related BSSes");

	if (freq_params->center_freq1)
		seg0_idx = 36 + (freq_params->center_freq1 - 5180) / 5;
	if (freq_params->center_freq2)
		seg1_idx = 36 + (freq_params->center_freq2 - 5180) / 5;

	switch (freq_params->bandwidth) {
	case 0:
	case 20:
	case 40:
		bw = CONF_OPER_CHWIDTH_USE_HT;
		break;
	case 80:
		if (freq_params->center_freq2)
			bw = CONF_OPER_CHWIDTH_80P80MHZ;
		else
			bw = CONF_OPER_CHWIDTH_80MHZ;
		break;
	case 160:
		bw = CONF_OPER_CHWIDTH_160MHZ;
		break;
	case 320:
		bw = CONF_OPER_CHWIDTH_320MHZ;
		break;
	default:
		wpa_printf(MSG_WARNING, "Unknown CSA bandwidth: %d",
			   freq_params->bandwidth);
		break;
	}

	iface->freq = freq_params->freq;
	iface->conf->channel = freq_params->channel;
	iface->conf->secondary_channel = freq_params->sec_channel_offset;
	hostapd_set_oper_centr_freq_seg0_idx(iface->conf, seg0_idx);
	hostapd_set_oper_centr_freq_seg1_idx(iface->conf, seg1_idx);
	hostapd_set_oper_chwidth(iface->conf, bw);
	iface->conf->ieee80211n = freq_params->ht_enabled;
	iface->conf->ieee80211ac = freq_params->vht_enabled;
	iface->conf->ieee80211ax = freq_params->he_enabled;
	iface->conf->ieee80211be = freq_params->eht_enabled;

	/*
	 * cs_params must not be cleared earlier because the freq_params
	 * argument may actually point to one of these.
	 * These params will be cleared during interface disable below.
	 */
	hostapd_disable_iface(iface);
	hostapd_enable_iface(iface);
}


#ifdef CONFIG_IEEE80211AX

void hostapd_cleanup_cca_params(struct hostapd_data *hapd)
{
	hapd->cca_count = 0;
	hapd->cca_color = 0;
	hapd->cca_c_off_beacon = 0;
	hapd->cca_c_off_proberesp = 0;
	hapd->cca_in_progress = false;
}


static int hostapd_fill_cca_settings(struct hostapd_data *hapd,
				     struct cca_settings *settings)
{
	struct hostapd_iface *iface = hapd->iface;
	u8 old_color;
	int ret;

	if (!iface || iface->conf->he_op.he_bss_color_disabled)
		return -1;

	old_color = iface->conf->he_op.he_bss_color;
	iface->conf->he_op.he_bss_color = hapd->cca_color;
	ret = hostapd_build_beacon_data(hapd, &settings->beacon_after);
	if (ret)
		return ret;

	iface->conf->he_op.he_bss_color = old_color;

	settings->cca_count = hapd->cca_count;
	settings->cca_color = hapd->cca_color,
	hapd->cca_in_progress = true;

	ret = hostapd_build_beacon_data(hapd, &settings->beacon_cca);
	if (ret) {
		free_beacon_data(&settings->beacon_after);
		return ret;
	}

	settings->counter_offset_beacon = hapd->cca_c_off_beacon;
	settings->counter_offset_presp = hapd->cca_c_off_proberesp;

	return 0;
}


static void hostapd_switch_color_timeout_handler(void *eloop_data,
						 void *user_ctx)
{
	struct hostapd_data *hapd = (struct hostapd_data *) eloop_data;
	os_time_t delta_t;
	unsigned int b;
	int i, r;

	 /* CCA can be triggered once the handler constantly receives
	  * color collision events to for at least
	  * DOT11BSS_COLOR_COLLISION_AP_PERIOD (50 s by default). */
	delta_t = hapd->last_color_collision.sec -
		hapd->first_color_collision.sec;
	if (delta_t < DOT11BSS_COLOR_COLLISION_AP_PERIOD)
		return;

	r = os_random() % HE_OPERATION_BSS_COLOR_MAX;
	for (i = 0; i < HE_OPERATION_BSS_COLOR_MAX; i++) {
		if (r && !(hapd->color_collision_bitmap & (1ULL << r)))
			break;

		r = (r + 1) % HE_OPERATION_BSS_COLOR_MAX;
	}

	if (i == HE_OPERATION_BSS_COLOR_MAX) {
		/* There are no free colors so turn BSS coloring off */
		wpa_printf(MSG_INFO,
			   "No free colors left, turning off BSS coloring");
		hapd->iface->conf->he_op.he_bss_color_disabled = 1;
		hapd->iface->conf->he_op.he_bss_color = os_random() % 63 + 1;
		for (b = 0; b < hapd->iface->num_bss; b++)
			ieee802_11_set_beacon(hapd->iface->bss[b]);
		return;
	}

	for (b = 0; b < hapd->iface->num_bss; b++) {
		struct hostapd_data *bss = hapd->iface->bss[b];
		struct cca_settings settings;
		int ret;

		hostapd_cleanup_cca_params(bss);
		bss->cca_color = r;
		bss->cca_count = 10;

		if (hostapd_fill_cca_settings(bss, &settings)) {
			hostapd_cleanup_cca_params(bss);
			continue;
		}

		ret = hostapd_drv_switch_color(bss, &settings);
		if (ret)
			hostapd_cleanup_cca_params(bss);

		free_beacon_data(&settings.beacon_cca);
		free_beacon_data(&settings.beacon_after);
	}
}


void hostapd_switch_color(struct hostapd_data *hapd, u64 bitmap)
{
	struct os_reltime now;

	if (hapd->cca_in_progress)
		return;

	if (os_get_reltime(&now))
		return;

	hapd->color_collision_bitmap = bitmap;
	hapd->last_color_collision = now;

	if (eloop_is_timeout_registered(hostapd_switch_color_timeout_handler,
					hapd, NULL))
		return;

	hapd->first_color_collision = now;
	/* 10 s window as margin for persistent color collision reporting */
	eloop_register_timeout(DOT11BSS_COLOR_COLLISION_AP_PERIOD + 10, 0,
			       hostapd_switch_color_timeout_handler,
			       hapd, NULL);
}

#endif /* CONFIG_IEEE80211AX */

#endif /* NEED_AP_MLME */


struct hostapd_data * hostapd_get_iface(struct hapd_interfaces *interfaces,
					const char *ifname)
{
	size_t i, j;

	for (i = 0; i < interfaces->count; i++) {
		struct hostapd_iface *iface = interfaces->iface[i];

		for (j = 0; j < iface->num_bss; j++) {
			struct hostapd_data *hapd = iface->bss[j];

			if (os_strcmp(ifname, hapd->conf->iface) == 0)
				return hapd;
		}
	}

	return NULL;
}


void hostapd_periodic_iface(struct hostapd_iface *iface)
{
	size_t i;

	ap_list_timer(iface);

	for (i = 0; i < iface->num_bss; i++) {
		struct hostapd_data *hapd = iface->bss[i];

		if (!hapd->started)
			continue;

#ifndef CONFIG_NO_RADIUS
		hostapd_acl_expire(hapd);
#endif /* CONFIG_NO_RADIUS */
	}
}


#ifdef CONFIG_OCV
void hostapd_ocv_check_csa_sa_query(void *eloop_ctx, void *timeout_ctx)
{
	struct hostapd_data *hapd = eloop_ctx;
	struct sta_info *sta;

	wpa_printf(MSG_DEBUG, "OCV: Post-CSA SA Query initiation check");

	for (sta = hapd->sta_list; sta; sta = sta->next) {
		if (!sta->post_csa_sa_query)
			continue;

		wpa_printf(MSG_DEBUG, "OCV: OCVC STA " MACSTR
			   " did not start SA Query after CSA - disconnect",
			   MAC2STR(sta->addr));
		ap_sta_disconnect(hapd, sta, sta->addr,
				  WLAN_REASON_PREV_AUTH_NOT_VALID);
	}
}
#endif /* CONFIG_OCV */


#ifdef CONFIG_IEEE80211BE
struct hostapd_data * hostapd_mld_get_link_bss(struct hostapd_data *hapd,
					       u8 link_id)
{
	unsigned int i;

	for (i = 0; i < hapd->iface->interfaces->count; i++) {
		struct hostapd_iface *h = hapd->iface->interfaces->iface[i];
		struct hostapd_data *h_hapd = h->bss[0];
		struct hostapd_bss_config *hconf = h_hapd->conf;

		if (!hconf->mld_ap || hconf->mld_id != hapd->conf->mld_id)
			continue;

		if (h_hapd->mld_link_id == link_id)
			return h_hapd;
	}

	return NULL;
}
#endif /* CONFIG_IEEE80211BE */

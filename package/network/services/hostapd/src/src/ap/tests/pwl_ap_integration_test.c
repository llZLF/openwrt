/* Actual production parser/dispatcher, mocked UKey, crypto and driver boundaries.
 * These tests prove state/encoding behavior, not cryptographic or hardware interop. */
struct ubus_object { int unused; }; /* platform header is absent on build host */
#include "../hostapd.c"
#include "../pwl_parse_data.c"
#include <assert.h>

static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static struct hostapd_data ap;
static struct hostapd_bss_config conf;
static struct sta_info peers[2];
static u8 outer_key[32], api_aad[14], api_pmkid[16];
static u8 tx[4096];
static size_t tx_len;
static int api_calls, sends, installs, deletes, auths, clears;
static int fail_api, fail_send, fail_ptk, fail_gtk, fail_auth;
static int active_ptk[2], active_gtk;
static const u8 rsne[] = {48,26,1,0,0,0xe0,0xfc,1,1,0,0,0xe0,0xfc,1,
                          1,0,0,0xe0,0xfc,1,0xc0,0,0,0,0,0xe0,0xfc,0};

void _wpa_printf(int level, const char *fmt, ...) { (void)level; (void)fmt; }
void _wpa_hexdump(int l, const char *t, const u8 *b, size_t n, int show, int only) {}
void forced_memzero(void *p, size_t len) { memset(p, 0, len); }
int os_memcmp_const(const void *a, const void *b, size_t len) { return memcmp(a,b,len); }
int os_get_time(struct os_time *t) { t->sec=0x010203; t->usec=4000; return 0; }
int os_get_reltime(struct os_reltime *t) { t->sec=1; t->usec=0; return 0; }
int os_get_random(unsigned char *buf, size_t len) { static u8 n=1; memset(buf,n++,len); return 0; }
int hmac_sha256_vector(const u8 *key, size_t key_len, size_t n, const u8 *addr[], const size_t *len, u8 *mac) { memset(mac,7,32); return 0; }
int eloop_register_timeout(unsigned int s, unsigned int u, eloop_timeout_handler h, void *e, void *d) { return 0; }
int eloop_cancel_timeout(eloop_timeout_handler h, void *e, void *d) { return 0; }
int pwl_ukey_runtime_init(void) { return 0; }
int pwl_ukey_is_real(void) { return 1; }
int pwl_ukey_open(void) { return 0; }
const char *pwl_ukey_mode_name(void) { return "mock-real-api"; }
const u8 *pwl_ukey_get_outer_key(void) { return outer_key; }
int pwl_sm4_ofb(const u8 *key, const u8 *iv, const u8 *in, size_t len, u8 *out) {
    size_t i; for(i=0;i<len;i++) out[i]=in[i]^key[i%16]^iv[i%16]; return 1;
}
int pwl_sm4_cbcmac(const u8 *key, const u8 *in, size_t len, u8 *out) {
    size_t i; memcpy(out,key,16); for(i=0;i<len;i++) out[i%16]=(out[i%16]*33)^in[i]; return 1;
}
struct sta_info *ap_get_sta(struct hostapd_data *h, const u8 *addr) {
    int i; for(i=0;i<2;i++) if(!memcmp(peers[i].addr,addr,6)) return &peers[i]; return NULL;
}
void ap_sta_set_authorized(struct hostapd_data *h, struct sta_info *s, int a) {
    if(a) s->flags |= WLAN_STA_AUTHORIZED; else s->flags &= ~WLAN_STA_AUTHORIZED;
}
int hostapd_set_authorized(struct hostapd_data *h, struct sta_info *s, int a) {
    if(a) { auths++; CHECK(active_ptk[s-peers]); CHECK(active_gtk); } return a && fail_auth ? -1:0;
}
int hostapd_drv_sta_deauth(struct hostapd_data *h, const u8 *a, int r) { return 0; }
int hostapd_get_pwl_seqnum(const char *ifn, struct hostapd_data *h, const u8 *a, int idx, int link, u8 seq[16]) { memset(seq,0x44,16); return 0; }
int hostapd_drv_set_key(const char *ifn, struct hostapd_data *h, enum wpa_alg alg,
 const u8 *addr, int idx, int vlan, int set_tx, const u8 *seq, size_t seq_len,
 const u8 *key, size_t key_len, enum key_flag flag) {
    struct sta_info *s=addr?ap_get_sta(h,addr):NULL;
    if(alg==WPA_ALG_NONE) { deletes++; if(s) active_ptk[s-peers]=0; else active_gtk=0; return 0; }
    installs++; CHECK(key_len==32); CHECK(seq_len==16); CHECK(idx==1);
    if(s) { if(fail_ptk) return -1; active_ptk[s-peers]=1; }
    else { if(fail_gtk) return -1; active_gtk=1; }
    return 0;
}
int l2_packet_send(struct l2_packet_data *l, const u8 *dst, u16 proto, const u8 *buf, size_t len) {
    sends++; CHECK(len<=sizeof(tx)); memcpy(tx,buf,len); tx_len=len; return fail_send?-1:0;
}
unsigned int PWL_ClearSTAInAP(u8 *in, unsigned int n, u8 *out, unsigned int *out_len) { CHECK(n==18 && in[0]==0 && in[1]==0 && in[2]==0x41 && in[3]==6 && in[10]==0x42 && in[11]==6); CHECK(!memcmp(in+4,ap.own_addr,6)); clears++; *out_len=0; return 0; }
unsigned int PWL_GetAPAuthRes(u8 *in, unsigned int len, u8 *out, unsigned int *out_len) {
    const u8 *p=in; unsigned i; u8 *q=out; u8 auth[200], uk[32], gk[32];
    static const u8 prefix[]={0,0,0x0d,0,0,0,0,3,0xef,0xdb,0xbc,2,1,3,1,4,0,0};
    api_calls++; CHECK(len>sizeof(prefix));
    /* Scalar timestamp is 0x010203 seconds + 4ms, BE; SelectedAA UINT16 is BE. */
    CHECK(memcmp(in,prefix,3)==0); CHECK(WPA_GET_BE64(in+3)==UINT64_C(0x010203)*1000+4);
    CHECK(in[11]==2 && in[12]==1 && in[13]==3 && in[14]==1 && in[15]==4 && in[16]==0 && in[17]==0);
    p=in+18;
    for(i=0;i<5;i++) {
        u8 tag=*p++; size_t n;
        CHECK((tag&0x3f)==((i+1)&3));
        if((tag&0xc0)==0x40) n=*p++; else { CHECK((tag&0xc0)==0x80); n=WPA_GET_BE16(p); p+=2; }
        CHECK(n<=(size_t)(in+len-p));
        if(i==2) { CHECK(n==16); CHECK(!memcmp(p,api_pmkid,16)); }
        if(i==4) { CHECK(n==14); memcpy(api_aad,p,14); }
        p+=n;
    }
    CHECK(p==in+len);
    if(fail_api==1) return 1;
    if(fail_api==2) { *out_len=4096; return 0; }
    memset(auth,0xa1,sizeof(auth)); memset(uk,0x71,32); memset(gk,0x72,32);
    CHECK(*out_len>=512);
    *q++=0x40; *q++=200; memcpy(q,auth,200); q+=200;
    *q++=0x41; *q++=32; memset(q,0xb1,32); q+=32;
    *q++=0x42; *q++=16; memset(q,0xc1,16); q+=16;
    *q++=0x43; *q++=16; memset(q,0xd1,16); q+=16;
    *q++=0x40; *q++=16; memset(q,0xe1,16); q+=16;
    *q++=0x41; *q++=32; memcpy(q,uk,32); q+=32;
    *q++=0x42; *q++=32; memcpy(q,gk,32); q+=32;
    *out_len=q-out; return 0;
}

static void setup(void) {
    memset(&ap,0,sizeof(ap)); memset(&conf,0,sizeof(conf)); memset(peers,0,sizeof(peers));
    memset(pwl_hs_ap_sta_ctxs,0,sizeof(pwl_hs_ap_sta_ctxs)); memset(&pwl_hs_ap_group,0,sizeof(pwl_hs_ap_group));
    strcpy(conf.iface,"test0"); ap.conf=&conf; ap.wapi_l2=(void *)1; ap.own_addr[0]=2;
    peers[0].addr[0]=4; peers[1].addr[0]=6; peers[0].flags=peers[1].flags=WLAN_STA_ASSOC;
    memset(api_pmkid,0x91,16); memset(outer_key,0x92,32);
    pwl_hs_ap_group.key_cached=1; pwl_hs_ap_group.key_installed=1; pwl_hs_ap_group.bootstrap=1;
    pwl_hs_ap_group.key_id=1; pwl_hs_ap_group.hapd=&ap; memset(pwl_hs_ap_group.key,0x22,32);
    api_calls=sends=installs=deletes=auths=clears=0;
    fail_api=fail_send=fail_ptk=fail_gtk=fail_auth=0; active_ptk[0]=active_ptk[1]=0; active_gtk=1;
}
static size_t wrap(const u8 *set,size_t n,const u8 *pn,u8 *out) {
    u8 plain[2048]; size_t plen, olen;
    CHECK(!pwl_hs_ap_wrap_pwl_set(plain,sizeof(plain),set,n,&plen));
    CHECK(!pwl_hs_ap_build_outer_frame(1,pn,plain,plen,out,4096,&olen)); return olen;
}
static size_t msg1(unsigned pnlast, u8 *out) {
    u8 set[1024], auth[300], rs[257], pn[16]={0}, *p=set; size_t rem=sizeof(set), n;
    struct pwl_ap_rsne_fields f;
    CHECK(!pwl_ap_parse_rsne(rsne,sizeof(rsne),&f));
    CHECK(!pwl_ap_build_msg2_rsne(&f,api_pmkid,16,rs,sizeof(rs),&n));
    memset(auth,0xaa,sizeof(auth)); pn[15]=pnlast;
    CHECK(!pwl_hs_ap_put_pwl_ie(&p,&rem,PWL_HS_AP_TAG_STDIE,rs,n));
    CHECK(!pwl_hs_ap_put_pwl_ie(&p,&rem,PWL_HS_AP_TAG_AUTH_REQ,auth,sizeof(auth)));
    return wrap(set,p-set,pn,out);
}
static size_t msg3(unsigned pnlast,int duplicate,int bad,u8 *out) {
    u8 set[512], proof[16], pn[16]={0}, *p=set; size_t rem=sizeof(set);
    pn[15]=pnlast;
    CHECK(!pwl_hs_ap_put_pwl_ie(&p,&rem,PWL_HS_AP_TAG_STDIE,rsne,sizeof(rsne)));
    memset(proof,bad?0xc2:0xc1,16);
    CHECK(!pwl_hs_ap_put_pwl_ie(&p,&rem,PWL_HS_AP_TAG_AUTH_CONF,proof,16));
    if(duplicate) CHECK(!pwl_hs_ap_put_pwl_ie(&p,&rem,PWL_HS_AP_TAG_AUTH_CONF,proof,16));
    memset(proof,0xd1,16);
    CHECK(!pwl_hs_ap_put_pwl_ie(&p,&rem,PWL_HS_AP_TAG_BRES,proof,16));
    return wrap(set,p-set,pn,out);
}
static void receive(int peer,const u8 *frame,size_t n) { pwl_hs_ap_dispatch(&ap,peers[peer].addr,frame,n,0,0); }
static void test_success_replay(void) {
    u8 one[4096], three[4096], cached[4096], plain[2048]; size_t n,m,cached_len; int i;
    struct pwl_hs_ap_inner_result inner; struct pwl_hs_ap_sta_ctx *ctx;
    setup(); n=msg1(10,one); receive(0,one,n); CHECK(api_calls==1 && sends==1 && installs==0 && auths==0);
    ctx=pwl_hs_ap_get_sta_ctx(peers[0].addr,0); CHECK(ctx && ctx->msg2_pn[15]==11 && ctx->msg3_pn[15]==12);
    memcpy(cached,tx,tx_len); cached_len=tx_len; CHECK(tx[14+17]==11);
    CHECK(pwl_sm4_ofb(outer_key,tx+16,tx+32,tx_len-48,plain)==1);
    CHECK(!pwl_hs_ap_parse_inner_framebody("test",plain,tx_len-48,&inner));
    CHECK(inner.pwl_ie_count==3 && inner.auth_res_seen && inner.bnotify_seen);
    CHECK(inner.stdie_len==44+14 && !memcmp(inner.stdie+44,api_aad,14));
    CHECK(inner.stdie[22]==1 && inner.stdie[24]==0xe1);
    for(i=0;i<4;i++) { receive(0,one,n); CHECK(tx_len==cached_len && !memcmp(tx,cached,cached_len)); }
    CHECK(api_calls==1 && installs==0);
    m=msg3(12,0,0,three); receive(0,three,m);
    CHECK(ctx->state==PWL_HS_AP_SM_COMPLETED); CHECK(installs==2 && auths==1 && sends==5);
    CHECK(peers[0].flags&WLAN_STA_AUTHORIZED); CHECK(!pwl_hs_ap_group.bootstrap);
    for(i=0;i<10;i++) { receive(0,one,n); receive(0,three,m); }
    CHECK(installs==2 && auths==1 && sends==5 && clears==0 && api_calls==1);
    /* Spoofed fresh MSG1, malformed MSG3, wrong PN/PC/MIC cannot disconnect completed peer. */
    n=msg1(30,one); receive(0,one,n); m=msg3(13,1,1,three); receive(0,three,m);
    three[0]=0x81; receive(0,three,m); receive(0,three,1);
    CHECK(installs==2 && deletes==0 && (peers[0].flags&WLAN_STA_AUTHORIZED));
    /* Second peer chooses a different management PN and shares the formal GTK once. */
    n=msg1(50,one); receive(1,one,n); m=msg3(52,0,0,three); receive(1,three,m);
    CHECK(installs==3 && auths==2); CHECK(pwl_hs_ap_get_sta_ctx(peers[1].addr,0)->msg2_pn[15]==51);
}
static void test_failures(void) {
    int mode; u8 one[4096],three[4096]; size_t n,m;
    for(mode=0;mode<12;mode++) {
        setup(); n=msg1(10,one);
        if(mode==0) fail_api=1;
        if(mode==1) fail_api=2;
        if(mode==2) fail_send=1;
        if(mode==3) peers[0].flags=0;
        receive(0,one,n);
        if(mode>=4) {
            if(mode==4) fail_ptk=1;
        if(mode==5) fail_gtk=1;
        if(mode==6) fail_auth=1;
            m=msg3(mode==7?13:12,mode==8,mode==9,three);
            if(mode==10) three[0]=0x81;
        if(mode==11) three[m-1]^=1;
            receive(0,three,m);
        }
        CHECK(!(peers[0].flags&WLAN_STA_AUTHORIZED)); CHECK(!active_ptk[0]);
        CHECK(!pwl_hs_ap_get_sta_ctx(peers[0].addr,0));
        if(mode!=3) {
            int before=api_calls; fail_api=fail_send=0; receive(0,one,n);
            CHECK(api_calls==before); /* failed handshake cannot reuse reserved PN */
        }
    }
    setup(); n=msg1(20,one); receive(0,one,n); one[n-1]^=1; receive(0,one,n);
    CHECK(!pwl_hs_ap_get_sta_ctx(peers[0].addr,0));
    setup(); n=msg1(20,one); receive(0,one,n);
    struct pwl_hs_ap_sta_ctx *ctx=pwl_hs_ap_get_sta_ctx(peers[0].addr,0);
    for(mode=0;mode<4;mode++) pwl_hs_ap_msg2_retry_timeout(ctx,NULL);
    CHECK(!ctx->in_use && sends==4 && api_calls==1);
}
static void test_capacity_and_peer_isolation(void) {
    u8 one[4096], three[4096], addr[6]={0}; size_t n,m; unsigned i;
    setup(); n=msg1(10,one); receive(0,one,n); m=msg3(12,0,0,three); receive(0,three,m);
    n=msg1(30,one); receive(1,one,n); fail_auth=1;
    m=msg3(32,0,0,three); receive(1,three,m);
    CHECK(active_ptk[0] && !active_ptk[1] && active_gtk);
    CHECK(peers[0].flags&WLAN_STA_AUTHORIZED); CHECK(!pwl_hs_ap_group.bootstrap);
    CHECK(pwl_hs_ap_get_sta_ctx(peers[0].addr,0)->state==PWL_HS_AP_SM_COMPLETED);
    for(i=1;i<PWL_HS_AP_MAX_STA_CTX;i++) {
        struct pwl_hs_ap_sta_ctx *ctx;
        addr[0]=10; addr[5]=i; ctx=pwl_hs_ap_get_sta_ctx(addr,1);
        CHECK(ctx); ctx->state=PWL_HS_AP_SM_COMPLETED;
    }
    addr[5]=100; CHECK(!pwl_hs_ap_get_sta_ctx(addr,1));
    CHECK(active_ptk[0] && (peers[0].flags&WLAN_STA_AUTHORIZED));
    setup(); n=msg1(254,one); /* PN low-byte carry is valid, not 128-bit overflow. */
    receive(0,one,n);
    CHECK(pwl_hs_ap_get_sta_ctx(peers[0].addr,0)->msg3_pn[14]==1);
}
static void test_parsers(void) {
    u8 out[2048], set[600], pn[16]={0}, bad[2048]; size_t n,i; TlvField fields[5];
    static const u8 scalars[]={0,7,5,0x12,0x34,0x0e,1,2,3,4,5,6,7,8,0x40,0};
    CHECK(SecParaBuffer(out,13,7,0x1234,UINT64_C(0x0102030405060708))<0);
    CHECK(SecParaBuffer(out,sizeof(out),7,0x1234,UINT64_C(0x0102030405060708))==14);
    CHECK(!memcmp(out,scalars,14));
    CHECK(decode_custom_tlv(scalars,sizeof(scalars),fields,5)==4);
    CHECK(fields[1].value_len==2 && fields[2].value_len==8);
    for(i=0;i<4;i++) free(fields[i].value);
    CHECK(decode_custom_tlv(scalars,sizeof(scalars),fields,3)<0);
    for(i=1;i<sizeof(scalars);i++) {
        int ret=decode_custom_tlv(scalars,i,fields,5);
        if(ret>=0) { int j; for(j=0;j<ret;j++) free(fields[j].value); }
        else CHECK(fields[0].value==NULL);
    }
    struct pwl_hs_ap_inner_result r;
    memset(set,0xaa,sizeof(set)); set[0]=0; set[1]=0x82; set[2]=0x55;
    CHECK(!pwl_hs_ap_wrap_pwl_set(out,sizeof(out),set,sizeof(set),&n));
    /* Every truncation, orphan fragment, wrong fixed header and non-PWL vendor IE. */
    for(i=0;i<n;i++) CHECK(pwl_hs_ap_parse_inner_framebody("test",out,i,&r)<0);
    memcpy(bad,out,n); bad[0]=0; CHECK(pwl_hs_ap_parse_inner_framebody("test",bad,n,&r)<0);
    memcpy(bad,out,n); bad[10]=0xf2; CHECK(pwl_hs_ap_parse_inner_framebody("test",bad,n,&r)<0);
    memcpy(bad,out,n); bad[14]^=1; CHECK(pwl_hs_ap_parse_inner_framebody("test",bad,n,&r)<0);
    /* Deterministic malformed corpus under ASan/UBSan, with valid bounding sizes. */
    unsigned seed=123;
    for(i=0;i<10000;i++) {
        size_t j, len=i%sizeof(bad);
        for(j=0;j<len;j++) { seed=seed*1664525+1013904223; bad[j]=seed>>24; }
        (void)pwl_hs_ap_parse_inner_framebody("fuzz",bad,len,&r);
        (void)pwl_ap_parse_rsne(bad,len,&r.msg1_rsne);
    }
    (void)pn;
}
int main(void) {
    test_success_replay(); test_failures(); test_capacity_and_peer_isolation(); test_parsers();
    printf("pwl_ap_integration_test: %u checks passed (mock boundaries; no hardware claim)\n",checks);
    return 0;
}

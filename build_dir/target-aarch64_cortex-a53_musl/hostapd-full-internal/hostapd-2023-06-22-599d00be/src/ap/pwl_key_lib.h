#include "pwl_parse_data.h"
void free_tlv_fields(TlvField* fields, int count);
u64 get_milliseconds_timestamp(void);
bool echo_TLV_data(u8 TLV[],u32 len[]);
int get_ap_sec_paramss(u8 DevNo,u16 BeaconIn,u64 TimeStamp,u8 **pOutPara, u32 **puiOutPara);
int get_beacon_security_fields(struct hostapd_data *hapd, TlvField *out_fields, int max_fields);
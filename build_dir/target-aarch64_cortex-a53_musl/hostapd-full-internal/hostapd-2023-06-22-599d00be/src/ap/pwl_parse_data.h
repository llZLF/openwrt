#include "hostapd.h"

static uint8_t parse_type_byte_length(u8 type_byte);
static int parse_type_byte_details(TlvField* field, uint8_t type_byte);
int decode_custom_tlv(const uint8_t* data, size_t data_len, TlvField* fields, int max_fields);
const char* get_param_type_name(uint8_t code);
int SecParaBuffer(
    unsigned char *buffer,
    size_t buffer_size,
    unsigned char deviceID,
    uint16_t beaconPeriod,      // 2???
    uint64_t securityParamTime  // 8???
);

// 1. 只增加低 3 字节
void inc_low(struct hostapd_data *hapd);

// 2. 只增加高 13 字节
void inc_high(struct hostapd_data *hapd);
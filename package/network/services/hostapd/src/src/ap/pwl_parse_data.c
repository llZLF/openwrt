#include "utils/includes.h"
#include "utils/common.h"
#include "common/ieee802_11_defs.h"
#include <time.h>
#include <stddef.h>
#include <stdio.h>
#include "pwlwkf.h"
#include "pwl_parse_data.h"
#include "pwl_ap_protocol.h"

/* API TLV: scalar sizes are encoded in bits 3:2; array lengths are BE. */
int decode_custom_tlv(const uint8_t *data, size_t data_len,
                      TlvField *fields, int max_fields)
{
    size_t pos = 0;
    int count = 0, i;
    static const uint8_t length_bytes[] = { 0, 1, 2, 4 };

    if (!data || !data_len || !fields || max_fields <= 0)
        return -1;
    memset(fields, 0, sizeof(*fields) * max_fields);
    while (pos < data_len) {
        TlvField *f;
        uint32_t len = 0;
        uint8_t t, n;

        if (count == max_fields)
            goto fail;
        t = data[pos++];
        if (t & 0x30) /* reserved bits */
            goto fail;
        n = length_bytes[t >> 6];
        if (n > data_len - pos)
            goto fail;
        if (!n)
            len = 1U << ((t >> 2) & 3);
        else
            for (i = 0; i < n; i++)
                len = (len << 8) | data[pos++];
        if (len > data_len - pos)
            goto fail;
        f = &fields[count];
        f->type_byte = t;
        f->length_len = n;
        f->param_type_code = (t >> 2) & 3;
        f->sequence_num = t & 3;
        f->length = f->value_len = len;
        f->value = malloc(len ? len : 1);
        if (!f->value)
            goto fail;
        memcpy(f->value, data + pos, len);
        pos += len;
        count++;
    }
    return count;
fail:
    for (i = 0; i < count; i++) {
        forced_memzero(fields[i].value, fields[i].value_len);
        free(fields[i].value);
    }
    memset(fields, 0, sizeof(*fields) * max_fields);
    return -1;
}

const char* get_param_type_name(uint8_t code) {
    switch (code) {
        case 0b00: return "BYTE";
        case 0b01: return "UINT16";
        case 0b10: return "UINT32";
        case 0b11: return "UING64";
        default:   return "Unknown";
    }
}

/* GetAPSecPara input: DevNo, BeaconInterval, Timestamp (14 bytes). */
int SecParaBuffer(unsigned char *buffer, size_t buffer_size,
                  unsigned char deviceID, uint16_t beaconPeriod,
                  uint64_t securityParamTime)
{
    if (!buffer || buffer_size < 14)
        return -1;
    buffer[0] = 0x00;
    buffer[1] = deviceID;
    buffer[2] = 0x05;
    pwl_ap_put_be16(buffer + 3, beaconPeriod);
    buffer[5] = 0x0e;
    pwl_ap_put_be64(buffer + 6, securityParamTime);
    return 14;
}

// 1. ֻ���ӵ� 3 �ֽ�
void inc_low(struct hostapd_data *hapd) {
    for (int i = 0; i < 3; i++) {
        hapd->num.s.low[i]++;
        // �����ǰ�ֽڲ�Ϊ 0��˵��û�з�����λ��ֱ�ӽ���
        // ���Ϊ 0��˵�������� 255 -> 0 �������ѭ������������һλ +1
        if (hapd->num.s.low[i] != 0) return;
    }
    // ���ѭ��������û return��˵�� 3 ���ֽ�ȫ����� (�ص� 00 00 00)
    // ��ʱʲô����������Ϊ����Ҫ������λ
}

// 2. ֻ���Ӹ� 13 �ֽ�
void inc_high(struct hostapd_data *hapd) {
    for (int i = 0; i < 13; i++) {
        hapd->num.s.high[i]++;
        // ͬ�����߼���ֻҪ�������ֹͣ
        if (hapd->num.s.high[i] != 0) return;
    }
    // ����� 13 �ֽ�ȫ������Զ��ص�ȫ 0�����账��
}

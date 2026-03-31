#include "utils/includes.h"
#include "utils/common.h"
#include "common/ieee802_11_defs.h"
#include <time.h>
#include <stddef.h>
#include <stdio.h>
#include "pwlwkf.h"
#include "pwl_parse_data.h"
#include "pwl_key_lib.h"
#define MAX_BUFFER_SIZE 512
void free_tlv_fields(TlvField* fields, int count) {
    for (int i = 0; i < count; ++i) {
        if (fields[i].value != NULL) {
            free(fields[i].value);
            fields[i].value = NULL; // Avoid double free
        }
    }
}
u64 get_milliseconds_timestamp(void) {
    struct timespec ts;
    u64 timestamp_ms = 0;

    if (clock_gettime(CLOCK_REALTIME, &ts) == 0) {
        timestamp_ms = (u64)ts.tv_sec * 1000ULL + ts.tv_nsec / 1000000ULL;
    } else {
        // �� Hostapd �����������У�ֱ�ӷ��� 0 ��һ���������ֵ���ܸ�����?
        // ���ݾ��������ľ�����δ������
        timestamp_ms = 0;
    }

    return timestamp_ms;
}
bool echo_TLV_data(u8 TLV[],u32 len[]) {
	const int MAX_FIELDS = 10;
    TlvField decoded_fields[MAX_FIELDS];
    int num_fields;
	wpa_printf(MSG_INFO,"Raw TLV Data (hex): ");
    wpa_hexdump(MSG_INFO, "Output Data:", TLV, len[0]);
    num_fields = decode_custom_tlv(TLV, len[0], decoded_fields, MAX_FIELDS);
    if (num_fields < 0) {
        wpa_printf(MSG_INFO, "TL V decoding failed.\n");
        return false; // Indicate failure
    }

    wpa_printf(MSG_INFO,"\n--- Decoded Data (%d fields) ---\n", num_fields);
    for (int i = 0; i < num_fields; ++i) {
        wpa_printf(MSG_INFO,"Field %d:", i + 1);
        wpa_printf(MSG_INFO,"  Type Byte: 0x%02x", decoded_fields[i].type_byte);
        wpa_printf(MSG_INFO," Parsed Type: L length=%u bytes, Param Type Code=%u(%s), Sequence Num=%u\n",
               decoded_fields[i].length_len,
               decoded_fields[i].param_type_code,
			   get_param_type_name(decoded_fields[i].param_type_code),
               decoded_fields[i].sequence_num);
        wpa_printf(MSG_INFO,"  Length: %u\n", decoded_fields[i].length);
        wpa_hexdump(MSG_INFO, "Value Data:", decoded_fields[i].value, decoded_fields[i].length);
        // �����Ҫ��������������Ӹ��� param_type_code ���� value ���߼�
        // ���磬������ַ��������Գ��Դ��?`decoded_fields[i].value`
    }

    // ���������ڴ�
    free_tlv_fields(decoded_fields, num_fields);
}


int get_ap_sec_paramss(u8 DevNo,u16 BeaconIn,u64 TimeStamp,u8 **pOutPara, u32 **puiOutPara) {
	u8 device_buffer[MAX_BUFFER_SIZE];

	u32 paraInSize = SecParaBuffer(device_buffer,MAX_BUFFER_SIZE,DevNo,BeaconIn,TimeStamp);
    u8 *packet_buffer = NULL;
    u32 *len= NULL;
    packet_buffer = os_malloc(MAX_RETURN_SIZE);
    len =os_malloc(MAX_RETURN_SIZE);
    os_memset(packet_buffer, 0, MAX_RETURN_SIZE);
    os_memset(len, 0, MAX_RETURN_SIZE);
    wpa_printf(MSG_INFO,"timestamp:%llu",TimeStamp);
    if (paraInSize != -1) {
        wpa_printf(MSG_INFO, "into device_GetAPSec");
        wpa_printf(MSG_INFO, "AP_data ok,Total bytes: %d", paraInSize);
    }
	if(PWL_GetAPSecPara(device_buffer,paraInSize,packet_buffer,len)==0) {
        wpa_printf(MSG_INFO,"data length : %d\n",len[0]);
        wpa_hexdump(MSG_INFO,"Buffer Content",packet_buffer,len[0]);
        *pOutPara = packet_buffer;
        *puiOutPara = len;
		wpa_printf(MSG_INFO,"OK");
        return -1;
	}else {
        wpa_hexdump(MSG_INFO,"Buffer Content",packet_buffer,len[0]);
        u8 sec_para_data[] = {
            0x40, 0x1C, 0x00, 0x00, 0x00, 0x00, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 
            0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x31, 0x57, 0x1D, 0x66, 0xFC, 0x67, 0x39, 0x99, 0x41, 0x2C, 
            0x01, 0x00, 0x00, 0x00, 0x08, 0x69, 0x90, 0x97, 0xA0, 0xEE, 0x92, 0x5B, 0xB4, 0xCD, 0x89, 0x98, 
            0xB6, 0x51, 0xD0, 0x5F, 0x87, 0x56, 0xDD, 0xAA, 0x7F, 0x90, 0xD8, 0x6E, 0xA3, 0x92, 0xA4, 0xAA, 
            0xC0, 0x89, 0x46, 0xDF, 0x25, 0x2E, 0xFD, 0x1D, 0x39, 0x34, 0xF1, 0xB0, 0x42, 0x01, 0x01, 0x43, 
            0x20, 0xE1, 0x83, 0x26, 0xDD, 0x65, 0x41, 0xA2, 0x46, 0x01, 0x95, 0xB8, 0x0D, 0x8F, 0xCD, 0x06, 
            0x6F, 0x82, 0x30, 0x3C, 0x96, 0x4E, 0xAE, 0xF8, 0x7E, 0x8D, 0x64, 0x19, 0xB9, 0xEA, 0x8D, 0x0C, 
            0xD4, 0x40, 0x24, 0x00, 0x00, 0x00, 0x00, 0x66, 0x31, 0xB1, 0x1E, 0x24, 0x2F, 0x96, 0xFF, 0xFA, 
            0x63, 0x94, 0x72, 0xE2, 0x36, 0x2D, 0x09, 0xE7, 0xAE, 0x6B, 0x16, 0x21, 0x63, 0x6D, 0x41, 0xDC, 
            0xDD, 0xF7, 0x38, 0x14, 0x16, 0x57, 0x03
        };   
        
        // 2. 用 memcpy 将数组里的数据拷贝到之前 malloc 分配的内存中
        // 注意确保 sizeof(sec_para_data) 不会超过 MAX_RETURN_SIZE
        os_memcpy(packet_buffer, sec_para_data, sizeof(sec_para_data));
        *pOutPara = packet_buffer;
        len[0] = sizeof(sec_para_data);
        *puiOutPara = len;
		wpa_printf(MSG_INFO,"somthing go wrong!");
        return 0;
	}

}
int get_beacon_security_fields(struct hostapd_data *hapd, TlvField *out_fields, int max_fields)
{
    // 1. ����Ƿ���Ҫ���ɻ�ˢ��?Key/Params (����������������)
    if (!hapd->beacon_generated || hapd->num.s.high[3]== 1) {
        wpa_printf(MSG_INFO, "MY_KEY_MGMT: Generating/refreshing beacon key/params for interface %s (counter: %u).",
                   hapd->conf->iface, hapd->beacon_counter);

        u16 beacon_int = hapd->iconf->beacon_int;
        u64 times = get_milliseconds_timestamp();

        // ���Դ�ӡʱ��
        wpa_printf(MSG_INFO, "Current time in milliseconds: %llu\n", times);

        // ���õײ����ɺ���
        if (get_ap_sec_paramss(0, beacon_int, times, &hapd->Pout_APSecPara, &hapd->Poutlen_APSecPara) != 0) {
            wpa_printf(MSG_ERROR, "MY_KEY_MGMT: Failed to generate beacon key/params packet  for interface %s!", hapd->conf->iface);
          return -1;
        }
        hapd->beacon_generated = true;
        memset(&hapd->num.s, 0, sizeof(Counter16));
        memset(&hapd->num.raw, 0, sizeof(Counter16));

        wpa_printf(MSG_INFO, "MY_KEY_MGMT: Success. (len: %zu, new counter: %u).",
                   hapd->Poutlen_APSecPara[0], hapd->beacon_counter);
    } else {
        wpa_printf(MSG_DEBUG, "MY_KEY_MGMT: Using existing beacon key/params (counter: %u).",
                   hapd->conf->iface, hapd->beacon_counter);
    }

    // 2. ���������� (����ԭ�߼��������Ƿ��������ɣ�ÿ�ε��ö�����)

    if (hapd->Pout_APSecPara == NULL || hapd->Poutlen_APSecPara[0] == 0) {
        wpa_printf(MSG_ERROR, "MY_KEY_MGMT: No data to decode.");
        return -1;
    }

    wpa_printf(MSG_INFO, "Raw TLV Data (hex): ");
    wpa_hexdump(MSG_INFO, "Output Data:", hapd->Pout_APSecPara, hapd->Poutlen_APSecPara[0]);

    // 5. ִ�н��벢�����ֶ�����
    int num_fields = decode_custom_tlv(hapd->Pout_APSecPara, hapd->Poutlen_APSecPara[0], out_fields, max_fields);

    return num_fields;
}

#include "utils/includes.h"
#include "utils/common.h"
#include "common/ieee802_11_defs.h"
#include <time.h>
#include <stddef.h>
#include <stdio.h>
#include "pwlwkf.h"
#include "pwl_parse_data.h"
static uint8_t parse_type_byte_length(u8 type_byte) {
    u8 length_indicator = (type_byte >> 6) & 0b11; // Highest two bits
    switch (length_indicator) {
        case 0b00: return 0; // L is 1 byte
        case 0b01: return 1; // L is 2 bytes
        case 0b10: return 2; // L is 3 bytes
        case 0b11: return 4; // L is 4 bytes
        default: return -1; // Should not happen, default to 1
    }
}

static int parse_type_byte_details(TlvField* field, uint8_t type_byte) {
    field->type_byte = type_byte;
    field->length_len = parse_type_byte_length(type_byte);
	if(field->type_byte==-1)
		return -1;
    field->param_type_code = (type_byte >> 2) & 0b11;   // Bits 3,2
    field->sequence_num = type_byte & 0b11;           // Lowest 4 bits

    return 0; // Success
}

int decode_custom_tlv(const uint8_t* data, size_t data_len, TlvField* fields, int max_fields) {
    if (!data || data_len == 0 || !fields || max_fields <= 0) {
        wpa_printf(MSG_INFO, "Error: Invalid input parameters for decode_custom_tlv.\n");
        return -1; // Invalid input
    }

    size_t current_pos = 0;
    int field_count = 0;

    while (current_pos < data_len && field_count < max_fields) {
        // --- 1. ����Type ---
        if (current_pos + 1 > data_len) {
            //wpa_printf(MSG_INFO, "Error: Incomplete Type byte. Remaining data size: %zu\n", data_len - current_pos);
            return field_count; // Return successfully parsed fields
        }
        uint8_t type_byte = data[current_pos];
        TlvField current_field;
        if (parse_type_byte_details(&current_field, type_byte) != 0) {
            //wpa_printf(MSG_INFO, "Error: Failed to parse Type byte 0x%02x at position %zu.\n", type_byte, current_pos);
            return field_count; // Error in type parsing
        }
        current_pos++;

        // --- 2. ����Length ---
        uint8_t length_len = current_field.length_len;
        if (current_pos + length_len > data_len) {
            wpa_printf(MSG_INFO, "Error: Incomplete Length bytes for Type 0x%02x. Expected %u bytes, but only %zu available. Position: %zu\n",
                    type_byte, length_len, data_len - current_pos, current_pos);
            return field_count; // Not enough data for length
        }

        // Read Length bytes
        uint32_t field_length = 0;
        // Use big-endian for length conversion
        for (uint8_t i = 0; i < length_len; ++i) {
            field_length = (field_length << 8) | data[current_pos + i];
        }
        current_field.length = field_length;
        current_pos += length_len;

        // --- 3. ����Value ---
        if (current_pos + field_length > data_len) {
            wpa_printf(MSG_INFO, "Error: Incomplete Value for Type 0x%02x. Expected %u bytes, but only %zu available. Position: %zu\n",
                    type_byte, field_length, data_len - current_pos, current_pos);
            return field_count; // Not enough data for value
        }

        // Allocate memory for Value
        current_field.value = (uint8_t*)malloc(field_length);
        if (current_field.value == NULL) {
            wpa_printf(MSG_INFO, "Error: Memory allocation failed for Value (size %u).\n", field_length);
            // Free previously allocated values before returning
            for (int i = 0; i < field_count; ++i) {
                free(fields[i].value);
            }
            return -1; // Memory allocation error
        }
        memcpy(current_field.value, data + current_pos, field_length);
        current_field.value_len = field_length;
        current_pos += field_length;

        // Copy the successfully parsed field to the output array
        fields[field_count] = current_field;
        field_count++;
    }

    // Check if we stopped because of incomplete data at the end
    if (current_pos < data_len && field_count >= max_fields) {
        wpa_printf(MSG_INFO, "Warning: Reached maximum number of fields (%d), but there is remaining data (%zu bytes).\n", max_fields, data_len - current_pos);
    } else if (current_pos < data_len) {
        // This case should ideally be caught by specific error messages above,
        // but as a fallback for unexpected loop termination.
        wpa_printf(MSG_INFO, "Warning: Incomplete data at the end. Processed %zu out of %zu bytes.\n", current_pos, data_len);
    }


    return field_count; // Return the number of fields successfully parsed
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

//???????????
int SecParaBuffer(
    unsigned char *buffer,
    size_t buffer_size,
    unsigned char deviceID,
    uint16_t beaconPeriod,      // 2???
    uint64_t securityParamTime  // 8???
) {
	u8 T;
	u8 L;
    if (buffer == NULL || buffer_size == 0) {
        wpa_printf(MSG_ERROR, "Error: Buffer is NULL or buffer_size is 0.\n");
        return -1;
    }

    // ???????????��
    // 1 (deviceID) + 2 (beaconPeriod) + 8 (securityParamTime) = 11 ???
    const size_t required_size = 1 + sizeof(uint16_t) + sizeof(uint64_t);

    if (buffer_size < required_size) {
        wpa_printf(MSG_ERROR, "Error: Buffer size (%zu) is too small. Required: %zu bytes.\n", buffer_size, required_size);
        return -1;
    }

    unsigned char *ptr = buffer;
    size_t bytes_written = 0;

    // 1. ?��?? (1???)
    T = 0;
    *ptr++ = T;
    *ptr++ = deviceID;
    bytes_written += 2;
    // 2. Beacon??????? (2???)
    // ????????????? uint16_t?????????????????????????
    // ??????????????????????????????????????????��???????????
    T = 5;
    *ptr++ = T;
    memcpy(ptr, &beaconPeriod, sizeof(uint16_t));
    ptr += sizeof(uint16_t);
    bytes_written += sizeof(uint16_t)+1;

    // 3. ?????��??????????? (8???)
    // ????????????? uint64_t???????????????????????????
        T = 14;
    *ptr++ = T;
    memcpy(ptr, &securityParamTime, sizeof(uint64_t));
    ptr += sizeof(uint64_t);
    bytes_written += sizeof(uint64_t)+1;

    return (int)bytes_written;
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

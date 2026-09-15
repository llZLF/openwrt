#include "utils/includes.h"
#include "utils/common.h"
#include "pwl_definitions.h"
#include <stddef.h>

const u8 *get_pwl_rsn_info(size_t *len,TlvField *decoded_fields) {
    // 这里实现RSN信息获取逻辑
    static const u8 rsn_info[] =
    {
        // u8 custom_rsn_ie[] = {
        0x30, 0x1A,             // Tag: RSN (48), Len: 26
        0x01, 0x00,             // Version: 1
        0x00, 0xE0, 0xFC, 0x01, // Group Cipher: Huawei (00-E0-FC) Type 1
        0x01, 0x00,             // Pairwise Count: 1
        0x00, 0xE0, 0xFC, 0x01, // Pairwise Cipher: Huawei (00-E0-FC) Type 1
        0x01, 0x00,             // AKM Count: 1
        0x00, 0xE0, 0xFC, 0x01, // AKM Suite: Huawei (00-E0-FC) Type 1
        0xC0, 0x00,             // Capabilities: MFPR, MFPC
        0x00, 0x00,             // PMKID Count: 0
        0x00, 0xE0, 0xFC, 0x00  // Group Mgmt Cipher: Huawei (00-E0-FC) Type 0
    // };
    };

    if (!len)
        return NULL;
    *len = 0;
    if (!decoded_fields || !decoded_fields[2].value ||
        !memchr(decoded_fields[2].value, 1, decoded_fields[2].value_len))
        return NULL;

    *len = sizeof(rsn_info);
    return rsn_info;
}


const u8 *get_pwl_mde_info(size_t *len) {
    // 这里实现RSN信息获取逻辑
    static const u8 mde_info[] =
    {
        0x24, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    *len = sizeof(mde_info);
    return mde_info;
}

const u8 *get_pwl_capbility_info(size_t *len) {
    // 这里实现RSN信息获取逻辑
    static const u8 capbility_info[] =
    {
        0x25, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    *len = sizeof(capbility_info);
    // *len = 0;
    return capbility_info;
}


// 修改 get_pwl_ssid_info 函数，使�?decoded_fields 数组的第一个元�?
const u8 *get_pwl_ssid_info(size_t *len, TlvField *decoded_fields) {
    if (decoded_fields && decoded_fields[0].value && decoded_fields[0].value_len > 0) {
        *len = decoded_fields[0].value_len;
        return decoded_fields[0].value;
    } else {
        wpa_printf(MSG_ERROR, "get_pwl_ssid_info: decoded_fields[0] is invalid or empty");
        *len = 0;
        return NULL;
    }
}

// 修改 get_pwl_secpara_info 函数，使�?decoded_fields 数组的第二个元素
const u8 *get_pwl_secpara_info(size_t *len, TlvField *decoded_fields) {
    if (decoded_fields && decoded_fields[1].value && decoded_fields[1].value_len > 0) {
        *len = decoded_fields[1].value_len;
        return decoded_fields[1].value;
    } else {
        wpa_printf(MSG_ERROR, "get_pwl_secpara_info: decoded_fields[1] is invalid or empty");
        *len = 0;
        return NULL;
    }
}

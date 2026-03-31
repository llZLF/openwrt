#ifndef PWL_DEFINITIONS_H
#define PWL_DEFINITIONS_H

#include "hostapd.h"
// 供应商特定元素常量
#define VENDOR_ELEMENT_ID    0xDD
#define VENDOR_OUI_1         0x00
#define VENDOR_OUI_2         0xe0
#define VENDOR_OUI_3         0xfc
#define VENDOR_SUBTYPE       0xfe


// PWL元素Tag定义
#define PWL_SSID_TAG         0x26
#define PWL_SECPARA_TAG      0x20
#define PWL_AEAD_TAG         0x21

// PWL_AEAD内部字段长度
// PWL_AEAD相关常量
#define BPN_SIZE 16
#define MIC_SIZE 16
#define PC_VALUE 0x0041  //0x41,0x00

// #define UNPD_LEN_SIZE        2
// #define PC_SIZE              1
// #define BPN_SIZE             16
// #define MIC_SIZE             16
// 抓包数据中，有TIM元素 (6字节)�?5 04 01 02 00 00,为驱动所添加，额外计算unpLen应用驱动校正�?
// #define PWL_AEAD_DRIVER_EXTRA_BYTES 6

// 从其他模块导入PWL信息元素数据的函数声�?
extern const u8 *get_pwl_ssid_info(size_t *len,TlvField *decoded_fields);
extern const u8 *get_pwl_secpara_info(size_t *len,TlvField *decoded_fields);
extern const u8 *get_pwl_rsn_info(size_t *len);
extern const u8 *get_pwl_mde_info(size_t *len);
extern const u8 *get_pwl_capbility_info(size_t *len);
#endif /* PWL_DEFINITIONS_H */
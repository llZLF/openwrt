#include "utils/includes.h"
#include "utils/common.h"
#include "common/ieee802_11_defs.h"
#include "common/ieee802_11_common.h"
#include "crypto/sha256.h"
#include "ieee802_11.h"
#include "gmssl/sm4.h"
#include "gmssl/sm4_cbc_mac.h"
#include "gmssl/block_cipher.h"
#include "gmssl/error.h"
#include "ap/hostapd.h"
#include "ap/beacon.h"
#include "utils/os.h"
#include "custom_beacon.h"
#include "pwl_definitions.h"
#include <time.h>

/**
 * @brief SM4-OFB加密 + CBC-MAC计算函数
 *
 * @param key 16字节SM4密钥（用于OFB加密）
 * @param mac_key 16字节SM4密钥（用于CBC-MAC计算）
 * @param iv 16字节初始化向量（用于OFB加密）
 * @param aad 附加认证数据（用于计算MAC）
 * @param aad_len AAD长度
 * @param plaintext 要加密的明文数据
 * @param plaintext_len 明文长度
 * @param ciphertext 输出：加密后的密文
 * @param mac 输出：16字节CBC-MAC
 * @return int 成功返回1，失败返回0
 */
static int sm4_ofb_encrypt_and_cbc_mac_pwl(const u8 *key, const u8 *mac_key, const u8 *iv,
                                          const u8 *aad, size_t aad_len,
                                          const u8 *plaintext, size_t plaintext_len,
                                          u8 *ciphertext, u8 *mac) {
    SM4_KEY sm4_key;
    SM4_CBC_MAC_CTX ctx;

    // 检查关键参数是否为NULL
    if (!key || !mac_key || !iv || !plaintext || !ciphertext || !mac) {
        wpa_printf(MSG_ERROR, "SM4-OFB+CBC-MAC: 关键参数包含NULL指针");
        return 0;
    }

    // 检查长度
    if (plaintext_len == 0) {
        wpa_printf(MSG_ERROR, "SM4-OFB+CBC-MAC: 明文长度为0");
        return 0;
    }

    // 调试信息
    wpa_printf(MSG_INFO, "SM4-OFB+CBC-MAC: 开始处理");
    // wpa_hexdump(MSG_INFO, "SM4-OFB+CBC-MAC: 加密密钥", key, 16);
    // wpa_hexdump(MSG_INFO, "SM4-OFB+CBC-MAC: MAC密钥", mac_key, 16);
    wpa_hexdump(MSG_INFO, "SM4-OFB+CBC-MAC: IV", iv, 16);
    wpa_printf(MSG_INFO, "SM4-OFB+CBC-MAC: AAD长度=%zu, 明文长度=%zu", aad_len, plaintext_len);

    // 1. OFB加密
    wpa_printf(MSG_INFO, "SM4-OFB+CBC-MAC: 开始OFB加密");

    // 设置SM4加密密钥
    sm4_set_encrypt_key(&sm4_key, key);

    // 复制IV（因为sm4_ofb_encrypt可能会修改IV）
    u8 iv_copy[16];
    memcpy(iv_copy, iv, 16);

    // 使用OFB模式加密
    sm4_ofb_encrypt(&sm4_key, iv_copy, plaintext, plaintext_len, ciphertext);

    wpa_printf(MSG_INFO, "SM4-OFB+CBC-MAC: OFB加密成功，明文长度=%zu字节", plaintext_len);
    wpa_hexdump(MSG_INFO, "SM4-OFB+CBC-MAC: 生成的密文", ciphertext, plaintext_len);

    // 2. CBC-MAC计算
    wpa_printf(MSG_INFO, "SM4-OFB+CBC-MAC: 开始CBC-MAC计算");

    // 创建新的AAD缓冲区，包含IV + 原始AAD
    size_t new_aad_len = 16 + aad_len;  // IV长度固定为16字节
    u8 *new_aad = os_malloc(new_aad_len);
    if (!new_aad) {
        wpa_printf(MSG_ERROR, "SM4-OFB+CBC-MAC: 无法分配新AAD缓冲区(%zu字节)", new_aad_len);
        return 0;
    }

    // 将IV复制到新AAD的头部
    memcpy(new_aad, iv, 16);

    // 将原始AAD复制到IV之后
    if (aad_len > 0 && aad) {
        memcpy(new_aad + 16, aad, aad_len);
    }

    wpa_hexdump(MSG_INFO, "SM4-OFB+CBC-MAC: 新AAD(IV+AAD)", new_aad, new_aad_len);

    // 计算CBC-MAC
    sm4_cbc_mac_init(&ctx, mac_key);
    sm4_cbc_mac_update(&ctx, new_aad, new_aad_len);
    // sm4_cbc_mac_update(&ctx, plaintext, plaintext_len);
    sm4_cbc_mac_finish(&ctx, mac);

    wpa_hexdump(MSG_INFO, "SM4-OFB+CBC-MAC: 计算的MAC", mac, 16);

    // 释放临时缓冲区
    os_free(new_aad);

    wpa_printf(MSG_INFO, "SM4-OFB+CBC-MAC: 处理完成");
    return 1;
}
//
// /**
//  * @brief 预处理MAC头，设置Protected Frame位并清理相关字段
//  *
//  * @param orig_mac 原始MAC头（24字节）
//  * @param processed_mac 输出：预处理后的MAC头
//  */
// static void preprocess_mac_header_for_beacon(const u8 *orig_mac,
//                                              u8 *processed_mac) {
//     // 1. 复制原始MAC头
//     os_memcpy(processed_mac, orig_mac, 24);
//
//     // 2. 清除Protected Frame位（第14位）
//     u16 fc = le_to_host16(*(u16 *) processed_mac);
//     fc &= ~(1 << 14); // 清除Protected Frame位（设为0）
//     *(u16 *) processed_mac = host_to_le16(fc);
//
//     // 3. Duration字段设为0
//     // processed_mac[2] = 0;
//     // processed_mac[3] = 0;
//
//     // 4. 可选：清理Sequence Control字段的序列号部分，保留片段号
//     // u16 seq_ctrl = le_to_host16(*(u16 *)(processed_mac + 22));
//     // seq_ctrl &= 0xF000;  // 保留片段号，清空序列号
//     // *(u16 *)(processed_mac + 22) = host_to_le16(seq_ctrl);
//
//     wpa_hexdump(MSG_INFO, "PWL_AEAD: 预处理后的MAC头", processed_mac, 24);
// }
/**
 * @brief 构造AAD数据
 * AAD包括：预处理后的MAC头 + PWL_SSID + PWL_SecPara + PWL_AEAD的头部和明文
 *
 * @param hapd hostapd数据结构
 * @param pwl_ssid_data PWL_SSID元素数据
 * @param pwl_ssid_len PWL_SSID元素长度
 * @param pwl_secpara_data PWL_SecPara元素数据
 * @param pwl_secpara_len PWL_SecPara元素长度
 * @param unpdlen UnpDLen值
 * @param pc PC值
 * @param bpn BPN值
 * @param plaintext 明文数据（RSNE+PWL_MDE+PWL_Capbility）
 * @param plaintext_len 明文数据长度
 * @param aad 输出：构造的AAD数据
 * @param aad_len 输出：AAD数据长度
 * @return int 成功返回1，失败返回0
 */
static int construct_aad_data(struct hostapd_data *hapd,
                              const u8 *pwl_ssid_data, size_t pwl_ssid_len,
                              const u8 *pwl_secpara_data, size_t pwl_secpara_len,
                              u16 unpdlen, u16 pc, const u8 *bpn,
                              const u8 *plaintext, size_t plaintext_len,
                              u8 *aad, size_t *aad_len) {
    u8 *pos = aad;


    // 1. 添加PWL_SSID元素
    if (pwl_ssid_data && pwl_ssid_len > 0) {
        os_memcpy(pos, pwl_ssid_data, pwl_ssid_len);
        pos += pwl_ssid_len;
        wpa_printf(MSG_INFO, "PWL_AEAD: 添加PWL_SSID元素，长度=%zu字节", pwl_ssid_len);
    } else {
        wpa_printf(MSG_WARNING, "PWL_AEAD: PWL_SSID元素数据为空");
    }

    // 2. 添加PWL_SecPara元素
    if (pwl_secpara_data && pwl_secpara_len > 0) {
        os_memcpy(pos, pwl_secpara_data, pwl_secpara_len);
        pos += pwl_secpara_len;
        wpa_printf(MSG_INFO, "PWL_AEAD: 添加PWL_SecPara元素，长度=%zu字节", pwl_secpara_len);
    } else {
        wpa_printf(MSG_WARNING, "PWL_AEAD: PWL_SecPara元素数据为空");
    }

    // 3. 添加PWL_AEAD元素的Tag和VarLen（在UnpDLen前面）
    *pos++ = PWL_AEAD_TAG; // PWL_AEAD_TAG，固定值0x21
    size_t info_len = 36 + plaintext_len; // UnpDLen(2) + PC(2) + BPN(16) + 密文(plaintext_len) + MIC(16)
    *pos++ = (u8)info_len; // VarLen字段
    wpa_printf(MSG_INFO, "PWL_AEAD: 添加Tag=0x21, VarLen=%zu", info_len);

    // 4. 添加UnpDLen（2字节，小端序）
    WPA_PUT_LE16(pos, unpdlen);
    pos += 2;
    wpa_printf(MSG_INFO, "PWL_AEAD: 添加UnpDLen=%u", unpdlen);

    // 5. 添加PC（2字节，小端序）
    WPA_PUT_LE16(pos, pc);
    pos += 2;
    wpa_printf(MSG_INFO, "PWL_AEAD: 添加PC=0x%04x", pc);

    // 6. 添加BPN（16字节）
    os_memcpy(pos, bpn, 16);
    pos += 16;
    wpa_hexdump(MSG_INFO, "PWL_AEAD: 添加BPN", bpn, 16);

    // 7. 添加明文数据
    if (plaintext && plaintext_len > 0) {
        os_memcpy(pos, plaintext, plaintext_len);
        pos += plaintext_len;
        wpa_printf(MSG_INFO, "PWL_AEAD: 添加明文数据，长度=%zu字节", plaintext_len);
    } else {
        wpa_printf(MSG_WARNING, "PWL_AEAD: 明文数据为空");
    }

    *aad_len = pos - aad;

    wpa_printf(MSG_INFO, "PWL_AEAD: AAD构造完成，总长度=%zu字节", *aad_len);
    wpa_hexdump(MSG_INFO, "PWL_AEAD: AAD数据", aad, *aad_len);

    return 1;
}

/**
 * @brief 准备GCM加密的明文数据（RSNE + PWL_Capability + PWL_MDE）
 *
 * @param hapd hostapd数据结构
 * @param len 输出：明文数据长度
 * @return u8* 分配的明文数据缓冲区，需要调用者释放
 */
static u8 *prepare_ofb_plaintext(struct hostapd_data *hapd, size_t *len, const u8 *ies_data, size_t ies_len) {
    // 1. 获取MDE和Capability信息
    size_t mde_ie_len = 0, cap_ie_len = 0;
    const u8 *mde_data = get_pwl_mde_info(&mde_ie_len);
    const u8 *cap_data = get_pwl_capbility_info(&cap_ie_len);

    // 检查数据有效性
    if (!mde_data || !cap_data) {
        wpa_printf(MSG_ERROR, "PWL_AEAD: 无法获取PWL信息元素数据");
        *len = 0;
        return NULL;
    }

    // 2. 计算总长度并分配内存
    // 总长度 = 传入的IE数据 + MDE + Capability
    size_t total_len = ies_len + mde_ie_len + cap_ie_len;
    u8 *plaintext = os_zalloc(total_len);

    if (!plaintext) {
        wpa_printf(MSG_ERROR, "PWL_AEAD: 内存分配失败");
        *len = 0;
        return NULL;
    }

    // 3. 拼接数据：传入的IE数据 + MDE + Capability
    u8 *ptr = plaintext;

    // 复制传入的IE数据
    if (ies_data && ies_len > 0) {
        os_memcpy(ptr, ies_data, ies_len);
        ptr += ies_len;
    }

    // 复制MDE数据
    os_memcpy(ptr, mde_data, mde_ie_len);
    ptr += mde_ie_len;

    // 复制Capability数据
    os_memcpy(ptr, cap_data, cap_ie_len);

    *len = total_len;
    return plaintext;
}

/**
 * @brief 构建PWL_SSID信息元素
 *
 * @param pos 当前写入位置
 * @return u8* 新的写入位置
 */
static u8 *build_pwl_ssid_element(u8 *pos,TlvField *decoded_fields) {

    u8 *start = pos;

    // 1. 写入Tag
    *pos++ = PWL_SSID_TAG;

    // 2. 获取PWL_SSID信息并写入长度和数据
    size_t info_len;
    const u8 *ssid_info = get_pwl_ssid_info(&info_len,decoded_fields);

    // 写入VarLen
    *pos++ = (u8) info_len;

    // 写入Info数据
    if (info_len > 0 && ssid_info != NULL) {
        os_memcpy(pos, ssid_info, info_len);
        pos += info_len;
    }

    wpa_printf(MSG_INFO, "构建PWL_SSID元素，元素总长度=%zu字节（Tag:1 + VarLen:1 + Info:%zu）",
               pos - start, info_len);
    return pos;
}

/**
 * @brief 构建PWL_SecPara信息元素
 *
 * @param pos 当前写入位置
 * @return u8* 新的写入位置
 */
static u8 *build_pwl_secpara_element(u8 *pos,TlvField *decoded_fields) {
    u8 *start = pos;

    // 1. 写入Tag
    *pos++ = PWL_SECPARA_TAG;

    // 2. 获取PWL_SecPara信息并写入长度和数据
    size_t info_len;
    const u8 *secpara_info = get_pwl_secpara_info(&info_len,decoded_fields);

    // 写入VarLen
    *pos++ = (u8) info_len;

    // 写入Info数据
    if (info_len > 0 && secpara_info != NULL) {
        os_memcpy(pos, secpara_info, info_len);
        pos += info_len;
    }

    wpa_printf(MSG_INFO, "构建PWL_SecPara元素，元素总长度=%zu字节（Tag:1 + VarLen:1 + Info:%zu）",
               pos - start, info_len);
    return pos;
}
static u8 *build_pwl_aead_element(struct hostapd_data *hapd,
                                  u8 *pos,
                                  const u8 *mac_header,
                                  u16 unpdlen
                                  , const u8 *ies_data, size_t ies_len,
                                  const u8 *after_fixed_ies_data,
                                  size_t after_fixed_ies_len,
                                   TlvField *decoded_fields) {
    u8 *start_pos = pos; // 记录整个元素开始位置
    u8 *var_len_pos; // VarLen字段位置
    u8 *info_start; // Info字段开始位置
    size_t info_total_len, element_total_len;

    // 1. 写入PWL_AEAD的Tag
    *pos++ = PWL_AEAD_TAG;
    wpa_printf(MSG_INFO, "PWL_AEAD: 写入Tag=0x%02x", PWL_AEAD_TAG);

    // 2. 记住VarLen字段位置（先跳过，最后填写）
    var_len_pos = pos;
    pos++; // 跳过VarLen字节

    // 3. 记录Info字段开始位置
    info_start = pos;

    // 4. 构建UnpDLen字段（2字节，小端序）
    WPA_PUT_LE16(pos, unpdlen);
    pos += 2;
    wpa_printf(MSG_INFO, "PWL_AEAD: UnpDLen=%u", unpdlen);

    //  PC_VALUE 定义为 0x0041（小端序存储）
    u16 pc = PC_VALUE;

    // 按小端序写入两个字节
    WPA_PUT_LE16(pos, pc);  // 将 16 位值以小端序写入
    pos += 2;  // 移动位置指针 2 个字节

    wpa_printf(MSG_INFO, "PWL_AEAD: PC=0x%04x", pc);


    //  TODO 6. 构建BPN字段（16字节分组序号）
    u8 bpn[BPN_SIZE];

    // 写入BPN到元素
    os_memcpy(bpn,hapd->num.raw, BPN_SIZE);
    // 反转16字节数组的顺序
    for (int i = 0; i < 8; i++) {  // 只需要循环8次（16/2）
        u8 temp = bpn[i];
        bpn[i] = bpn[15 - i];
        bpn[15 - i] = temp;
    }
    os_memcpy(pos, bpn, BPN_SIZE);
    pos += BPN_SIZE;

    wpa_hexdump(MSG_INFO, "PWL_AEAD: BPN(16字节)", bpn, BPN_SIZE);


    // 7. 构建PWL_SSID元素到临时缓冲区
    u8 pwl_ssid_buf[256];
    u8 *pwl_ssid_pos = pwl_ssid_buf;
    pwl_ssid_pos = build_pwl_ssid_element(pwl_ssid_pos,decoded_fields);
    size_t pwl_ssid_len = pwl_ssid_pos - pwl_ssid_buf;

    wpa_hexdump(MSG_INFO, "PWL_AEAD: 构建的PWL_SSID元素", pwl_ssid_buf, pwl_ssid_len);

    // 8. 构建PWL_SecPara元素到临时缓冲区
    u8 pwl_secpara_buf[256];
    u8 *pwl_secpara_pos = pwl_secpara_buf;
    pwl_secpara_pos = build_pwl_secpara_element(pwl_secpara_pos,decoded_fields);
    size_t pwl_secpara_len = pwl_secpara_pos - pwl_secpara_buf;

    wpa_hexdump(MSG_INFO, "PWL_AEAD: 构建的PWL_SecPara元素", pwl_secpara_buf, pwl_secpara_len);

    // 9. 预处理MAC头
    // u8 preprocessed_mac[24];
    // preprocess_mac_header_for_beacon(mac_header, preprocessed_mac);

    // 10. 准备明文数据
    size_t plaintext_len = 0;
    u8 *plaintext = prepare_ofb_plaintext(hapd, &plaintext_len,ies_data,ies_len);
    if (!plaintext || plaintext_len == 0) {
        wpa_printf(MSG_ERROR, "PWL_AEAD: 无法准备明文数据");
        return start_pos;
    }

    wpa_hexdump(MSG_INFO, "PWL_AEAD: 准备加密的明文", plaintext, plaintext_len);


    // 11. 构造AAD
    u8 aad[1024]; // 分配足够大的缓冲区
    size_t aad_len = 0;

    if (!construct_aad_data(hapd,pwl_ssid_buf, pwl_ssid_len,
                           pwl_secpara_buf, pwl_secpara_len,
                           unpdlen, pc, bpn,
                           plaintext, plaintext_len,
                           aad, &aad_len)) {
        wpa_printf(MSG_ERROR, "PWL_AEAD: 构造AAD失败");
        os_free(plaintext);
        return start_pos;
    }

    // 12. 分配密文缓冲区
    u8 *ciphertext = os_zalloc(plaintext_len);
    u8 mic[MIC_SIZE];

    if (!ciphertext) {
        wpa_printf(MSG_ERROR, "PWL_AEAD: 无法分配密文缓冲区（%zu字节）", plaintext_len);
        os_free(plaintext);
        return start_pos;
    }

    // 13. 从decoded_fields中提取SM4密钥
    u8 sm4_key[16];
    u8 sm4_mac_key[16];

    if (decoded_fields && decoded_fields[4].value && decoded_fields[4].value_len >= 36) {
        // 从decoded_fields[4]中提取32字节密钥（跳过前4个字节的0）
        u8 full_key_buffer[32];
        os_memcpy(full_key_buffer, decoded_fields[4].value + 4, 32);

        // 前16字节作为加密密钥
        os_memcpy(sm4_key, full_key_buffer, 16);

        // 后16字节作为MAC密钥
        os_memcpy(sm4_mac_key, full_key_buffer + 16, 16);

        wpa_hexdump(MSG_INFO, "PWL_AEAD: SM4加密密钥", sm4_key, 16);
        wpa_hexdump(MSG_INFO, "PWL_AEAD: SM4 MAC密钥", sm4_mac_key, 16);
    } else {
        wpa_printf(MSG_WARNING, "PWL_AEAD: 解码字段中的密钥数据不足或为空");
        // 设置默认值
        os_memset(sm4_key, 0, 16);
        os_memset(sm4_mac_key, 0, 16);
    }


    // 14. 将 after_fixed_ies_data 添加到 AAD 前面，组成新的 AAD
    size_t new_aad_len = aad_len;
    u8 *new_aad = aad;  // 默认使用原来的 AAD

    if (after_fixed_ies_data && after_fixed_ies_len > 0) {
        new_aad_len = after_fixed_ies_len + aad_len;
        new_aad = os_malloc(new_aad_len);
        if (new_aad) {
            // 将 after_fixed_ies_data 放在前面
            os_memcpy(new_aad, after_fixed_ies_data, after_fixed_ies_len);
            // 然后添加原来的 AAD
            // os_memcpy(new_aad_fixed_ies_len, aad, aad_len);
            os_memcpy(new_aad + after_fixed_ies_len, aad, aad_len);

            wpa_printf(MSG_INFO, "PWL_AEAD: 创建新的AAD，总长度: %zu", new_aad_len);
            wpa_hexdump(MSG_INFO, "PWL_AEAD: 新的AAD（前32字节）", new_aad,
                       new_aad_len > 32 ? 32 : new_aad_len);
        } else {
            wpa_printf(MSG_ERROR, "PWL_AEAD: 无法分配新的AAD缓冲区");
            // 使用原来的AAD作为后备
            new_aad = aad;
            new_aad_len = aad_len;
        }
    }

    // 14. 执行SM4-OFB加密和CBC-MAC计算
    if (!sm4_ofb_encrypt_and_cbc_mac_pwl(sm4_key, sm4_mac_key, bpn, new_aad, new_aad_len,
                             plaintext, plaintext_len, ciphertext, mic)) {
        wpa_printf(MSG_ERROR, "PWL_AEAD: SM4加密失败");
        os_free(plaintext);
        os_free(ciphertext);
        return start_pos;
    }

    // 16. 释放 new_aad 内存（如果是新分配的）
    if (new_aad != aad) {
        os_free(new_aad);
    }

    // 15. 将密文写入PWL_AEAD元素
    os_memcpy(pos, ciphertext, plaintext_len);
    pos += plaintext_len;

    wpa_hexdump(MSG_INFO, "PWL_AEAD: 密文数据", ciphertext, plaintext_len);

    // 16. 添加MIC（认证标签）
    os_memcpy(pos, mic, MIC_SIZE);
    pos += MIC_SIZE;

    wpa_hexdump(MSG_INFO, "PWL_AEAD: MIC（16字节）", mic, MIC_SIZE);

    // 17. 计算并填写VarLen字段
    info_total_len = pos - info_start;

    *var_len_pos = (u8)info_total_len;


    // 18. 计算整个PWL_AEAD元素长度
    element_total_len = pos - start_pos;

    wpa_printf(MSG_INFO, "PWL_AEAD元素构建完成：");
    wpa_printf(MSG_INFO, "  Info长度=%zu字节（UnpDLen:2 + PC:2 + BPN:16 + 密文:%zu + MIC:16）",
               info_total_len, plaintext_len);
    wpa_printf(MSG_INFO, "  元素总长度=%zu字节（Tag:1 + VarLen:1 + Info:%zu）",
               element_total_len, info_total_len);

    // 19. 清理临时缓冲区
    os_free(plaintext);
    os_free(ciphertext);

    return pos;
}

/**
 * @brief 主函数：添加自定义供应商特定元素到信标帧
 *
 * @param hapd hostapd数据结构
 * @param tailpos tail缓冲区当前写入位置
 * @param tailend tail缓冲区结束位置
 * @param mac_header MAC头（24字节）
 * @param unpdlen 未被保护数据长度
 * @return u8* 新的tail写入位置
 */
u8 *add_custom_beacon_ie(struct hostapd_data *hapd,
                         u8 *tailpos,
                         u8 *tailend,
                         const u8 *mac_header,
                         u16 unpdlen
                         , const u8 *ies_data,
                         size_t ies_len,
                         const u8 *after_fixed_ies_data,
                         size_t after_fixed_ies_len,
                         TlvField *decoded_fields) {
    wpa_printf(MSG_INFO, "PWL_AEAD: 开始构建自定义供应商特定元素");

    u8 *element_start = tailpos; // 记录元素开始位置
    u8 *length_pos; // 长度字段位置

    // 1. 检查缓冲区空间（至少需要元素ID和长度字段）
    if (tailend - tailpos < 2) {
        wpa_printf(MSG_ERROR, "PWL_AEAD: 空间不足，无法预留元素ID和长度位置");
        return tailpos;
    }

    // 2. 写入供应商特定元素ID
    *tailpos++ = VENDOR_ELEMENT_ID;
    wpa_printf(MSG_INFO, "PWL_AEAD: 写入元素ID=0x%02x", VENDOR_ELEMENT_ID);

    // 3. 记住长度字段位置（先跳过，最后填写）
    length_pos = tailpos;
    tailpos++; // 跳过长度字节

    // 4. 写入OUI和子类型（固定值）
    if (tailend - tailpos < 4) {
        wpa_printf(MSG_ERROR, "PWL_AEAD: 空间不足，无法写入OUI和子类型");
        return element_start;
    }

    *tailpos++ = VENDOR_OUI_1;
    *tailpos++ = VENDOR_OUI_2;
    *tailpos++ = VENDOR_OUI_3;
    *tailpos++ = VENDOR_SUBTYPE;

    wpa_printf(MSG_INFO, "PWL_AEAD: 写入OUI=%02x:%02x:%02x, 子类型=0x%02x",
               VENDOR_OUI_1, VENDOR_OUI_2, VENDOR_OUI_3, VENDOR_SUBTYPE);

    // 5. 依次构建各个PWL信息元素
    u8 *pos_before_ssid = tailpos;
    tailpos = build_pwl_ssid_element(tailpos,decoded_fields);
    size_t ssid_element_len = tailpos - pos_before_ssid;

    u8 *pos_before_secpara = tailpos;
    tailpos = build_pwl_secpara_element(tailpos,decoded_fields);
    size_t secpara_element_len = tailpos - pos_before_secpara;

    u8 *pos_before_aead = tailpos;
    tailpos = build_pwl_aead_element(hapd, tailpos, mac_header, unpdlen, ies_data, ies_len, after_fixed_ies_data, after_fixed_ies_len,decoded_fields);
    size_t aead_element_len = tailpos - pos_before_aead;

    // 6. 检查缓冲区溢出
    if (tailpos > tailend) {
        wpa_printf(MSG_ERROR, "PWL_AEAD: 构建自定义元素超出缓冲区（需要%zu字节，剩余%zu字节）",
                   tailpos - element_start, tailend - element_start);
        return element_start;
    }

    // 7. 计算数据部分总长度（OUI+子类型 + 所有PWL元素）
    size_t oui_and_subtype_len = 4; // OUI(3字节) + 子类型(1字节)
    size_t total_data_len = oui_and_subtype_len + ssid_element_len + secpara_element_len + aead_element_len;

    // 8. 详细调试输出
    wpa_printf(MSG_INFO, "PWL_AEAD: 元素长度明细：");
    wpa_printf(MSG_INFO, "  OUI+子类型: %zu字节", oui_and_subtype_len);
    wpa_printf(MSG_INFO, "  PWL_SSID元素: %zu字节", ssid_element_len);
    wpa_printf(MSG_INFO, "  PWL_SecPara元素: %zu字节", secpara_element_len);
    wpa_printf(MSG_INFO, "  PWL_AEAD元素: %zu字节", aead_element_len);
    wpa_printf(MSG_INFO, "  数据部分总长度: %zu字节", total_data_len);

    // 9. 设置长度字段
    *length_pos = (u8) total_data_len;

    // 10. 计算整个供应商特定元素的总长度
    size_t total_element_len = tailpos - element_start;

    wpa_printf(MSG_INFO, "PWL_AEAD: 成功构建自定义供应商特定元素");
    wpa_printf(MSG_INFO, "  数据部分长度=%u字节，总元素长度=%zu字节",
               *length_pos, total_element_len);
    wpa_printf(MSG_INFO, "  剩余缓冲区空间=%zu字节", tailend - tailpos);

    // 11. 返回新的写入位置
    return tailpos;
}
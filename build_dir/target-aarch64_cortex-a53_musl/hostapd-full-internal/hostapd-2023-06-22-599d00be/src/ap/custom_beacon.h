#ifndef CUSTOM_BEACON_H
#define CUSTOM_BEACON_H

#include "hostapd.h"
struct hostapd_data;
u8 *add_custom_beacon_ie(struct hostapd_data *hapd,
                        u8 *tailpos,
                        u8 *tailend,
                        const u8 *mac_header,
                        u16 unpdlen,
                        const u8 *ies_data,
                        size_t ies_len,
                        const u8 *after_fixed_ies_data,
                        size_t after_fixed_ies_len,
                        TlvField *decoded_fields);


#endif /* CUSTOM_BEACON_H */

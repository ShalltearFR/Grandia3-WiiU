#pragma once
#include "g3_endian.h"

/* Return zero on success, otherwise a bit mask identifying failed tests. */
static inline unsigned g3_endian_selftest(void) {
    static const uint8_t data[] = {0xaa, 0x78, 0x56, 0x34, 0x12, 0xef, 0xcd, 0xab, 0x90, 0xbb};
    uint8_t out[10] = {0xaa,0,0,0,0,0,0,0,0,0xbb};
    unsigned failed = 0;
    if (g3_load_le16(data+1) != UINT16_C(0x5678)) failed |= 1u;
    if (g3_load_le32(data+1) != UINT32_C(0x12345678)) failed |= 2u;
    if (g3_load_le64(data+1) != UINT64_C(0x90abcdef12345678)) failed |= 4u;
    g3_store_le16(out+1, UINT16_C(0x5678));
    if (out[1] != 0x78 || out[2] != 0x56 || out[3] != 0) failed |= 8u;
    g3_store_le32(out+1, UINT32_C(0x12345678));
    for (unsigned i=1;i<5;i++) if (out[i]!=data[i]) failed |= 16u;
    if (out[5]!=0) failed |= 16u;
    g3_store_le64(out+1, UINT64_C(0x90abcdef12345678));
    for (unsigned i=0;i<10;i++) if (out[i]!=data[i]) failed |= 32u;
    return failed;
}

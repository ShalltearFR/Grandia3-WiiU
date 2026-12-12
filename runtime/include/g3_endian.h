/* Guest memory is always little-endian, independently of the host ABI. */
#pragma once
#include <stdint.h>

/* Byte accesses also support unaligned guest addresses. Compilers can combine
 * these into native loads or byte-reversed loads when alignment permits. */
static inline uint16_t g3_load_le16(const void* ptr) {
    const uint8_t* p = (const uint8_t*)ptr;
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static inline uint32_t g3_load_le32(const void* ptr) {
    const uint8_t* p = (const uint8_t*)ptr;
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline uint64_t g3_load_le64(const void* ptr) {
    const uint8_t* p = (const uint8_t*)ptr;
    return (uint64_t)g3_load_le32(p) | ((uint64_t)g3_load_le32(p + 4) << 32);
}
static inline void g3_store_le16(void* ptr, uint16_t v) {
    uint8_t* p = (uint8_t*)ptr;
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
}
static inline void g3_store_le32(void* ptr, uint32_t v) {
    uint8_t* p = (uint8_t*)ptr;
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static inline void g3_store_le64(void* ptr, uint64_t v) {
    uint8_t* p = (uint8_t*)ptr;
    g3_store_le32(p, (uint32_t)v);
    g3_store_le32(p + 4, (uint32_t)(v >> 32));
}

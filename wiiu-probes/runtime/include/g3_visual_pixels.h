#pragma once
#include <stdint.h>
/* GS numeric RGBA = 0xAABBGGRR; OSScreen expects numeric 0xRRGGBBXX.
 * Do not reinterpret bytes or rely on host byte order. */
static inline uint32_t g3_visual_rgbx(uint32_t rgba) {
    return ((rgba & 0xffu) << 24) | ((rgba & 0xff00u) << 8) |
           ((rgba & 0xff0000u) >> 8) | 0xffu;
}
/* Nearest-neighbor source coordinate for bounded nonzero dimensions. */
static inline unsigned g3_visual_coord(unsigned i,unsigned src,unsigned dst) {
    if (src == 0 || src == 1) return 0; /* Atelier SINGLE */
    if (i<dst && src==dst) return i; /* Atelier IDENTITY */
    return dst && i<dst ? (unsigned)(((uint64_t)i*src+src/2u)/dst) : 0;
}

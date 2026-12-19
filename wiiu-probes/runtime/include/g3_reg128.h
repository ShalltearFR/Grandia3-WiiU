/* Portable reference for the PS2 EE integer register layout.
 * Byte 0 is the least-significant guest byte on every host. No native union
 * aliasing, vector ISA, or 128-bit compiler integer type is required.
 * Lane indices must be in range: 0..15, 0..7, 0..3, 0..1 respectively.
 * This type does not yet replace EEContext::r in the shared runtime. */
#pragma once
#include "g3_endian.h"

typedef struct g3_reg128 {
    uint8_t bytes[16];
} __attribute__((aligned(16))) g3_reg128;

static inline g3_reg128 g3_r128_load(const void* ptr) {
    const uint8_t* p = (const uint8_t*)ptr;
    g3_reg128 r;
    for (unsigned i = 0; i < 16; ++i) r.bytes[i] = p[i];
    return r;
}
static inline void g3_r128_store(void* ptr, g3_reg128 r) {
    uint8_t* p = (uint8_t*)ptr;
    for (unsigned i = 0; i < 16; ++i) p[i] = r.bytes[i];
}
static inline uint8_t g3_r128_get8(g3_reg128 r, unsigned i) { return r.bytes[i]; }
static inline uint16_t g3_r128_get16(g3_reg128 r, unsigned i) { return g3_load_le16(r.bytes + i*2); }
static inline uint32_t g3_r128_get32(g3_reg128 r, unsigned i) { return g3_load_le32(r.bytes + i*4); }
static inline uint64_t g3_r128_get64(g3_reg128 r, unsigned i) { return g3_load_le64(r.bytes + i*8); }
static inline void g3_r128_set8(g3_reg128* r, unsigned i, uint8_t v) { r->bytes[i] = v; }
static inline void g3_r128_set16(g3_reg128* r, unsigned i, uint16_t v) { g3_store_le16(r->bytes + i*2, v); }
static inline void g3_r128_set32(g3_reg128* r, unsigned i, uint32_t v) { g3_store_le32(r->bytes + i*4, v); }
static inline void g3_r128_set64(g3_reg128* r, unsigned i, uint64_t v) { g3_store_le64(r->bytes + i*8, v); }

/* MMI integer operations: exact wraparound per lane, no carry between lanes.
 * Operands are passed by value so destination/source aliasing is safe. */
#define G3_R128_BINOP(name, width, count, type, expression) \
static inline g3_reg128 g3_r128_##name(g3_reg128 a, g3_reg128 b) { \
    g3_reg128 r; \
    for (unsigned i = 0; i < count; ++i) { \
        const type x = g3_r128_get##width(a, i), y = g3_r128_get##width(b, i); \
        g3_r128_set##width(&r, i, (type)(expression)); \
    } \
    return r; \
}
G3_R128_BINOP(paddb, 8, 16, uint8_t, x+y)
G3_R128_BINOP(psubb, 8, 16, uint8_t, x-y)
G3_R128_BINOP(paddh, 16, 8, uint16_t, x+y)
G3_R128_BINOP(psubh, 16, 8, uint16_t, x-y)
G3_R128_BINOP(paddw, 32, 4, uint32_t, x+y)
G3_R128_BINOP(psubw, 32, 4, uint32_t, x-y)
/* Unsigned saturating MMI1 arithmetic, independent of host byte order. */
G3_R128_BINOP(padduw, 32, 4, uint32_t, y > UINT32_MAX-x ? UINT32_MAX : x+y)
G3_R128_BINOP(psubuw, 32, 4, uint32_t, x < y ? 0u : x-y)
G3_R128_BINOP(padduh, 16, 8, uint16_t, (uint32_t)x+y > UINT16_MAX ? UINT16_MAX : x+y)
G3_R128_BINOP(psubuh, 16, 8, uint16_t, x < y ? 0 : x-y)
G3_R128_BINOP(paddub, 8, 16, uint8_t, (unsigned)x+y > UINT8_MAX ? UINT8_MAX : x+y)
G3_R128_BINOP(psubub, 8, 16, uint8_t, x < y ? 0 : x-y)
G3_R128_BINOP(pand, 32, 4, uint32_t, x&y)
G3_R128_BINOP(por, 32, 4, uint32_t, x|y)
G3_R128_BINOP(pxor, 32, 4, uint32_t, x^y)
G3_R128_BINOP(pnor, 32, 4, uint32_t, ~(x|y))
G3_R128_BINOP(pceqb, 8, 16, uint8_t, x==y ? UINT8_MAX : 0)
G3_R128_BINOP(pceqh, 16, 8, uint16_t, x==y ? UINT16_MAX : 0)
G3_R128_BINOP(pceqw, 32, 4, uint32_t, x==y ? UINT32_MAX : 0)
G3_R128_BINOP(pcgtb, 8, 16, uint8_t, (int8_t)x > (int8_t)y ? UINT8_MAX : 0)
G3_R128_BINOP(pcgth, 16, 8, uint16_t, (int16_t)x > (int16_t)y ? UINT16_MAX : 0)
G3_R128_BINOP(pmaxh, 16, 8, uint16_t, (int16_t)x > (int16_t)y ? x : y)
G3_R128_BINOP(pminh, 16, 8, uint16_t, (int16_t)x < (int16_t)y ? x : y)
G3_R128_BINOP(pcgtw, 32, 4, uint32_t, (int32_t)x > (int32_t)y ? UINT32_MAX : 0)
G3_R128_BINOP(pmaxw, 32, 4, uint32_t, (int32_t)x > (int32_t)y ? x : y)
G3_R128_BINOP(pminw, 32, 4, uint32_t, (int32_t)x < (int32_t)y ? x : y)
#undef G3_R128_BINOP

/* Packed immediate shifts. Arithmetic right shift is expressed in unsigned
 * terms so sign extension is independent of host integer conventions. */
static inline g3_reg128 g3_r128_shift(g3_reg128 t, unsigned width, unsigned mode, unsigned sa) {
    g3_reg128 r;
    sa &= width-1u;
    const uint32_t mask=width==16u?UINT32_C(0xffff):UINT32_MAX;
    const uint32_t sign=UINT32_C(1)<<(width-1u);
    for (unsigned i=0; i<128u/width; ++i) {
        uint32_t v=width==16u?g3_r128_get16(t,i):g3_r128_get32(t,i);
        uint32_t out;
        if(mode==0u)out=(v<<sa)&mask;
        else {
            out=v>>sa;
            if(mode==2u&&sa&&(v&sign))out|=mask^(mask>>sa);
        }
        if(width==16u)g3_r128_set16(&r,i,(uint16_t)out);
        else g3_r128_set32(&r,i,out);
    }
    return r;
}

/* QFSRV uses the guest byte-alignment register SA (0..15), not the
 * instruction's subopcode. Low bytes come from RT, then RS. */
static inline g3_reg128 g3_r128_qfsrv(g3_reg128 s, g3_reg128 t, unsigned sa) {
    g3_reg128 r;
    sa &= 15u;
    for (unsigned i=0; i<16; ++i) {
        unsigned j=i+sa;
        r.bytes[i]=j<16u?t.bytes[j]:s.bytes[j-16u];
    }
    return r;
}

static inline g3_reg128 g3_r128_pextlb(g3_reg128 s, g3_reg128 t) {
    g3_reg128 r;
    for (unsigned i=0; i<8; ++i) { r.bytes[2*i]=t.bytes[i]; r.bytes[2*i+1]=s.bytes[i]; }
    return r;
}
static inline g3_reg128 g3_r128_pcpyld(g3_reg128 s, g3_reg128 t) {
    g3_reg128 r;
    g3_r128_set64(&r, 0, g3_r128_get64(t,0));
    g3_r128_set64(&r, 1, g3_r128_get64(s,0));
    return r;
}

/* Upper-doubleword copy and halfword broadcast, matching upstream ee_recomp.h. */
static inline g3_reg128 g3_r128_pcpyud(g3_reg128 s, g3_reg128 t) {
    g3_reg128 r;
    g3_r128_set64(&r, 0, g3_r128_get64(s, 1));
    g3_r128_set64(&r, 1, g3_r128_get64(t, 1));
    return r;
}
static inline g3_reg128 g3_r128_pcpyh(g3_reg128 s, g3_reg128 t) {
    (void)s;
    g3_reg128 r;
    for (unsigned i = 0; i < 8; ++i)
        g3_r128_set16(&r, i, g3_r128_get16(t, i < 4 ? 0 : 4));
    return r;
}
/* Lane permutations read from the original RT value even when RD aliases RT.
 * These maps use architectural lane order, not the host's byte order. */
#define G3_R128_PERMUTE(name, width, count, ...) \
static inline g3_reg128 g3_r128_##name(g3_reg128 s, g3_reg128 t) { \
    (void)s; \
    const unsigned lanes[count]={__VA_ARGS__}; \
    g3_reg128 r; \
    for (unsigned i=0;i<count;++i) \
        g3_r128_set##width(&r,i,g3_r128_get##width(t,lanes[i])); \
    return r; \
}
G3_R128_PERMUTE(prot3w,32,4,1,2,0,3)
G3_R128_PERMUTE(pexew,32,4,2,1,0,3)
G3_R128_PERMUTE(pexcw,32,4,0,2,1,3)
G3_R128_PERMUTE(pexeh,16,8,2,1,0,3,6,5,4,7)
G3_R128_PERMUTE(prevh,16,8,3,2,1,0,7,6,5,4)
G3_R128_PERMUTE(pexch,16,8,0,2,1,3,4,6,5,7)
#undef G3_R128_PERMUTE
/* Interleave lower/upper halves, or pack even lanes. Guest lane zero is
 * always the least-significant lane, including on big-endian Wii U. */
#define G3_R128_INTERLEAVE(name, width, half, start) \
static inline g3_reg128 g3_r128_##name(g3_reg128 s, g3_reg128 t) { \
    g3_reg128 r; \
    for (unsigned i = 0; i < half; ++i) { \
        g3_r128_set##width(&r, 2*i, g3_r128_get##width(t, (start)+i)); \
        g3_r128_set##width(&r, 2*i+1, g3_r128_get##width(s, (start)+i)); \
    } \
    return r; \
}
G3_R128_INTERLEAVE(pextlh, 16, 4, 0)
G3_R128_INTERLEAVE(pextlw, 32, 2, 0)
G3_R128_INTERLEAVE(pextub, 8, 8, 8)
G3_R128_INTERLEAVE(pextuh, 16, 4, 4)
G3_R128_INTERLEAVE(pextuw, 32, 2, 2)
#undef G3_R128_INTERLEAVE
/* PINTEH interleaves the even halfwords of RT and RS, in guest lane order. */
static inline g3_reg128 g3_r128_pinteh(g3_reg128 s, g3_reg128 t) {
    g3_reg128 r;
    for (unsigned i=0; i<4; ++i) {
        g3_r128_set16(&r, 2*i, g3_r128_get16(t, 2*i));
        g3_r128_set16(&r, 2*i+1, g3_r128_get16(s, 2*i));
    }
    return r;
}
#define G3_R128_PACK(name, width, half) \
static inline g3_reg128 g3_r128_##name(g3_reg128 s, g3_reg128 t) { \
    g3_reg128 r; \
    for (unsigned i = 0; i < half; ++i) { \
        g3_r128_set##width(&r, i, g3_r128_get##width(t, 2*i)); \
        g3_r128_set##width(&r, half+i, g3_r128_get##width(s, 2*i)); \
    } \
    return r; \
}
G3_R128_PACK(ppacb, 8, 8)
G3_R128_PACK(ppach, 16, 4)
G3_R128_PACK(ppacw, 32, 2)
#undef G3_R128_PACK

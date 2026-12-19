/* Experimental portable EE integer subset. Only the synthetic diagnostic uses
 * this interface. The full runtime still uses ee_recomp.h; unsupported
 * instructions deliberately have no implementation here. */
#pragma once
#include "g3_reg128.h"

typedef g3_reg128 r128;
typedef union g3_fpr32 { float f; uint32_t u; int32_t s; } g3_fpr32;
typedef struct g3_vf128 { uint32_t u[4]; } g3_vf128;
typedef struct EEContext {
    r128 r[32];
    r128 scratch;
    g3_fpr32 fpr[32];
    float facc;
    uint32_t fcond;
    g3_vf128 vf[32], vacc;
    uint16_t vi[16];
    float vq, vI;
    unsigned flow_loops, flow_limit_hit; /* diagnostic only */
} EEContext;

/* The diagnostic supplies bounds-checked guest RAM. LQ/SQ align addresses
 * down to a 16-byte boundary, just like the normal EE runtime. */
void ee_rd128(uint32_t address, r128* out);
void ee_wr128(uint32_t address, const r128* value);

/* Scalar diagnostic accessors. Scalar writes modify only the low 64 bits;
 * the high half belongs to the guest register and must remain unchanged.
 * Signed conversions use the two's-complement GCC/Clang target convention. */
static inline uint64_t g3_ee_get_u64(const EEContext* c, unsigned reg) {
    return reg ? g3_r128_get64(c->r[reg], 0) : 0;
}
static inline int64_t g3_ee_get_s64(const EEContext* c, unsigned reg) {
    return (int64_t)g3_ee_get_u64(c, reg);
}
static inline uint32_t g3_ee_get_u32(const EEContext* c, unsigned reg) {
    return (uint32_t)g3_ee_get_u64(c, reg);
}
static inline int32_t g3_ee_get_s32(const EEContext* c, unsigned reg) {
    return (int32_t)g3_ee_get_u32(c, reg);
}
static inline void g3_ee_set_u64(EEContext* c, unsigned reg, uint64_t value) {
    if (reg) g3_r128_set64(&c->r[reg], 0, value);
}

/* Diagnostic RAM interface only; real EE MMIO/DMA is not implemented here. */
uint8_t ee_rd8(uint32_t address);
uint16_t ee_rd16(uint32_t address);
uint32_t ee_rd32(uint32_t address);
uint64_t ee_rd64(uint32_t address);
void ee_wr8(uint32_t address, uint8_t value);
void ee_wr16(uint32_t address, uint16_t value);
void ee_wr32(uint32_t address, uint32_t value);
void ee_wr64(uint32_t address, uint64_t value);

/* Same signature as the existing generated-code MMI helpers. Register zero
 * is read as zero and cannot be written; inputs are copied before assignment. */
static inline r128 g3_ee_read_reg(const EEContext* c, unsigned index) {
    const r128 zero = {{0}};
    return index ? c->r[index] : zero;
}
#define G3_EE_MMI(name) \
static inline void mmi_##name(EEContext* c, int rd, int rs, int rt, int sa) { \
    (void)sa; \
    r128 result = g3_r128_##name(g3_ee_read_reg(c, (unsigned)rs), \
                                g3_ee_read_reg(c, (unsigned)rt)); \
    if (rd) c->r[rd] = result; else c->scratch = result; \
}
G3_EE_MMI(paddb)
G3_EE_MMI(psubb)
G3_EE_MMI(paddh)
G3_EE_MMI(psubh)
G3_EE_MMI(paddw)
G3_EE_MMI(psubw)
G3_EE_MMI(padduw)
G3_EE_MMI(psubuw)
G3_EE_MMI(padduh)
G3_EE_MMI(psubuh)
G3_EE_MMI(paddub)
G3_EE_MMI(psubub)
G3_EE_MMI(pand)
G3_EE_MMI(por)
G3_EE_MMI(pxor)
G3_EE_MMI(pnor)
G3_EE_MMI(pceqb)
G3_EE_MMI(pceqh)
G3_EE_MMI(pceqw)
G3_EE_MMI(pextlb)
G3_EE_MMI(pcpyld)
G3_EE_MMI(pcpyud)
G3_EE_MMI(pcpyh)
G3_EE_MMI(pcgtw)
G3_EE_MMI(pmaxw)
G3_EE_MMI(pcgth)
G3_EE_MMI(pmaxh)
G3_EE_MMI(pcgtb)
G3_EE_MMI(pminw)
G3_EE_MMI(pminh)
G3_EE_MMI(pextlw)
G3_EE_MMI(pextlh)
G3_EE_MMI(pinteh)
G3_EE_MMI(pextuw)
G3_EE_MMI(pextuh)
G3_EE_MMI(pextub)
G3_EE_MMI(ppacw)
G3_EE_MMI(ppach)
G3_EE_MMI(ppacb)
G3_EE_MMI(prot3w)
G3_EE_MMI(pexew)
G3_EE_MMI(pexcw)
G3_EE_MMI(pexeh)
G3_EE_MMI(prevh)
G3_EE_MMI(pexch)
#undef G3_EE_MMI

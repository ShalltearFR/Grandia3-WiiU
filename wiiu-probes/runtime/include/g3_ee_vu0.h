/* Portable VU0 macro-mode diagnostic helpers. Match the upstream arithmetic
 * policy, not hardware timing or full PS2 floating-point/flag behavior. */
#pragma once
#include "g3_ee_portable.h"
#include "g3_ee_fpu.h"

/* Each lane contains native binary32 bits. Cross-width accesses and guest RAM
 * transfers must use explicit conversions rather than aliasing a GPR. */
static inline float g3_vu_lane(g3_vf128 v, unsigned lane) {
    return fpu_in(g3_fpu_from_bits(v.u[lane]));
}
#define G3_VU_WRITE(name, expr) \
static inline void vu0_##name(EEContext* c, int dest, int fd, int fs, int ft) { \
    if (!fd) return; \
    const g3_vf128 s = c->vf[fs], t = c->vf[ft]; (void)t; \
    g3_vf128 r = c->vf[fd]; \
    for (unsigned k = 0; k < 4; ++k) if (dest & (8 >> k)) { \
        const float a = g3_vu_lane(s, k); \
        const float b = g3_vu_lane(t, k); (void)b; \
        r.u[k] = g3_fpu_bits(fpu_clamp(expr)); \
    } \
    c->vf[fd] = r; \
}
G3_VU_WRITE(vadd, a+b)
G3_VU_WRITE(vsub, a-b)
G3_VU_WRITE(vmul, a*b)
G3_VU_WRITE(vmax, a>b?a:b)
G3_VU_WRITE(vmini, a<b?a:b)
G3_VU_WRITE(vmadd, g3_vu_lane(c->vacc,k)+a*b)
G3_VU_WRITE(vmsub, g3_vu_lane(c->vacc,k)-a*b)
G3_VU_WRITE(vaddq, a+fpu_in(c->vq))
G3_VU_WRITE(vmulq, a*fpu_in(c->vq))
G3_VU_WRITE(vmuli, a*fpu_in(c->vI))
#undef G3_VU_WRITE
#define G3_VU_BC(name, expr) \
static inline void vu0_##name(EEContext* c, int dest, int fd, int fs, int ft, int bc) { \
    if (!fd) return; \
    const g3_vf128 s = c->vf[fs]; const float b = g3_vu_lane(c->vf[ft], (unsigned)bc); \
    g3_vf128 r = c->vf[fd]; \
    for (unsigned k = 0; k < 4; ++k) if (dest & (8 >> k)) { \
        const float a = g3_vu_lane(s, k); r.u[k] = g3_fpu_bits(fpu_clamp(expr)); \
    } \
    c->vf[fd] = r; \
}
G3_VU_BC(vaddbc, a+b)
G3_VU_BC(vmulbc, a*b)
G3_VU_BC(vmaddbc, g3_vu_lane(c->vacc,k)+a*b)
G3_VU_BC(vsubbc, a-b)
G3_VU_BC(vmsubbc, g3_vu_lane(c->vacc,k)-a*b)
G3_VU_BC(vmaxbc, a>b?a:b)
G3_VU_BC(vminibc, a<b?a:b)
#undef G3_VU_BC
/* Accumulator broadcast forms update selected lanes, never the encoded FD. */
#define G3_VU_ACC_BC(name, expr) \
static inline void vu0_##name(EEContext* c,int dest,int fd,int fs,int ft,int bc) { \
    (void)fd; const g3_vf128 s=c->vf[fs]; const float b=g3_vu_lane(c->vf[ft],(unsigned)bc); \
    for(unsigned k=0;k<4;++k) if(dest&(8>>k)) { \
        const float a=g3_vu_lane(s,k); c->vacc.u[k]=g3_fpu_bits(fpu_clamp(expr)); \
    } \
}
G3_VU_ACC_BC(vaddabc, a+b)
G3_VU_ACC_BC(vsubabc, a-b)
G3_VU_ACC_BC(vmsubabc, g3_vu_lane(c->vacc,k)-a*b)
G3_VU_ACC_BC(vmulabc, a*b)
G3_VU_ACC_BC(vmaddabc, g3_vu_lane(c->vacc,k)+a*b)
#undef G3_VU_ACC_BC
static inline void vu0_vmula(EEContext* c, int dest, int fd, int fs, int ft) {
    (void)fd;
    for (unsigned k=0;k<4;++k) if (dest & (8 >> k))
        c->vacc.u[k] = g3_fpu_bits(fpu_clamp(g3_vu_lane(c->vf[fs], k)*g3_vu_lane(c->vf[ft],k)));
}
/* Accumulator vector forms: read the old ACC lane before replacing it. */
#define G3_VU_ACC(name, expr) \
static inline void vu0_##name(EEContext* c,int dest,int fd,int fs,int ft) { \
    (void)fd; const g3_vf128 s=c->vf[fs], t=c->vf[ft]; \
    for (unsigned k=0;k<4;++k) if (dest&(8>>k)) { \
        const float a=g3_vu_lane(s,k), b=g3_vu_lane(t,k); \
        c->vacc.u[k]=g3_fpu_bits(fpu_clamp(expr)); \
    } \
}
G3_VU_ACC(vadda, a+b)
G3_VU_ACC(vsuba, a-b)
G3_VU_ACC(vmadda, g3_vu_lane(c->vacc,k)+a*b)
G3_VU_ACC(vmsuba, g3_vu_lane(c->vacc,k)-a*b)
#undef G3_VU_ACC
/* Outer-product pair: VOPMULA writes ACC.xyz and VOPMSUB writes VF.xyz.
 * Match the existing Open Skies fixed-XYZ policy; W and VF0 are preserved.
 * Copy operands first so FD may alias either source. */
static inline void vu0_vopmula(EEContext* c,int dest,int fd,int fs,int ft) {
    (void)dest; (void)fd;
    const g3_vf128 s=c->vf[fs], t=c->vf[ft];
    for (unsigned k=0;k<3;++k)
        c->vacc.u[k]=g3_fpu_bits(fpu_clamp(g3_vu_lane(s,(k+1)%3)*g3_vu_lane(t,(k+2)%3)));
}
static inline void vu0_vopmsub(EEContext* c,int dest,int fd,int fs,int ft) {
    (void)dest;
    if (!fd) return;
    const g3_vf128 s=c->vf[fs], t=c->vf[ft];
    g3_vf128 r=c->vf[fd];
    for (unsigned k=0;k<3;++k)
        r.u[k]=g3_fpu_bits(fpu_clamp(g3_vu_lane(c->vacc,k)-g3_vu_lane(s,(k+1)%3)*g3_vu_lane(t,(k+2)%3)));
    c->vf[fd]=r;
}
static inline void vu0_vmove(EEContext* c, int dest, int fd, int fs, int ft) {
    (void)fd;
    if (!ft) return;
    const g3_vf128 s = c->vf[fs];
    for (unsigned k=0;k<4;++k) if (dest & (8 >> k)) c->vf[ft].u[k]=s.u[k];
}
static inline void vu0_vmr32(EEContext* c, int dest, int fd, int fs, int ft) {
    (void)fd;
    if (!ft) return;
    const g3_vf128 s = c->vf[fs];
    for (unsigned k=0;k<4;++k) if (dest & (8 >> k)) c->vf[ft].u[k]=s.u[(k+1)&3];
}
static inline void vu0_vdiv(EEContext* c,int fs,int fsf,int ft,int ftf) {
    c->vq=fpu_div(c,g3_fpu_from_bits(c->vf[fs].u[fsf]),g3_fpu_from_bits(c->vf[ft].u[ftf]));
}
/* Q is produced synchronously in this model; VWAITQ needs no additional work.
 * This follows the portable FPU policy, not hardware latency or status flags. */
static inline void vu0_vsqrt(EEContext* c,int fs,int fsf,int ft,int ftf) {
    (void)fs; (void)fsf;
    c->vq=fpu_sqrt(c,g3_fpu_from_bits(c->vf[ft].u[ftf]));
}
static inline void vu0_vrsqrt(EEContext* c,int fs,int fsf,int ft,int ftf) {
    c->vq=fpu_rsqrt(c,g3_fpu_from_bits(c->vf[fs].u[fsf]),g3_fpu_from_bits(c->vf[ft].u[ftf]));
}
#define G3_VI(name, expr) \
static inline void vu0_##name(EEContext* c,int id,int is,int it) { \
    if (id) c->vi[id]=(uint16_t)(expr); \
}
G3_VI(viadd, (uint32_t)c->vi[is]+c->vi[it])
G3_VI(visub, (uint32_t)c->vi[is]-c->vi[it])
G3_VI(viand, c->vi[is]&c->vi[it])
G3_VI(vior, c->vi[is]|c->vi[it])
#undef G3_VI
static inline void vu0_viaddi(EEContext* c,int it,int is,int imm) {
    if (it) c->vi[it]=(uint16_t)((int32_t)c->vi[is]+imm);
}

/* Macro-mode conversions use FT as destination, including in-place aliases. */
static inline void g3_vu_convert(EEContext *c,unsigned dest,unsigned fs,unsigned ft,unsigned frac,int to_int) {
    if (!ft) return;
    const g3_vf128 src=c->vf[fs];
    const float scale=(float)(1u<<frac);
    for (unsigned k=0;k<4;++k) if (dest&(8u>>k)) {
        c->vf[ft].u[k]=to_int ? (uint32_t)fpu_cvtw(g3_vu_lane(src,k)*scale) :
            g3_fpu_bits((float)(int32_t)src.u[k]*(1.0f/scale));
    }
}
static inline void g3_vu_abs(EEContext *c,unsigned dest,unsigned fs,unsigned ft) {
    if (!ft) return;
    const g3_vf128 src=c->vf[fs];
    for (unsigned k=0;k<4;++k) if (dest&(8u>>k))
        c->vf[ft].u[k]=g3_fpu_bits(g3_vu_lane(src,k))&0x7fffffffu;
}

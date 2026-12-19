/* Diagnostic VU0 RAM and raw-bit COP2 transfers. Guest bytes are little-endian;
 * native vector lanes are uint32_t values, never reinterpreted as a GPR. */
#pragma once
#include "g3_ee_vu0.h"

extern uint8_t g3_vu0_mem[4096];
static inline unsigned g3_vu0_offset(uint16_t index) {
    return ((unsigned)index & 255u) * 16u;
}
static inline void g3_vu0_load(EEContext* c, int dest, int ft, int is) {
    if (!ft) return;
    const unsigned offset = g3_vu0_offset(c->vi[is]);
    for (unsigned k=0;k<4;++k) if (dest & (8 >> k))
        c->vf[ft].u[k] = g3_load_le32(g3_vu0_mem+offset+4*k);
}
static inline void g3_vu0_store(EEContext* c, int dest, int fs, int it) {
    const unsigned offset = g3_vu0_offset(c->vi[it]);
    for (unsigned k=0;k<4;++k) if (dest & (8 >> k))
        g3_store_le32(g3_vu0_mem+offset+4*k,c->vf[fs].u[k]);
}
static inline void vu0_vlqi(EEContext* c,int dest,int ft,int is) {
    g3_vu0_load(c,dest,ft,is);
    if (is) c->vi[is]=(uint16_t)(c->vi[is]+1u);
}
static inline void vu0_vlqd(EEContext* c,int dest,int ft,int is) {
    if (is) c->vi[is]=(uint16_t)(c->vi[is]-1u);
    g3_vu0_load(c,dest,ft,is);
}
static inline void vu0_vsqi(EEContext* c,int dest,int fs,int it) {
    g3_vu0_store(c,dest,fs,it);
    if (it) c->vi[it]=(uint16_t)(c->vi[it]+1u);
}
static inline void vu0_vsqd(EEContext* c,int dest,int fs,int it) {
    if (it) c->vi[it]=(uint16_t)(c->vi[it]-1u);
    g3_vu0_store(c,dest,fs,it);
}
static inline void vu0_vilwr(EEContext* c,int dest,int it,int is) {
    /* The fixture only emits valid single-component masks. */
    const unsigned k=(dest&8)?0:(dest&4)?1:(dest&2)?2:3;
    if (it) c->vi[it]=(uint16_t)g3_load_le32(g3_vu0_mem+g3_vu0_offset(c->vi[is])+4*k);
}
static inline void vu0_viswr(EEContext* c,int dest,int it,int is) {
    const unsigned offset=g3_vu0_offset(c->vi[is]);
    for (unsigned k=0;k<4;++k) if (dest & (8 >> k))
        g3_store_le32(g3_vu0_mem+offset+4*k,c->vi[it]);
}
static inline void vu0_vmtir(EEContext* c,int it,int fs,int fsf) {
    if (it) c->vi[it]=(uint16_t)c->vf[fs].u[fsf];
}
static inline void vu0_vmfir(EEContext* c,int dest,int ft,int is) {
    const uint32_t value=(uint32_t)(int32_t)(int16_t)c->vi[is];
    if (ft) for (unsigned k=0;k<4;++k) if (dest & (8 >> k)) c->vf[ft].u[k]=value;
}
static inline r128 g3_vf_to_gpr(g3_vf128 v) {
    r128 r;
    for (unsigned k=0;k<4;++k) g3_r128_set32(&r,k,v.u[k]);
    return r;
}
static inline g3_vf128 g3_gpr_to_vf(r128 r) {
    g3_vf128 v;
    for (unsigned k=0;k<4;++k) v.u[k]=g3_r128_get32(r,k);
    return v;
}
static inline void g3_qmfc2(EEContext* c,unsigned rt,unsigned fs) {
    if (rt) c->r[rt]=g3_vf_to_gpr(c->vf[fs]);
}
static inline void g3_qmtc2(EEContext* c,unsigned rt,unsigned fs) {
    if (fs) c->vf[fs]=g3_gpr_to_vf(g3_ee_read_reg(c,rt));
}
static inline void g3_lqc2(EEContext* c,unsigned ft,uint32_t address) {
    r128 r;
    ee_rd128(address,&r);
    if (ft) c->vf[ft]=g3_gpr_to_vf(r); else c->scratch=r;
}
static inline void g3_sqc2(EEContext* c,unsigned ft,uint32_t address) {
    const r128 r=g3_vf_to_gpr(c->vf[ft]);
    ee_wr128(address,&r);
}

/* Independent byte oracle for VU0 local memory and COP2 register transfers. */
#include "g3_ee_vu0_mem.h"
#include "ee_vu0_mem_cases.h"
#include <string.h>

uint8_t g3_vu0_mem[4096];
static uint8_t expected_mem[4096];
static uint32_t rng(uint32_t* s) { *s=*s*1664525u+1013904223u; return *s; }
static uint32_t read_word(const uint8_t* b) {
    uint32_t v=0;
    for (unsigned j=0;j<4;++j) v|=(uint32_t)b[j]<<(8*j);
    return v;
}
static void write_word(uint8_t* b,uint32_t v) {
    for (unsigned j=0;j<4;++j) b[j]=(uint8_t)(v>>(8*j));
}
static unsigned run_case(unsigned id,unsigned sample) {
    static const uint16_t indices[]={0,1,254,255,256,257,32768,65534,65535,0x1234,0x7fff,0x8001};
    EEContext c={0}, expected;
    uint8_t main_ram[128];
    uint32_t state=0x9b2b32d1u+sample*977u+id*131u;
    for (unsigned i=0;i<sizeof g3_vu0_mem;++i) g3_vu0_mem[i]=(uint8_t)(rng(&state)>>24);
    memcpy(expected_mem,g3_vu0_mem,sizeof expected_mem);
    for (unsigned i=0;i<sizeof main_ram;++i) {
        main_ram[i]=(uint8_t)(rng(&state)>>24);
        ee_wr8(i,main_ram[i]);
    }
    for (unsigned r=0;r<32;++r) for (unsigned k=0;k<4;++k) {
        uint32_t v=rng(&state);
        c.vf[r].u[k]=r?v:(k==3?0x3f800000u:0);
        write_word(c.r[r].bytes+4*k,r?rng(&state):0);
    }
    /* Preserve raw Inf/NaN, signed-zero and subnormal bits in transfers. */
    if (sample==0) {
        c.vf[1].u[0]=0x7fc12345u; c.vf[1].u[1]=0x80000000u;
        c.vf[1].u[2]=1u; c.vf[1].u[3]=0xff800000u;
        for (unsigned k=0;k<4;++k) write_word(c.r[2].bytes+4*k,c.vf[1].u[k]);
    }
    c.vi[1]=indices[sample]; c.vi[2]=indices[(sample+5)%12];
    for (unsigned r=3;r<16;++r) c.vi[r]=(uint16_t)rng(&state);
    write_word(c.r[5].bytes,16+sample*8);
    c.fpr[4].u=0x12345678u; c.fcond=1; c.facc=6.0f; c.vq=2.0f; c.vI=-3.0f;
    c.vacc.u[2]=0x41200000u;
    for (unsigned k=0;k<16;++k) c.scratch.bytes[k]=(uint8_t)(rng(&state)>>24);
    expected=c;
    uint32_t w=g3_vu0_mem_words[id];
    unsigned opc=w>>26, rs=(w>>21)&31, ft=(w>>16)&31, fs=(w>>11)&31;
    unsigned mask=rs&15;
    if (opc==18 && (rs&16)) {
        const unsigned idx=(w&3)|((w>>4)&0x7c);
        if (idx>=0x34 && idx<=0x37) {
            unsigned store=idx&1, pre=idx>=0x36;
            unsigned vr=store?fs:ft, ir=store?ft:fs;
            unsigned a=c.vi[ir];
            if (ir && pre) a=(a+65535u)%65536u;
            const unsigned off=(a%256u)*16u;
            for (unsigned k=0;k<4;++k) if (mask&(8u>>k)) {
                if (store) write_word(expected_mem+off+4*k,c.vf[vr].u[k]);
                else if (vr) expected.vf[vr].u[k]=read_word(expected_mem+off+4*k);
            }
            if (ir) expected.vi[ir]=(uint16_t)(pre?a:a+1u);
        } else if (idx==0x3e || idx==0x3f) {
            const unsigned off=(c.vi[fs]%256u)*16u;
            for (unsigned k=0;k<4;++k) if (mask&(8u>>k)) {
                if (idx==0x3e) { if (ft) expected.vi[ft]=(uint16_t)read_word(expected_mem+off+4*k); }
                else write_word(expected_mem+off+4*k,c.vi[ft]);
            }
        } else if (idx==0x3c) {
            if (ft) expected.vi[ft]=(uint16_t)c.vf[fs].u[mask&3];
        } else if (idx==0x3d) {
            uint32_t value=c.vi[fs];
            if (value&0x8000u) value|=0xffff0000u;
            for (unsigned k=0;k<4;++k) if (ft && (mask&(8u>>k))) expected.vf[ft].u[k]=value;
        } else return 32;
    } else if (opc==18) {
        if (rs==1) {
            if (ft) for(unsigned k=0;k<4;++k) write_word(expected.r[ft].bytes+4*k,c.vf[fs].u[k]);
        } else if (rs==5) {
            if (fs) for(unsigned k=0;k<4;++k) expected.vf[fs].u[k]=read_word(c.r[ft].bytes+4*k);
        } else return 32;
    } else if (opc==54 || opc==62) {
        unsigned off=(read_word(c.r[rs].bytes)+(uint32_t)(int32_t)(int16_t)w)&~15u;
        if (off>112u) return 32;
        for (unsigned k=0;k<4;++k) {
            if (opc==62) write_word(main_ram+off+4*k,c.vf[ft].u[k]);
            else if (ft) expected.vf[ft].u[k]=read_word(main_ram+off+4*k);
            else write_word(expected.scratch.bytes+4*k,read_word(main_ram+off+4*k));
        }
    } else return 32;
    g3_ee_vu0_mem_generated(&c,id);
    unsigned fail=0;
    if (memcmp(c.vf,expected.vf,sizeof c.vf)) fail|=1;
    if (memcmp(c.vi,expected.vi,sizeof c.vi)) fail|=2;
    if (memcmp(c.r,expected.r,sizeof c.r)||memcmp(&c.scratch,&expected.scratch,sizeof c.scratch)) fail|=4;
    if (memcmp(g3_vu0_mem,expected_mem,sizeof expected_mem)) fail|=8;
    for (unsigned i=0;i<sizeof main_ram;++i) if(ee_rd8(i)!=main_ram[i]) fail|=16;
    if (memcmp(c.fpr,expected.fpr,sizeof c.fpr)||memcmp(&c.vacc,&expected.vacc,sizeof c.vacc)||
        c.fcond!=expected.fcond||c.facc!=expected.facc||c.vq!=expected.vq||c.vI!=expected.vI||
        c.flow_loops!=expected.flow_loops||c.flow_limit_hit!=expected.flow_limit_hit) fail|=64;
    return fail;
}
unsigned g3_ee_vu0_mem_selftest(void) {
    unsigned fail=0;
    for(unsigned id=0;id<G3_VU0_MEM_COUNT;++id) for(unsigned sample=0;sample<12;++sample)
        fail|=run_case(id,sample);
    return fail;
}

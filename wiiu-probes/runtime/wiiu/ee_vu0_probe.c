/* Independent oracle: compute ordinary finite vector arithmetic in double,
 * compare binary32 outputs and every untouched register lane. */
#include "g3_ee_vu0.h"
#include "ee_vu0_cases.h"
#include <string.h>

static uint32_t bits(float f) { uint32_t u; memcpy(&u,&f,4); return u; }
static uint32_t as_float(double x) { return bits((float)x); }
static uint32_t rng(uint32_t* s) { *s = *s*1664525u+1013904223u; return *s; }

static unsigned run_case(unsigned id, unsigned sample) {
    EEContext c = {0}, expected;
    int v[32][4], acc[4];
    uint32_t state=0x9b2b32d1u+sample*977u+id*131u;
    for (unsigned r=0;r<32;++r) for (unsigned k=0;k<4;++k) {
        int x=(int)(rng(&state)>>27)-16;
        if (!x) x=1; /* avoid ambiguous signed-zero products in this oracle */
        if (!r) x=(k==3);
        v[r][k]=x;
        c.vf[r].u[k]=as_float(x);
        g3_r128_set32(&c.r[r],k,r ? rng(&state) : 0);
    }
    for (unsigned k=0;k<4;++k) {
        acc[k]=(int)(rng(&state)>>27)-16;
        c.vacc.u[k]=as_float(acc[k]);
    }
    for (unsigned r=1;r<16;++r) c.vi[r]=(uint16_t)(rng(&state)>>16);
    if (sample==0) { c.vi[1]=65535; c.vi[2]=1; }
    if (sample==1) { c.vi[1]=0; c.vi[2]=1; }
    c.vq=2.0f; c.vI=-3.0f;
    c.fpr[4].u=0x12345678u; c.fcond=1; c.facc=6.0f;
    expected=c;
    const uint32_t w=g3_vu0_words[id];
    const unsigned f=w&63, mask=(w>>21)&15, ft=(w>>16)&31, fs=(w>>11)&31, fd=(w>>6)&31;
    unsigned target=fd;
    if (f>=60) {
        const unsigned idx=(w&3)|((w>>4)&0x7c);
        if (idx==0x38) {
            expected.vq=(float)((double)v[fs][mask&3]/v[ft][mask>>2]);
        } else if (idx==0x2a) {
            for (unsigned k=0;k<4;++k) if (mask & (8u>>k)) expected.vacc.u[k]=as_float(v[fs][k]*v[ft][k]);
        } else if (idx==0x30 || idx==0x31) {
            if (ft) for (unsigned k=0;k<4;++k) if (mask & (8u>>k))
                expected.vf[ft].u[k]=c.vf[fs].u[(k+(idx==0x31))%4];
        } else return 32;
    } else if (f>=0x30) {
        const unsigned s=c.vi[fs&15], t=c.vi[ft&15];
        unsigned val;
        switch(f) {
        case 0x30: val=s+t; break;
        case 0x31: val=s-t; break;
        case 0x34: val=s&t; break;
        case 0x35: val=s|t; break;
        case 0x32: target=ft; val=s+fd-(fd>=16?32u:0u); break;
        default: return 32;
        }
        if(target&15) expected.vi[target&15]=(uint16_t)val;
    } else {
        for (unsigned k=0;k<4;++k) if (fd && (mask & (8u>>k))) {
            const int a=v[fs][k], b=v[ft][k]; int x;
            if (f<4) x=a+v[ft][f&3];
            else if(f>=24 && f<=27) x=a*v[ft][f&3];
            else switch(f) {
            case 0x28: x=a+b; break;
            case 0x2c: x=a-b; break;
            case 0x2a: x=a*b; break;
            case 0x2b: x=a>b?a:b; break;
            case 0x2f: x=a<b?a:b; break;
            case 0x29: x=acc[k]+a*b; break;
            case 0x2d: x=acc[k]-a*b; break;
            case 0x20: x=a+2; break;
            case 0x1e: x=a*(-3); break;
            default: return 32;
            }
            expected.vf[fd].u[k]=as_float(x);
        }
    }
    g3_ee_vu0_generated(&c,id);
    unsigned fail=0;
    if(memcmp(c.vf,expected.vf,sizeof c.vf)) fail|=1;
    if(memcmp(&c.vacc,&expected.vacc,sizeof c.vacc)) fail|=2;
    if(memcmp(c.vi,expected.vi,sizeof c.vi)) fail|=4;
    if(bits(c.vq)!=bits(expected.vq) || bits(c.vI)!=bits(expected.vI)) fail|=8;
    if(memcmp(c.r,expected.r,sizeof c.r)||memcmp(&c.scratch,&expected.scratch,sizeof c.scratch)||
       memcmp(c.fpr,expected.fpr,sizeof c.fpr)||bits(c.facc)!=bits(expected.facc)||c.fcond!=expected.fcond||
       c.flow_loops!=expected.flow_loops||c.flow_limit_hit!=expected.flow_limit_hit) fail|=16;
    return fail;
}

static unsigned edge_cases(void) {
    EEContext c={0}; unsigned fail=0;
    c.vf[1].u[0]=0x7f7fffffu; c.vf[2].u[0]=0x40000000u;
    c.vf[1].u[1]=0xff800000u; c.vf[2].u[1]=0x40000000u;
    vu0_vmul(&c,12,3,1,2);
    if(c.vf[3].u[0]!=0x7f7fffffu || c.vf[3].u[1]!=0xff7fffffu) fail|=64;
    c.vf[1].u[0]=0x3f800000u; c.vf[2].u[0]=0x80000000u;
    vu0_vdiv(&c,1,0,2,0);
    if(bits(c.vq)!=0xff7fffffu) fail|=64;
    c.vf[1].u[0]=0x7fc12345u; c.vf[1].u[1]=0x80000000u;
    c.vf[1].u[2]=0x00000001u; c.vf[1].u[3]=0xdeadbeefu;
    vu0_vmr32(&c,15,0,1,1);
    if(c.vf[1].u[0]!=0x80000000u || c.vf[1].u[1]!=1u || c.vf[1].u[2]!=0xdeadbeefu || c.vf[1].u[3]!=0x7fc12345u) fail|=128;
    return fail;
}
unsigned g3_ee_vu0_selftest(void) {
    unsigned fail=edge_cases();
    for(unsigned id=0;id<G3_VU0_COUNT;++id) for(unsigned sample=0;sample<32;++sample) fail|=run_case(id,sample);
    return fail;
}

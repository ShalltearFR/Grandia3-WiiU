/* Host-only GX2 interface test with padded rows and two different outputs. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
enum {GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8=26,GX2_AA_MODE1X=0,
      GX2_SURFACE_DIM_TEXTURE_2D=1,GX2_SURFACE_USE_TEXTURE=1,
      GX2_TILE_MODE_LINEAR_ALIGNED=1,GX2_INVALIDATE_MODE_CPU_TEXTURE=66};
typedef struct {
    unsigned width,height,format,aa,dim,depth,mipLevels,use,tileMode,alignment,pitch,imageSize;
    void *image;
} GX2Surface;
typedef struct { GX2Surface surface; } GX2ColorBuffer;
static GX2ColorBuffer tv={{.width=16,.height=9,.format=26,.image=&tv}};
static GX2ColorBuffer drc={{.width=8,.height=8,.format=26,.image=&drc}};
static unsigned calls,phase,invalid,fail;
static int WHBGfxInit(void){++calls;return 1;}
static GX2ColorBuffer *WHBGfxGetTVColourBuffer(void){return &tv;}
static GX2ColorBuffer *WHBGfxGetDRCColourBuffer(void){return &drc;}
static void GX2CalcSurfaceSizeAndAlignment(GX2Surface *s){
    s->alignment=64;s->pitch=s->width+8;s->imageSize=4*s->pitch*s->height;
    if(fail&&s->width==8)s->imageSize--;
}
static void WHBGfxBeginRender(void){assert(!phase);phase=1;}
static void GX2Invalidate(unsigned mode,void *data,unsigned bytes){
    assert((phase==1||phase==4)&&mode==66&&data&&bytes);++invalid;
}
static void WHBGfxBeginRenderTV(void){assert(phase==1);phase=2;}
static void WHBGfxBeginRenderDRC(void){assert(phase==4);phase=5;}
static void GX2CopySurface(const GX2Surface *s,unsigned l,unsigned z,GX2Surface *d,unsigned m,unsigned t){
    assert(!l&&!z&&!m&&!t&&s->width==d->width&&s->height==d->height);
    int is_tv=d==&tv.surface;
    assert(phase==(is_tv?2:5)&&invalid==(is_tv?1:2));
    unsigned x0=is_tv?2:0,y0=is_tv?0:1;
    const uint8_t *p=s->image;
    for(unsigned y=0;y<s->height;y++)for(unsigned x=0;x<s->pitch;x++,p+=4){
        if(x>=s->width){assert(!memcmp(p,"\0\0\0\0",4));continue;}
        assert(p[3]==255);
        if(x-x0>=(is_tv?12u:8u)||y-y0>=(is_tv?9u:6u))assert(!p[0]&&!p[1]&&!p[2]);
        else if(x<s->width/2)assert(p[0]==0x12&&p[1]==0x34&&p[2]==0x56);
        else assert(p[0]==0xab&&p[1]==0xcd&&p[2]==0xef);
    }
    ++phase;
}
static void WHBGfxFinishRenderTV(void){assert(phase==3);phase=4;}
static void WHBGfxFinishRenderDRC(void){assert(phase==6);phase=7;}
static void WHBGfxFinishRender(void){assert(phase==7);phase=invalid=0;}
#include "native_gx2.h"
int main(void){
    g3_gx2_output out={0};
    assert(g3_gx2_glyph(65)==g3_gx2_glyph(97)&&g3_gx2_glyph(65));
    (void)g3_gx2_message;
    uint8_t bytes[64*32*4]; memset(bytes,0x55,sizeof bytes);
    GX2Surface test={.width=60,.pitch=64,.height=32,.image=bytes};
    g3_gx2_hud(&test,"");assert(bytes[0]==0x55);
    g3_gx2_hud(&test,"F365");
    assert(bytes[0]==5 && bytes[(6*64+6)*4]==112);
    assert(bytes[60*4]==0x55 && bytes[27*64*4]==0x55);
    uint32_t rgb[]={0x123456ff,0xabcdef00};
    fail=1;assert(!g3_gx2_open(&out)&&!out.linear[0].image&&!out.linear[1].image);
    fail=0;
    for(unsigned n=0;n<3;n++){
        assert(g3_gx2_open(&out)&&calls==1);
        g3_gx2_present(&out,rgb,2,1,0xff);
        g3_gx2_release(&out);g3_gx2_release(&out);
    }
    puts("GX2 host mock PASS: TV, DRC, RGBA bytes, pitch, 4:3 bars, cache, failure and reacquire");
    return 0;
}

#pragma once
/* WHB owns both foreground targets. Keep the two CPU staging surfaces
 * for diagnostics, layout readback checks and error recovery. */
#include <whb/gfx.h>
#include <gx2/mem.h>
#include <gx2/surface.h>
#include "g3_visual_pixels.h"
#include "g3_gs_bands.h"
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef G3_WIIU_LATTE
#ifndef G3_LATTE_MOCK
#include <gx2/display.h>
#include <gx2/state.h>
#include <gx2/swap.h>
#endif
#include "native_latte.h"
#endif
typedef struct {
#ifdef G3_WIIU_LATTE
    g3_latte latte;
    unsigned force_copy,guard_copy;
    /* PLAY totals survive foreground loss. One count per presentation,
     * including a single-screen correction, never per HUD message. */
    struct { unsigned test,gpu,manual,guard,automatic,tv,drc; } counts;
#endif
    GX2Surface linear[2];
    int initialized;
    char hud[96];
    unsigned play_hud;
    unsigned presented; /* TV bit 0, DRC bit 1, bit 2 for the initial test */
} g3_gx2_output;

static int g3_gx2_release(g3_gx2_output *out){
#ifdef G3_WIIU_LATTE
    if(!g3_latte_display_drain(&out->latte))return 0;
    g3_latte_close(&out->latte);
#endif
    for(unsigned i=0;i<2;++i){
        free(out->linear[i].image);
        memset(&out->linear[i],0,sizeof(GX2Surface));
    }
    return 1;
}
static GX2ColorBuffer *g3_gx2_target(unsigned i){
    return i?WHBGfxGetDRCColourBuffer():WHBGfxGetTVColourBuffer();
}
static int g3_gx2_open(g3_gx2_output *out){
#ifdef G3_WIIU_LATTE
    if(out->latte.fence_failed)return 0; /* release after drain first */
#endif
    if(!out->initialized){
        if(!WHBGfxInit())return 0;
        out->initialized=1;
    }
    for(unsigned i=0;i<2;++i){
        GX2ColorBuffer *target=g3_gx2_target(i);
        if(!target || !target->surface.image ||
           target->surface.format!=GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8 ||
           target->surface.aa!=GX2_AA_MODE1X)goto fail;
        GX2Surface *s=&out->linear[i];
        s->width=target->surface.width;s->height=target->surface.height;
        if(!s->width || !s->height || s->width>1920 || s->height>1080)goto fail;
        s->dim=GX2_SURFACE_DIM_TEXTURE_2D;s->depth=1;s->mipLevels=1;
        s->format=target->surface.format;s->aa=GX2_AA_MODE1X;
        s->use=GX2_SURFACE_USE_TEXTURE;s->tileMode=GX2_TILE_MODE_LINEAR_ALIGNED;
        GX2CalcSurfaceSizeAndAlignment(s);
        if(s->tileMode!=GX2_TILE_MODE_LINEAR_ALIGNED || !s->alignment ||
           (s->alignment & (s->alignment-1u)) || s->pitch<s->width ||
           (uint64_t)s->pitch*s->height*4u>s->imageSize)goto fail;
        s->image=memalign(s->alignment,s->imageSize);
        if(!s->image)goto fail;
        memset(s->image,0,s->imageSize);
    }
    return 1;
fail:
    g3_gx2_release(out);return 0;
}
/* RGBX words are already in RGBA byte order on Espresso. Use memcpy
 * for byte buffers so the caller need not provide aligned uint32_t data. */
static inline void g3_gx2_pixel(uint8_t *p,uint32_t c){
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    c|=255u;
    memcpy(p,&c,sizeof c);
#else
    p[0]=(uint8_t)(c>>24);p[1]=(uint8_t)(c>>16);
    p[2]=(uint8_t)(c>>8);p[3]=255;
#endif
}
/* Preserve 4:3 after correcting for the non-square PS2 samples. */
static void g3_gx2_fill_parts(GX2Surface *s,const uint32_t *frame,unsigned w,unsigned h,
                              uint32_t bg,const g3_gs_bands *b){
    if (frame && b && (b->top > h || b->bottom > h - b->top)) return; /* Atelier BORDS9 */
    if (!s) return; /* Atelier CIBLE9 */
    if ((!s->image) || (!s->width) || (!s->height)) return; /* Atelier V8TRAME */ /* image+largeur+hauteur */
    if ((s->pitch < s->width) || (s->imageSize && s->pitch && s->height > s->imageSize / 4u / s->pitch)) return; /* Atelier SURFACE */
    unsigned scale=s->width/4u;
    if(scale>s->height/3u)scale=s->height/3u;
    unsigned vw=scale*4u,vh=scale*3u,left=(s->width-vw)/2u,top=(s->height-vh)/2u;
    /* Avoid millions of repeated 64-bit divisions on Espresso. */
    unsigned sx[1440];
    if(vw>1440u)return; /* maximum 4:3 viewport at 1080p */
    if(frame && w && h)
        for(unsigned x=0;x<vw;x++)sx[x]=g3_visual_coord(x,w,vw);
    const uint32_t *previous=NULL;
    for(unsigned y=0;y<s->height;++y){
        const uint32_t *source=NULL;
        uint32_t flat=bg;
        if(frame && w && h && y-top<vh){
            unsigned sy=g3_visual_coord(y-top,h,vh);
            if(b && sy<b->top)flat=b->top_rgbx;
            else if(b && sy>=h-b->bottom)flat=b->bottom_rgbx;
            else source=frame+(sy-(b?b->top:0))*w;
        }
        uint8_t *row=(uint8_t*)s->image+4u*y*s->pitch;
        /* Identical source row within this frame. Leave pitch padding alone. */
        const int reuse_row=!!(!b || source); /* Atelier BANDS */
        if(reuse_row && y && source==previous){
            memcpy(row,row-4u*s->pitch,4u*s->width);
            continue;
        }
        previous=source;
        unsigned start=left;
        for(unsigned x=0;x<start;++x)g3_gx2_pixel(row+4*x,bg);
        for(unsigned x=0;x<vw;++x)g3_gx2_pixel(row+4*(left+x),source?source[sx[x]]:flat);
        for(unsigned x=left+vw;x<s->width;++x)g3_gx2_pixel(row+4*x,bg);
    }
}
static void g3_gx2_fill(GX2Surface *s,const uint32_t *frame,unsigned w,unsigned h,uint32_t bg){
    g3_gx2_fill_parts(s,frame,w,h,bg,NULL);
}
static unsigned g3_gx2_glyph(unsigned char c);
/* Write only into the output surface, never into guest VRAM or the source. */
static void g3_gx2_hud_scaled(GX2Surface *s,const char *line,unsigned scale){
    if (!s || !line) return; /* Atelier POLICE9 */
    if ((!s->image) || (!s->width) || (!s->height)) return; /* Atelier V8GLYPHE */ /* image+largeur+hauteur */
    if ((s->pitch < s->width) || (s->imageSize && s->pitch && s->height > s->imageSize / 4u / s->pitch)) return; /* Atelier GLYPHES */
    if(!line[0])return;
    unsigned len=(unsigned)strlen(line);
    for(unsigned y=0;y<9*scale && y<s->height;y++){
        uint8_t *row=(uint8_t*)s->image+4u*y*s->pitch;
        if(y%scale){
            memcpy(row,row-4u*s->pitch,4u*s->width);
            continue;
        }
        for(unsigned x=0;x<s->width;x++)g3_gx2_pixel(row+4*x,0x05121effu);
        unsigned r=y/scale-2;
        if(r>=5)continue;
        for(unsigned i=0;i<len && (4*i+2)*scale<s->width;i++){
            unsigned glyph=g3_gx2_glyph((unsigned char)line[i]);
            for(unsigned j=0;j<3;j++)if(glyph&(1u<<(14-r*3-j))){
                unsigned start=(4*i+2+j)*scale;
                for(unsigned x=start;x<start+scale && x<s->width;x++)
                    g3_gx2_pixel(row+4*x,0x70dbffffu);
            }
        }
    }
}
static void g3_gx2_hud(GX2Surface *s,const char *line){
    if (!s || !line) return; /* Atelier TEXTE9 */
    if(!line[0])return;
    unsigned scale=s->height>=960?5:s->height>=640?4:3;
    while(scale>1 && (4*strlen(line)+4)*scale>s->width)--scale;
    g3_gx2_hud_scaled(s,line,scale);
}
/* Keep the PS2 scanout identifier independent of the Wii U presenter.
 * A failed first readback can correct only one of the two displays. */
static inline void g3_play_hud(g3_gx2_output *out,unsigned enabled,unsigned circuit,
                              unsigned field,unsigned fps10,unsigned pc,unsigned lit,
                              unsigned total,unsigned error,unsigned lines){
    out->play_hud=enabled;
    out->hud[0]=0;
    if(enabled)snprintf(out->hud,sizeof out->hud,
        "GS%u/COPY F%u %u.%u FPS | EE %08X | RGB %u/%u | SD %s%u",
        circuit&1u,field,fps10/10,fps10%10,pc,lit,total,error?"ERR ":"",error?error:lines);
}
static inline const char *g3_output_hud(const g3_gx2_output *out,char line[96],const char mode[5]){
    if (!memchr(out->hud, 0, sizeof out->hud)) return ""; /* Atelier V8TEXTE */ /* sansfin+court */
    if (out->play_hud && memchr(out->hud, 0, 8)) return out->hud;
    if(!out->play_hud || !out->hud[0])return out->hud;
    memcpy(line,out->hud,strlen(out->hud)+1);
    memcpy(line+4,mode,4);
    return line;
}
static inline const char *g3_presenter_name(unsigned mask,unsigned display){
    if (display>1) return "COPY"; /* Atelier DISPLAY */
    return mask==4?"TEST":mask&(1u<<display)?"GX2":"COPY";
}
/* WUT 1.9.1 WHBGfxFinishRender uses this exact order but discards the
 * GX2DrawDone result. Retain the same single fence and expose its result
 * so even a frame with no readback cannot hide a timeout. WHB still owns
 * targets, context binding and both color-to-scan-buffer copies. */
static int g3_gx2_finish(g3_gx2_output *out){
#ifdef G3_WIIU_LATTE
    GX2SwapScanBuffers();
    GX2Flush();
    if(!GX2DrawDone()){
        out->latte.fence_failed=G3_GPU_FENCE_FINISH;
        out->latte.fence_pending=1;
        out->latte.status=-1;
        out->presented=0;
        return 0;
    }
    GX2SetTVEnable(TRUE);
    GX2SetDRCEnable(TRUE);
#else
    (void)out;
    WHBGfxFinishRender();
#endif
    return 1;
}
static void g3_gx2_copy(g3_gx2_output *out,const uint32_t *frame,unsigned w,unsigned h,uint32_t bg){
#ifdef G3_WIIU_LATTE
    if(out->latte.fence_failed)return;
#endif
    out->presented=0;
    WHBGfxBeginRender();
    for(unsigned i=0;i<2;++i){
        GX2Surface *s=&out->linear[i];
        g3_gx2_fill(s,frame,w,h,bg);
        g3_gx2_hud(s,out->hud);
        GX2Invalidate(GX2_INVALIDATE_MODE_CPU_TEXTURE,s->image,s->imageSize);
        if(i)WHBGfxBeginRenderDRC();else WHBGfxBeginRenderTV();
        GX2CopySurface(s,0,0,&g3_gx2_target(i)->surface,0,0);
        if(i)WHBGfxFinishRenderDRC();else WHBGfxFinishRenderTV();
    }
    g3_gx2_finish(out);
}
#ifdef G3_WIIU_LATTE
static inline void g3_count_present(g3_gx2_output *out){
    if(out->latte.fence_failed)return;
    if(out->presented==4)++out->counts.test;
    else if(out->presented==3)++out->counts.gpu;
    else if(out->force_copy){
        if(out->guard_copy)++out->counts.guard;
        else ++out->counts.manual;
    }else{
        ++out->counts.automatic;
        if(!(out->presented&1))++out->counts.tv;
        if(!(out->presented&2))++out->counts.drc;
    }
}
/* A failed visible fence abandons this frame, including hidden probes.
 * WHB begin calls bind targets but do not require a paired end call; finish
 * would enqueue scan copies and a swap. Keep the prior scanout and drain
 * before releasing textures, shader programs or CPU staging surfaces. */
static int g3_gx2_abort(g3_gx2_output *out){
    out->presented=0;
    out->latte.status=-1;
    return 1;
}
/* One means no caller fallback is allowed: either submitted or abandoned. */
static int g3_gx2_draw(g3_gx2_output *out,const uint32_t *frame,unsigned w,unsigned h,
                       const g3_gs_bands *b){
    g3_latte *p=&out->latte;
    if(p->fence_failed)return 1;
    if(out->force_copy || p->status!=1)return 0;
    if(b && ((b->top && !g3_latte_flat(&p->edge[0],b->top_rgbx)) ||
             (b->bottom && !g3_latte_flat(&p->edge[1],b->bottom_rgbx))))return 0;
    if(!g3_latte_stage(p,frame,w,h-(b?b->top+b->bottom:0)))return 0;
    if(!g3_latte_tv_rows(p,&out->linear[0],h))return 0;
    char line[96];
    const char *hud=g3_output_hud(out,line,"GX2 ");
    for(unsigned i=0;i<2;i++)
        if(!g3_latte_overlay(p,i,&out->linear[i],hud))return 0;
    g3_latte_layout key=g3_latte_layout_key(w,h,b,out->linear,hud);
    int solid=!b && w==1 && h==1 && hud[0] && !g3_latte_layout_seen(p,key);
    int detail=g3_latte_detail_needed(p,w,h,b,out->linear,hud);
    int check=solid || detail;
    if(check)memset(p->diff,0,sizeof p->diff);
    unsigned mask=0;
    int triangle=g3_latte_prepare_triangle(p);
    int overlap=g3_latte_prepare_overlap(p);
    WHBGfxBeginRender();
    for(unsigned i=0;i<2;++i){
        if(i)WHBGfxBeginRenderDRC();else WHBGfxBeginRenderTV();
        GX2Surface *s=&out->linear[i];
        /* Triangle coverage is under test. Always redraw the entire
         * display afterward, even if the triangle test succeeded. */
        if(triangle && g3_latte_check_triangle(p,g3_gx2_target(i),s,i))
            p->triangle_mask|=1u<<i;
        if(p->fence_failed)return g3_gx2_abort(out);
        if(triangle || overlap)g3_latte_check_blend(p,g3_gx2_target(i),s,i);
        if(p->fence_failed)return g3_gx2_abort(out);
        if(check)DCFlushRange(s->image,s->imageSize);
        g3_latte_output(p,g3_gx2_target(i),hud,b,h,i);
        if(check){
            if(g3_latte_display_readback(p,g3_gx2_target(i),s) &&
               g3_latte_match(p,i,s,frame,w,h,hud,b)){
                mask|=1u<<i;
            }else{
                if(p->fence_failed)return g3_gx2_abort(out);
                if(!p->diff[i].issue)p->diff[i].issue=1;
                /* Correct this display before submitting it to WHB. */
                g3_gx2_fill_parts(s,frame,w,h,255u,b);
                g3_gx2_hud(s,out->hud);
                GX2Invalidate(GX2_INVALIDATE_MODE_CPU_TEXTURE,s->image,s->imageSize);
                GX2CopySurface(s,0,0,&g3_gx2_target(i)->surface,0,0);
            }
        }
        if(i)WHBGfxFinishRenderDRC();else WHBGfxFinishRenderTV();
    }
    if(!g3_gx2_finish(out))return 1;
    out->presented=check?mask:3u;
    if(check){
        if(solid){p->solid_checked=1;p->solid_mask=mask;++p->solid_checks;}
        else if(b){p->band_checks=1;p->band_mask=mask;}
        else {p->checked=1;p->match_mask=mask;}
        if(detail)++p->layout_checks;
        if(mask==3)g3_latte_layout_remember(p,key);
        if(mask!=3){p->status=-1;++p->fallbacks;return 1;}
    }
    ++p->frames;
    if(b){
        ++p->band_frames;
        p->band_pixels+=(uint64_t)w*(b->top+b->bottom);
    }
    return 1;
}
static int g3_gx2_can_split(const g3_gx2_output *out,unsigned w,unsigned h,const g3_gs_bands *b){
    if(!b || !w || !h || w>2048 || h>2048 || w*h>1024*1024 ||
       (!b->top && !b->bottom) || b->top>=h || b->bottom>=h-b->top)return 0;
    /* Require an exact boundary on BOTH targets to keep the full-frame
     * nearest-neighbour mapping, even for asymmetric bands. */
    for(unsigned i=0;i<2;i++){
        const GX2Surface *s=&out->linear[i];
        unsigned vh=3*(s->width/4<s->height/3?s->width/4:s->height/3);
        if(!vh || vh*b->top%h || vh*b->bottom%h)return 0;
    }
    return 1;
}
static int g3_gx2_bands(g3_gx2_output *out,const uint32_t *center,unsigned w,unsigned h,
                        const g3_gs_bands *b){
    return center && g3_gx2_can_split(out,w,h,b) && g3_gx2_draw(out,center,w,h,b);
}
#endif
static void g3_gx2_present(g3_gx2_output *out,const uint32_t *frame,unsigned w,unsigned h,uint32_t bg){
    /* Atelier TRANSFERT */ /* (image or format or pitch or taille) */
    for(unsigned g7i=0;g7i<2;++g7i){
        const GX2Surface *g7s=&out->linear[g7i];
        if(((!g7s->image) ||
            (!g7s->width ||
            !g7s->height ||
            g7s->width>1920u ||
            g7s->height>1080u) ||
            (g7s->pitch < g7s->width) ||
            ((uint64_t)g7s->pitch*g7s->height*4u > g7s->imageSize))){
            out->presented=0;
            return;
        }
    }
#ifdef G3_WIIU_LATTE
    g3_latte *p=&out->latte;
    if(p->fence_failed)return;
    if(!out->force_copy && p->status==0 && g3_latte_init(p)){
        g3_latte_pattern(p);
        WHBGfxBeginRender();
        for(unsigned i=0;i<2;++i){
            GX2Surface *s=&out->linear[i];
            if(i)WHBGfxBeginRenderDRC();else WHBGfxBeginRenderTV();
            if(g3_latte_check(p,g3_gx2_target(i),s))p->probe_mask|=1u<<i;
            if(p->fence_failed){g3_gx2_abort(out);return;}
            /* Cover the test pixels with the real first frame before the flip. */
            g3_gx2_fill(s,frame,w,h,bg);
            g3_gx2_hud(s,g3_output_hud(out,(char[96]){0},"TEST"));
            GX2Invalidate(GX2_INVALIDATE_MODE_CPU_TEXTURE,s->image,s->imageSize);
            GX2CopySurface(s,0,0,&g3_gx2_target(i)->surface,0,0);
            if(i)WHBGfxFinishRenderDRC();else WHBGfxFinishRenderTV();
        }
        if(!g3_gx2_finish(out))return;
        out->presented=4;
        p->status=p->probe_mask==3?1:-1;
        return;
    }
    if(bg==255u && g3_gx2_draw(out,frame,w,h,NULL))return;
    if(!out->force_copy)++p->fallbacks;
#endif
    g3_gx2_copy(out,frame,w,h,bg);
}
/* Small diagnostic alphabet. Five octal rows, three bits per row. */
static unsigned g3_gx2_glyph(unsigned char c){
    static const char keys[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-:/_+()=|";
    static const uint16_t bits[]={
        025755,065656,034443,065556,074647,074644,034553,055755,072227,
        011152,055655,044447,057755,057775,025552,065644,025573,065655,
        034217,072222,055557,055552,055775,055255,055222,071247,
        075557,026227,061247,061216,055711,074617,034752,071222,075757,075711,
        000002,000700,002020,011244,000007,002720,012221,042224,007070,022222
    };
    _Static_assert(sizeof bits/sizeof *bits==sizeof keys-1,"glyph count");
    if(c>='a'&&c<='z')c-=32;
    const char *found=c?strchr(keys,c):NULL;
    return found?bits[found-keys]:0;
}
static void g3_gx2_message(g3_gx2_output *out,const char *const *lines,unsigned count){
    enum { W=320,H=240 };
    uint32_t *panel=calloc(W*H,sizeof *panel);
    if(panel){
        for(unsigned n=0;n<count&&n<18;n++){
            for(unsigned k=0;k<76&&lines[n][k];k++){
                unsigned glyph=g3_gx2_glyph((unsigned char)lines[n][k]);
                for(unsigned j=0;j<15;j++)if(glyph&(1u<<(14u-j)))
                    panel[(12+n*12+j/3)*W+8+k*4+j%3]=n?0xffffffff:0x70dbffff;
            }
        }
    }
    out->hud[0]=0;
    g3_gx2_copy(out,panel,W,H,0xffu);
    free(panel);
}

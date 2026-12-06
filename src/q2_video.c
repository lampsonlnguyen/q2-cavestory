/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "q2_video.h"
#include "q2_touch_layout.h"
#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>

/* Landscape column x is physical storage row x; landscape row y is storage
 * word Q2_H-1-y. The game occupies landscape x 27..346, y 40..279, which is
 * storage words 40..279 of rows 27..346. */
enum { GX=27, GY=40, LO=Q2_H-GY-GAME_H, HI=Q2_H-GY };

static int fd=-1;
static uint32_t *fb;
static size_t bytes, stride, offset;
static struct fb_var_screeninfo mode;
static unsigned original_page,back_page;
static int double_page, attached;

/* Every presented row is composed in cached memory and copied out once, so
 * the (uncached) framebuffer is never read back. */
static uint32_t line[Q2_H], scratch[Q2_H];
static int line_has_game=-1;

/* RGB565 -> XRGB8888 through two 256-entry tables (2 KiB, cache resident). */
static uint32_t lut_hi[256], lut_lo[256];
static int lut_ready;
static void init_lut(void)
{
    for (unsigned i=0;i<256;i++) {
        unsigned r=i>>3, gh=i&7, gl=i>>5, b=i&31;
        lut_hi[i]=0xff000000u|((r<<3|r>>2)<<16)|((gh<<5|gh>>1)<<8);
        lut_lo[i]=((gl<<2)<<8)|(b<<3|b>>2);
    }
    lut_ready=1;
}

/* Touch overlay: a premultiplied layer (alpha in the top byte) rebuilt only
 * when the visible state changes, plus the fixed span it covers per row. */
static uint32_t layer[Q2_W][Q2_H];
static short span_lo[Q2_W], span_hi[Q2_W];
static int overlay=1, layer_ready;
static unsigned overlay_held, layer_held;
static unsigned geometry=1;       /* bumps when the covered area changes */
static unsigned page_geometry[2]; /* geometry last fully written per page */

void q2_video_held(unsigned held){overlay_held=held;}
void q2_video_overlay(int visible)
{
    visible=!!visible;
    if (visible!=overlay) { overlay=visible; geometry++; }
}

static uint32_t scale(uint32_t v,unsigned m)
{
    return ((((v&0xff00ffu)*m)>>8)&0xff00ffu)|((((v&0x00ff00u)*m)>>8)&0x00ff00u);
}
static void put(int x,int y,uint32_t rgb,unsigned a)
{
    if (x<0||x>=Q2_W||y<0||y>=Q2_H) return;
    int i=Q2_H-1-y;
    uint32_t old=layer[x][i];
    unsigned oa=old>>24;
    old=scale(old,256-a)+scale(rgb,a);
    oa=a+((oa*(256-a))>>8);
    layer[x][i]=(oa<<24)|(old&0xffffffu);
    if (span_lo[x]>i) span_lo[x]=(short)i;
    if (span_hi[x]<=i) span_hi[x]=(short)(i+1);
}

/* Cave Story-inspired pixel controls. The shared layout header also defines
 * the touch hit targets. */
enum { INK=0xf4e8c7,PAD=0x30343c,PAD_ON=0xd99035,EDGE=0xaaa38e };
static void glyph(int cx,int cy,const unsigned char g[7])
{
    for(int y=0;y<7;y++)for(int x=0;x<7;x++)if(g[y]&(1u<<(6-x)))
        for(int p=0;p<4;p++)put(cx-7+x*2+(p&1),cy-7+y*2+(p>>1),INK,220);
}
static void build_layer(void)
{
    for (int x=0;x<Q2_W;x++) {
        if (span_hi[x]>span_lo[x])
            memset(&layer[x][span_lo[x]],0,(size_t)(span_hi[x]-span_lo[x])*4);
        span_lo[x]=Q2_H; span_hi[x]=0;
    }
    static const int arm[5][2]={{1,1},{1,0},{0,1},{2,1},{1,2}};
    static const unsigned keys[5]={0,C_UP,C_LEFT,C_RIGHT,C_DOWN};
    static const unsigned char arrows[4][7]={{8,28,62,8,8,8,8},{0,8,16,62,16,8,0},{0,8,4,62,4,8,0},{8,8,8,8,62,28,8}};
    const int cell=PAD_W/3;
    unsigned held=overlay_held;
    for(int a=0;a<5;a++){
        int ax=PAD_X+arm[a][0]*cell,ay=PAD_Y+arm[a][1]*cell;
        unsigned on=held&keys[a];
        for(int y=0;y<cell;y++)for(int x=0;x<cell;x++){
            int rim=0,last=cell-1;
            if(arm[a][0]==1&&arm[a][1]!=1)rim=x==0||x==last||y==(arm[a][1]?last:0);
            else if(arm[a][1]==1&&arm[a][0]!=1)rim=y==0||y==last||x==(arm[a][0]?last:0);
            put(ax+x,ay+y,rim?EDGE:on?PAD_ON:PAD,on&&!rim?205:rim?125:100);
        }
        if(a)glyph(ax+cell/2,ay+cell/2,arrows[a-1]);
    }
    for(unsigned i=0;i<Q2_TOUCH_COUNT;i++){
        const q2_touch_button *c=&q2_touch_buttons[i];unsigned on=held&c->key;
        for(int y=0;y<c->h;y++)for(int x=0;x<c->w;x++){
            int dx=2*x+1-c->w,dy=2*y+1-c->h,rim;
            /* Stepped pixel corners, with no glossy outlines. */
            int ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
            if(ax+ay>c->w+c->h-(c->round?14:8))continue;
            rim=ax>=c->w-3||ay>=c->h-3||ax+ay>c->w+c->h-(c->round?18:12);
            put(c->x+x,c->y+y,rim?EDGE:on?PAD_ON:PAD,on&&!rim?220:154);
        }
        glyph(c->x+c->w/2,c->y+c->h/2,c->glyph);
    }
    layer_held=held; layer_ready=1;
}
static void refresh_layer(void)
{
    if (!layer_ready || layer_held!=overlay_held) build_layer();
}
static void blend_row(uint32_t *row,int x,int lo,int hi)
{
    const uint32_t *l=layer[x];
    for (int i=lo;i<hi;i++) {
        uint32_t o=l[i];
        unsigned a=o>>24;
        if (a) row[i]=0xff000000u|((o&0xffffffu)+scale(row[i],256-a));
    }
}

typedef struct { const void *px; size_t pitch; int bpp; } source;
static void fill_row(int x,const source *s)
{
    if (x<GX || x>=GX+GAME_W) {
        if (line_has_game!=0) {
            for (int i=0;i<Q2_H;i++) line[i]=0xff000000u;
            line_has_game=0;
        }
        return;
    }
    if (line_has_game!=1) {
        for (int i=0;i<Q2_H;i++) line[i]=0xff000000u;
        line_has_game=1;
    }
    size_t sx=(size_t)(x-GX);
    /* Storage word i shows game row HI-1-i. */
    if (s->bpp==16) {
        const uint16_t *p=(const uint16_t*)s->px+(GAME_H-1)*s->pitch+sx;
        for (int i=LO;i<HI;i++,p-=s->pitch) {
            unsigned v=*p;
            line[i]=lut_hi[v>>8]|lut_lo[v&255];
        }
    } else {
        const uint32_t *p=(const uint32_t*)s->px+(GAME_H-1)*s->pitch+sx;
        for (int i=LO;i<HI;i++,p-=s->pitch) line[i]=0xff000000u|(*p&0xffffffu);
    }
}
/* Compose and write one page. full=0 writes only the game area and the
 * fixed overlay area; everything else on that page is already black. */
static void compose(uint32_t *dst,size_t s,const source *src,int full)
{
    if (!lut_ready) init_lut();
    if (overlay) refresh_layer();
    line_has_game=-1;
    for (int x=0;x<Q2_W;x++) {
        int game=x>=GX&&x<GX+GAME_W;
        int lo=full?0:game?LO:Q2_H, hi=full?Q2_H:game?HI:0;
        int olo=Q2_H, ohi=0;
        if (overlay && span_hi[x]>span_lo[x]) {
            olo=span_lo[x]; ohi=span_hi[x];
            if (olo<lo) lo=olo;
            if (ohi>hi) hi=ohi;
        }
        if (lo>=hi) continue;
        fill_row(x,src);
        const uint32_t *row=line;
        if (ohi>olo) {
            memcpy(scratch+lo,line+lo,(size_t)(hi-lo)*4);
            blend_row(scratch,x,olo,ohi);
            row=scratch;
        }
        memcpy(dst+(size_t)x*s+lo,row+lo,(size_t)(hi-lo)*4);
    }
}

int q2_rotate_frame(uint32_t *dst, size_t s, size_t n,
                    const uint32_t *src, size_t pitch)
{
    if (!dst || !src || s<Q2_H || pitch<GAME_W || s>n/Q2_W ||
        pitch>SIZE_MAX/GAME_H) return -1;
    source in={src,pitch,32};
    int saved=overlay; overlay=0;
    compose(dst,s,&in,1);
    overlay=saved;
    return 0;
}
void q2_draw_controls(uint32_t *d,size_t s,size_t n)
{
    if(!d||s<Q2_H||s>n/Q2_W)return;
    refresh_layer();
    for (int x=0;x<Q2_W;x++)
        if (span_hi[x]>span_lo[x]) blend_row(d+(size_t)x*s,x,span_lo[x],span_hi[x]);
}

void q2_video_close(void)
{
    if(fb&&double_page&&mode.yoffset!=original_page){mode.yoffset=original_page;ioctl(fd,FBIOPAN_DISPLAY,&mode);}
    if (fb&&!attached) munmap(fb,bytes);
    if (fd>=0) close(fd);
    fb=NULL; fd=-1; attached=0; bytes=stride=offset=0; double_page=0;
    page_geometry[0]=page_geometry[1]=0;
}
int q2_video_attach(uint32_t *mem,size_t words_stride,size_t words)
{
    q2_video_close();
    if(!mem||words_stride<Q2_H||words_stride>words/Q2_W)return -1;
    fb=mem;bytes=words*4;stride=words_stride;offset=0;double_page=0;
    mode.yoffset=0;attached=1;
    return 0;
}
int q2_video_open(void)
{
    struct fb_var_screeninfo v;
    struct fb_fix_screeninfo f;
    q2_video_close();
    fd=open("/dev/fb0",O_RDWR|O_CLOEXEC);
    if (fd<0 || ioctl(fd,FBIOGET_VSCREENINFO,&v)<0 ||
        ioctl(fd,FBIOGET_FSCREENINFO,&f)<0) goto fail;
    if (v.xres!=Q2_H || v.yres!=Q2_W || v.xoffset ||
        v.bits_per_pixel!=32 || v.red.offset!=16 || v.red.length!=8 ||
        v.green.offset!=8 || v.green.length!=8 ||
        v.blue.offset!=0 || v.blue.length!=8 ||
        f.line_length%4 || f.line_length/4<Q2_H ||
        v.yoffset>v.yres_virtual || Q2_W>v.yres_virtual-v.yoffset ||
        (uint64_t)(v.yoffset+(uint64_t)Q2_W)*f.line_length>f.smem_len)
        goto fail;
    bytes=f.smem_len; stride=f.line_length/4;
    offset=(size_t)v.yoffset*stride;
    void *p=mmap(NULL,bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    if (p==MAP_FAILED) goto fail;
    fb=p;mode=v;original_page=v.yoffset;
    double_page=(v.yres_virtual>=2*Q2_W && (v.yoffset==0||v.yoffset==Q2_W) && (uint64_t)2*Q2_W*f.line_length<=f.smem_len);
    back_page=v.yoffset?0:Q2_W;

    fprintf(stderr,"q2 video: %ux%u virtual %ux%u stride=%u page=%u double=%d\n",v.xres,v.yres,v.xres_virtual,v.yres_virtual,f.line_length,v.yoffset,double_page);
    return 0;
fail:
    fprintf(stderr,"q2 video: framebuffer unavailable or unsupported (errno=%d)\n",errno);
    q2_video_close();
    return -1;
}
static int present(const source *src)
{
    if (!fb) return -1;
    int page=double_page?(back_page?1:0):0;
    size_t target=double_page?(size_t)back_page*stride:offset;
    if (target+(size_t)(Q2_W-1)*stride+Q2_H>bytes/4) return -1;
    int full=page_geometry[page]!=geometry;
    compose(fb+target,stride,src,full);
    page_geometry[page]=geometry;
    if(double_page){
        /* NXEngine owns the game clock; never add another sleep here. */
        mode.yoffset=back_page;
        if(ioctl(fd,FBIOPAN_DISPLAY,&mode)<0){
            fprintf(stderr,"q2 video: page pan failed (%d); restoring visible page\n",errno);
            if(ioctl(fd,FBIOGET_VSCREENINFO,&mode)<0)return -1;
            if(mode.yoffset!=0&&mode.yoffset!=Q2_W)return -1;
            offset=(size_t)mode.yoffset*stride;
            double_page=0;
            page_geometry[0]=page_geometry[1]=0;
            compose(fb+offset,stride,src,1);
            page_geometry[0]=geometry;
            return 0;
        }
        back_page=back_page?0:Q2_W;
    }
    return 0;
}
int q2_video_present(const uint32_t *src,size_t pitch)
{
    if (!src || pitch<GAME_W) return -1;
    source s={src,pitch,32};
    return present(&s);
}
int q2_video_present16(const uint16_t *src,size_t pitch)
{
    if (!src || pitch<GAME_W) return -1;
    source s={src,pitch,16};
    return present(&s);
}

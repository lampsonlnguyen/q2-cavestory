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
#include <time.h>

static int fd=-1;
static int overlay=1;
static unsigned overlay_held;
void q2_video_held(unsigned held){overlay_held=held;}
void q2_video_overlay(int visible){overlay=!!visible;}
static uint32_t *fb;
static size_t bytes, stride, offset;
static struct fb_var_screeninfo mode;
static unsigned original_page,back_page;
static int double_page;
static struct timespec last_pan;

int q2_rotate_frame(uint32_t *dst, size_t s, size_t n,
                    const uint32_t *src, size_t pitch)
{
    if (!dst || !src || s<Q2_H || pitch<GAME_W || s>n/Q2_W ||
        pitch>SIZE_MAX/GAME_H) return -1;
    /* Exact 1:1 pixels, centered; no resampling or aspect distortion. */
    for (size_t x=0; x<Q2_W; ++x)
        for (size_t y=0; y<Q2_H; ++y) {
            uint32_t p=0;
            if (x>=27 && x<347 && y>=40 && y<280)
                p=src[(y-40)*pitch+x-27];
            dst[x*s+Q2_H-1-y]=0xff000000u | (p&0xffffffu);
        }
    return 0;
}
/* Cave Story-inspired pixel controls, drawn in rotated storage.
 * The shared layout header also defines the touch hit targets. */
enum { INK=0xf4e8c7,PAD=0x30343c,PAD_ON=0xd99035,EDGE=0xaaa38e };
static void blend(uint32_t *d,size_t s,int x,int y,uint32_t rgb,unsigned alpha){
 if(x<0||x>=Q2_W||y<0||y>=Q2_H)return;
 uint32_t *p=d+(size_t)x*s+Q2_H-1-y,under=*p;
 uint32_t rb=((rgb&0xff00ffu)*alpha+(under&0xff00ffu)*(256-alpha))>>8;
 uint32_t g=((rgb&0x00ff00u)*alpha+(under&0x00ff00u)*(256-alpha))>>8;
 *p=0xff000000u|(rb&0xff00ffu)|(g&0x00ff00u);
}
static void glyph(uint32_t *d,size_t s,int cx,int cy,const unsigned char g[7]){
 for(int y=0;y<7;y++)for(int x=0;x<7;x++)if(g[y]&(1u<<(6-x)))
  for(int p=0;p<4;p++)blend(d,s,cx-7+x*2+(p&1),cy-7+y*2+(p>>1),INK,220);
}
void q2_draw_controls(uint32_t *d,size_t s,size_t n){
 if(!d||s<Q2_H||s>n/Q2_W)return;
 static const int arm[5][2]={{1,1},{1,0},{0,1},{2,1},{1,2}};
 static const unsigned keys[5]={0,C_UP,C_LEFT,C_RIGHT,C_DOWN};
 static const unsigned char arrows[4][7]={{8,28,62,8,8,8,8},{0,8,16,62,16,8,0},{0,8,4,62,4,8,0},{8,8,8,8,62,28,8}};
 const int cell=PAD_W/3;
 for(int a=0;a<5;a++){
  int ax=PAD_X+arm[a][0]*cell,ay=PAD_Y+arm[a][1]*cell;
  unsigned on=overlay_held&keys[a];
  for(int y=0;y<cell;y++)for(int x=0;x<cell;x++){
   int rim=0,last=cell-1;
   if(arm[a][0]==1&&arm[a][1]!=1)rim=x==0||x==last||y==(arm[a][1]?last:0);
   else if(arm[a][1]==1&&arm[a][0]!=1)rim=y==0||y==last||x==(arm[a][0]?last:0);
   blend(d,s,ax+x,ay+y,rim?EDGE:on?PAD_ON:PAD,on&&!rim?205:rim?125:100);
  }
  if(a)glyph(d,s,ax+cell/2,ay+cell/2,arrows[a-1]);
 }
 for(unsigned i=0;i<Q2_TOUCH_COUNT;i++){
  const q2_touch_button *c=&q2_touch_buttons[i];unsigned on=overlay_held&c->key;
  for(int y=0;y<c->h;y++)for(int x=0;x<c->w;x++){
   int dx=2*x+1-c->w,dy=2*y+1-c->h,rim=0;
   /* Stepped pixel corners, with no glossy outlines. */
   int ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
   if(ax+ay>c->w+c->h-(c->round?14:8))continue;
   rim=ax>=c->w-3||ay>=c->h-3||ax+ay>c->w+c->h-(c->round?18:12);
   blend(d,s,c->x+x,c->y+y,rim?EDGE:on?PAD_ON:PAD,on&&!rim?220:154);
  }
  glyph(d,s,c->x+c->w/2,c->y+c->h/2,c->glyph);
 }
}
void q2_video_close(void)
{
    if(fb&&double_page&&mode.yoffset!=original_page){mode.yoffset=original_page;ioctl(fd,FBIOPAN_DISPLAY,&mode);}
    if (fb) munmap(fb,bytes);
    if (fd>=0) close(fd);
    fb=NULL; fd=-1; bytes=stride=offset=0;double_page=0;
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
    clock_gettime(CLOCK_MONOTONIC,&last_pan);
    fprintf(stderr,"q2 video: %ux%u virtual %ux%u stride=%u page=%u double=%d\n",v.xres,v.yres,v.xres_virtual,v.yres_virtual,f.line_length,v.yoffset,double_page);
    return 0;
fail:
    fprintf(stderr,"q2 video: framebuffer unavailable or unsupported (errno=%d)\n",errno);
    q2_video_close();
    return -1;
}
int q2_video_present(const uint32_t *src,size_t pitch)
{
    if (!fb) return -1;
    size_t target=double_page?(size_t)back_page*stride:offset;
    int rc=q2_rotate_frame(fb+target,stride,bytes/4-target,src,pitch);
    if(rc)return rc;
    if(overlay)q2_draw_controls(fb+target,stride,bytes/4-target);
    if(double_page){
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC,&now);
        long long us=(long long)(now.tv_sec-last_pan.tv_sec)*1000000+(now.tv_nsec-last_pan.tv_nsec)/1000;
        if(us>=0&&us<17000)usleep((unsigned)(17000-us));
        mode.yoffset=back_page;
        if(ioctl(fd,FBIOPAN_DISPLAY,&mode)<0){
            fprintf(stderr,"q2 video: page pan failed (%d); restoring visible page\n",errno);
            if(ioctl(fd,FBIOGET_VSCREENINFO,&mode)<0)return -1;
            if(mode.yoffset!=0&&mode.yoffset!=Q2_W)return -1;
            offset=(size_t)mode.yoffset*stride;
            double_page=0;
            rc=q2_rotate_frame(fb+offset,stride,bytes/4-offset,src,pitch);
            if(!rc&&overlay)q2_draw_controls(fb+offset,stride,bytes/4-offset);
            return rc;
        }
        clock_gettime(CLOCK_MONOTONIC,&last_pan);
        back_page=back_page?0:Q2_W;
    }
    return 0;
}

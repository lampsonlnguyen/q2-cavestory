/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "q2_video.h"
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
/* Draw thin high-contrast touch targets in the logical landscape coordinates.
 * Keep the game image visible beneath the outlines. */
static void mark(uint32_t *d,size_t s,int x,int y){
 if(x>=0&&x<Q2_W&&y>=0&&y<Q2_H)d[(size_t)x*s+Q2_H-1-y]=0xffd0d8e0;
}
static void ring(uint32_t *d,size_t s,int cx,int cy,int r){
 for(int x=-r;x<=r;x++)for(int y=-r;y<=r;y++){
  int a=x*x+y*y;
  if(a<=r*r&&a>=(r-2)*(r-2))mark(d,s,cx+x,cy+y);
 }
}
void q2_draw_controls(uint32_t *d,size_t s,size_t n){
 if(!d||s<Q2_H||s>n/Q2_W)return;
 ring(d,s,54,264,40);
 for(int i=-26;i<=26;i++){mark(d,s,54+i,264);mark(d,s,54,264+i);}
 ring(d,s,317,300,18);
 for(int i=-7;i<=7;i++){mark(d,s,317+i,300);mark(d,s,317,300+i);}
 for(int k=0;k<3;k++){
  int x=k*125+8;
  for(int i=0;i<109;i++){mark(d,s,x+i,8);mark(d,s,x+i,31);}
  for(int i=8;i<=31;i++){mark(d,s,x,i);mark(d,s,x+108,i);}
 }
 /* I = inventory, M = map, two bars = pause. */
 for(int y=13;y<=26;y++){mark(d,s,62,y);mark(d,s,308,y);mark(d,s,316,y);}
 for(int i=-5;i<=5;i++){mark(d,s,62+i,13);mark(d,s,62+i,26);}
 for(int i=0;i<=6;i++){
  mark(d,s,181,13+i);mark(d,s,181,20+i);
  mark(d,s,193,13+i);mark(d,s,193,20+i);
  mark(d,s,181+i,13+i);mark(d,s,193-i,13+i);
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

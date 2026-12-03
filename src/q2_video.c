/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "q2_video.h"
#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdio.h>

static int fd=-1;
static uint32_t *fb;
static size_t bytes, stride, offset;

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
void q2_video_close(void)
{
    if (fb) munmap(fb,bytes);
    if (fd>=0) close(fd);
    fb=NULL; fd=-1; bytes=stride=offset=0;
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
    fb=p;
    return 0;
fail:
    fprintf(stderr,"q2 video: framebuffer unavailable or unsupported\n");
    q2_video_close();
    return -1;
}
int q2_video_present(const uint32_t *src,size_t pitch)
{
    if (!fb) return -1;
    return q2_rotate_frame(fb+offset,stride,bytes/4-offset,src,pitch);
}

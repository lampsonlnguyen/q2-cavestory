/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/q2_video.h"
#include "../src/q2_touch_layout.h"
#include <assert.h>
#include <stdio.h>
#define S 336
static uint32_t dst[Q2_W*S+1], src[GAME_H*(GAME_W+2)];
static size_t at(size_t x,size_t y){return x*S+Q2_H-1-y;}

/* Reference: the original per-pixel rotation and framebuffer blending. */
static uint32_t ref_px(uint16_t v){
    unsigned r=v>>11,g=(v>>5)&63,b=v&31;
    return 0xff000000u|((r<<3|r>>2)<<16)|((g<<2|g>>4)<<8)|(b<<3|b>>2);
}
static int close_px(uint32_t a,uint32_t b){
    for(int sh=0;sh<24;sh+=8){int d=(int)((a>>sh)&255)-(int)((b>>sh)&255);if(d<-3||d>3)return 0;}
    return (a>>24)==(b>>24);
}
static uint16_t src16[GAME_H*(GAME_W+4)];
static uint32_t expect[Q2_W*Q2_H], screen[Q2_W*Q2_H];
static unsigned seed=12345;
static unsigned rnd(void){seed=seed*1103515245u+12345u;return seed>>8;}
static void random_frame(size_t pitch){
    for(size_t i=0;i<GAME_H*pitch;i++)src16[i]=(uint16_t)rnd();
}
static void reference(size_t pitch,int with_overlay){
    static uint32_t s32[GAME_H*GAME_W];
    for(size_t y=0;y<GAME_H;y++)for(size_t x=0;x<GAME_W;x++)s32[y*GAME_W+x]=ref_px(src16[y*pitch+x]);
    assert(q2_rotate_frame(expect,Q2_H,Q2_W*Q2_H,s32,GAME_W)==0);
    if(with_overlay)q2_draw_controls(expect,Q2_H,Q2_W*Q2_H);
}
static void check_screen(void){
    for(size_t i=0;i<Q2_W*Q2_H;i++)
        if(!close_px(screen[i],expect[i])){fprintf(stderr,"mismatch at %zu: %08x vs %08x\n",i,screen[i],expect[i]);assert(0);}
}
static void present_tests(void){
    size_t pitch=GAME_W+4;
    for(size_t i=0;i<Q2_W*Q2_H;i++)screen[i]=0x12345678;
    assert(q2_video_attach(screen,Q2_H,Q2_W*Q2_H)==0);
    q2_video_overlay(1);
    for(int f=0;f<4;f++){
        random_frame(pitch);
        q2_video_held(f==2?C_JUMP|C_LEFT:0);
        assert(q2_video_present16(src16,pitch)==0);
        reference(pitch,1);
        check_screen();
    }
    /* Hiding the overlay must clear it from the border area. */
    q2_video_overlay(0);
    random_frame(pitch);
    assert(q2_video_present16(src16,pitch)==0);
    reference(pitch,0);
    check_screen();
    random_frame(pitch);
    assert(q2_video_present16(src16,pitch)==0);
    reference(pitch,0);
    check_screen();
    q2_video_overlay(1);
    q2_video_held(0);
    q2_video_close();
}
int main(void){
    present_tests();
    size_t pitch=GAME_W+2;
    for(size_t i=0;i<sizeof(dst)/sizeof(*dst);i++) dst[i]=0xdeadbeef;
    src[0]=0xff0000; src[GAME_W-1]=0x00ff00;
    src[(GAME_H-1)*pitch]=0x0000ff;
    src[(GAME_H-1)*pitch+GAME_W-1]=0xabcdef;
    assert(q2_rotate_frame(dst,S,Q2_W*S,src,pitch)==0);
    assert(dst[at(27,40)]==0xffff0000);
    assert(dst[at(346,40)]==0xff00ff00);
    assert(dst[at(27,279)]==0xff0000ff);
    assert(dst[at(346,279)]==0xffabcdef);
    assert(dst[at(26,40)]==0xff000000);
    assert(dst[at(347,40)]==0xff000000);
    assert(dst[at(27,39)]==0xff000000);
    assert(dst[at(27,280)]==0xff000000);
    for(size_t x=0;x<Q2_W;x++)for(size_t y=Q2_H;y<S;y++)
        assert(dst[x*S+y]==0xdeadbeef);
    assert(dst[Q2_W*S]==0xdeadbeef);
    assert(q2_rotate_frame(dst,S,Q2_W*S-1,src,pitch)==-1);
    assert(q2_rotate_frame(dst,Q2_H-1,Q2_W*S,src,pitch)==-1);
    assert(q2_rotate_frame(dst,S,Q2_W*S,src,GAME_W-1)==-1);
    q2_draw_controls(dst,S,Q2_W*S);
    uint32_t idle=dst[at(51,257)];
    assert(idle!=0xff000000);
    assert(dst[at(18,224)]==0xff000000); /* cross, not a filled square */
    assert(dst[at(300,276)]!=0xff000000);
    assert(dst[at(342,238)]!=0xff000000);
    assert(dst[at(104,20)]!=0xff000000);
    assert(q2_rotate_frame(dst,S,Q2_W*S,src,pitch)==0);
    q2_video_held(C_LEFT);
    q2_draw_controls(dst,S,Q2_W*S);
    assert(((dst[at(25,250)]>>16)&255)>130); /* active amber arm */
    assert(dst[at(51,257)]==idle);
    assert(dst[Q2_W*S]==0xdeadbeef);
    puts("Q2 video rotation, borders, stride and bounds OK");
}

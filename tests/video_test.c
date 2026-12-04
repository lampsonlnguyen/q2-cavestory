/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/q2_video.h"
#include "../src/q2_touch_layout.h"
#include <assert.h>
#include <stdio.h>
#define S 336
static uint32_t dst[Q2_W*S+1], src[GAME_H*(GAME_W+2)];
static size_t at(size_t x,size_t y){return x*S+Q2_H-1-y;}
int main(void){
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

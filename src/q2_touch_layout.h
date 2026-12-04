/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef Q2_TOUCH_LAYOUT_H
#define Q2_TOUCH_LAYOUT_H
#include "q2_controls.h"
enum { PAD_X=18,PAD_Y=224,PAD_W=66 };
typedef struct { int x,y,w,h; unsigned key; int round; unsigned char glyph[7]; } q2_touch_button;
static const q2_touch_button q2_touch_buttons[]={
 {282,258,36,36,C_JUMP,1,{8,28,62,8,8,0,0}},
 {324,220,36,36,C_FIRE,1,{0,60,62,60,16,16,0}},
 {88,10,32,20,C_INV,0,{0,28,34,62,34,62,0}},
 {172,10,32,20,C_MAP,0,{0,54,42,42,42,54,0}},
 {256,10,32,20,C_PAUSE,0,{0,54,54,54,54,54,0}}
};
#define Q2_TOUCH_COUNT (sizeof q2_touch_buttons/sizeof q2_touch_buttons[0])
static inline unsigned q2_touch_hit(int x,int y){
 if(x<0||x>=375||y<0||y>=320)return 0;
 if(x>=PAD_X-8&&x<PAD_X+PAD_W+8&&y>=PAD_Y-8&&y<PAD_Y+PAD_W+8){
  unsigned v=0;int cell=PAD_W/3;
  if(x<PAD_X+cell)v|=C_LEFT;
  if(x>=PAD_X+2*cell)v|=C_RIGHT;
  if(y<PAD_Y+cell)v|=C_UP;
  if(y>=PAD_Y+2*cell)v|=C_DOWN;
  return v;
 }
 for(unsigned i=0;i<Q2_TOUCH_COUNT;i++){
  const q2_touch_button *c=&q2_touch_buttons[i];int pad=c->round?8:5;
  if(x<c->x-pad||x>=c->x+c->w+pad||y<c->y-pad||y>=c->y+c->h+pad)continue;
  if(c->round){int dx=2*(x-c->x)-c->w,dy=2*(y-c->y)-c->h,d=c->w+2*pad;if(dx*dx+dy*dy>d*d)continue;}
  return c->key;
 }
 return 0;
}
#endif

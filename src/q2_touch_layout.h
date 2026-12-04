/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef Q2_TOUCH_LAYOUT_H
#define Q2_TOUCH_LAYOUT_H
#include "q2_controls.h"
enum { PAD_X=12,PAD_Y=202,PAD_W=78,ROUND_W=34 };
typedef struct { int x,y,w,h; unsigned key; int round; unsigned char glyph[7]; } q2_touch_button;
static const q2_touch_button q2_touch_buttons[]={
 {287,243,34,34,C_JUMP,1,{0,28,34,34,34,28,0}},
 {329,205,34,34,C_FIRE,1,{0,34,20,8,20,34,0}},
 {76,12,40,22,C_INV,0,{0,28,8,8,8,28,0}},
 {167,12,40,22,C_MAP,0,{0,34,54,42,34,34,0}},
 {259,12,40,22,C_PAUSE,0,{0,62,0,62,0,62,0}}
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

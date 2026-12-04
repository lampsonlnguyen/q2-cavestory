/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "q2_controls.h"
#include <stdio.h>
#include <string.h>
static void change(q2_controls *c,unsigned *slot,unsigned value){
 unsigned old=c->physical|c->touch|c->pad|c->wheel;
 *slot=value; c->edges|=value&~old;
}
int q2_control_event(q2_controls *c,const char *line,unsigned now){
 char action,extra; int k,x,y;
 if(sscanf(line,"k %c %d %c",&action,&k,&extra)==2){
  if(action!='d'&&action!='u')return 0;
  c->pad_mode=0;
  unsigned bit=0;
  switch(k){case 170:bit=C_PAUSE;break;case 171:bit=c->menu?C_JUMP:C_FIRE;break;
   case 222:case 172:bit=c->menu?C_PAUSE:C_PREV;break;case 223:case 173:bit=c->menu?C_DOWN:C_NEXT;break;
   case 218:bit=C_JUMP;break;default:return 0;}
  if(k==170){if(action=='d'&&!c->return_down){c->return_down=1;c->return_at=now;}
   if(action=='u'){if(c->return_down&&now-c->return_at>=700)c->quit=1;c->return_down=0;}}
  unsigned clear=bit;
  if(k==222||k==172)clear=C_PAUSE|C_PREV;
  if(k==223||k==173)clear=C_DOWN|C_NEXT;
  if(k==171)clear=C_FIRE|C_JUMP;
  change(c,&c->physical,action=='d'?(c->physical&~clear)|bit:c->physical&~clear);return 1;
 }
 if(sscanf(line,"w %d %c",&k,&extra)==1){
  if(k){c->pad_mode=0;change(c,&c->wheel,k>0?(c->menu?C_UP:C_PREV):(c->menu?C_DOWN:C_NEXT));c->wheel_at=now;}return 1;
 }
 if(!strncmp(line,"t u",3)){change(c,&c->touch,0);return 1;}
 if(sscanf(line,"t %c %d %d %c",&action,&x,&y,&extra)==3&&(action=='d'||action=='m')){
  c->pad_mode=0;
  unsigned b=0;
  if(x>=0&&x<375&&y>=0&&y<320){
   if(x<108&&y>=208){
    int dx=x-54,dy=y-264;
    if(dx< -12)b|=C_LEFT;
    if(dx>12)b|=C_RIGHT;
    if(dy< -12)b|=C_UP;
    if(dy>12)b|=C_DOWN;
   } else if(y>=280&&x>=260)b=C_FIRE;
   else if(y<40)b=x<125?C_INV:x<250?C_MAP:C_PAUSE;
  }
  change(c,&c->touch,b);return 1;
 }
 return 0;
}
int q2_pad_event(q2_controls *c,const char *line){
 unsigned b;int lx,ly,rx,ry,lt,rt,n=0;
 if(sscanf(line,"p %x %d %d %d %d %d %d%n",&b,&lx,&ly,&rx,&ry,&lt,&rt,&n)!=7||
 strcmp(line+n,"\n")||b>0x7fff||lx< -32768||lx>32767||ly< -32768||ly>32767||
 rx< -32768||rx>32767||ry< -32768||ry>32767||lt<0||lt>1023||rt<0||rt>1023)return 0;
 unsigned v=0;
 if((b&0x2000)||lx<=-12000)v|=C_LEFT;
 if((b&0x4000)||lx>=12000)v|=C_RIGHT;
 if((b&0x800)||ly<=-12000)v|=C_UP;
 if((b&0x1000)||ly>=12000)v|=C_DOWN;
 if(b&1)v|=C_JUMP;
 if(b&6)v|=C_FIRE;
 if(b&8)v|=C_INV;
 if(b&0x10)v|=C_PREV;
 if(b&0x20)v|=C_NEXT;
 if(b&0x40)v|=C_MAP;
 if(b&0x80)v|=C_PAUSE;
 if(v)c->pad_mode=1;
 change(c,&c->pad,v);return 1;
}
void q2_touch_cancel(q2_controls *c){
 c->edges &= ~(c->touch & ~(c->physical|c->pad|c->wheel));
 c->touch=0;
}
void q2_control_menu(q2_controls *c,int menu){
 if(c->menu==menu)return;
 c->menu=menu;
 c->physical&=~(C_PREV|C_NEXT|C_UP|C_DOWN|C_FIRE|C_JUMP|C_PAUSE);
 c->wheel=0;
 c->edges&=~(C_PREV|C_NEXT|C_UP|C_DOWN|C_FIRE|C_JUMP|C_PAUSE);
}
unsigned q2_control_sample(q2_controls *c,unsigned now){
 if(c->return_down&&now-c->return_at>=700)c->quit=1;
 if(c->wheel&&now-c->wheel_at>=120)c->wheel=0;
 unsigned b=c->physical|c->touch|c->pad|c->wheel|c->edges;
 c->edges=0;return b;
}

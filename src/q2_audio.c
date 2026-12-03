/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "q2_audio.h"
unsigned q2_audio_volume(const char *s){
 if(!s||!*s||*s=='h')return 100;
 unsigned n=0;
 for(;*s;s++){
  if(*s<'0'||*s>'9')return 100;
  n=n*10+(unsigned)(*s-'0');
  if(n>100)return 100;
 }
 return n;
}
void q2_audio_transform(int16_t *p,size_t frames,unsigned volume,int mono,int swap){
 if(volume>100)volume=100;
 for(size_t i=0;i<frames;i++,p+=2){
  int32_t l=p[0],r=p[1];
  if(mono)l=r=(l+r)/2;
  if(swap){int32_t t=l;l=r;r=t;}
  p[0]=(int16_t)(l*(int32_t)volume/100);
  p[1]=(int16_t)(r*(int32_t)volume/100);
 }
}

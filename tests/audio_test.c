/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/q2_audio.h"
#include <assert.h>
int main(void){
 int16_t a[]={32767,-32768,12000,-4000};
 q2_audio_transform(a,2,50,0,1);
 assert(a[0]==-16384&&a[1]==16383&&a[2]==-2000&&a[3]==6000);
 int16_t b[]={30000,10000,-32768,-32768};
 q2_audio_transform(b,2,100,1,0);
 assert(b[0]==20000&&b[1]==20000&&b[2]==-32768&&b[3]==-32768);
 q2_audio_transform(b,2,0,0,0);
 assert(!b[0]&&!b[1]&&!b[2]&&!b[3]);
 assert(q2_audio_volume("25")==25&&q2_audio_volume("h25")==100);
 assert(q2_audio_volume("9999999999999")==100&&q2_audio_volume("x")==100);
 return 0;
}

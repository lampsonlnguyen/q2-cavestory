/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/q2_controls.h"
#include <assert.h>
int main(void){
 q2_controls c={0};
 assert(q2_control_event(&c,"t d 10 264",10));
 assert(q2_control_event(&c,"k d 218",11));
 assert(q2_control_event(&c,"k d 171",12));
 assert(q2_control_sample(&c,13)==(C_LEFT|C_JUMP|C_FIRE));
 assert(q2_control_event(&c,"k u 171",14));
 assert(q2_control_sample(&c,15)==(C_LEFT|C_JUMP));
 assert(q2_pad_event(&c,"p 4005 0 -13000 0 0 0 0\n"));
 assert(q2_control_sample(&c,16)==(C_LEFT|C_RIGHT|C_UP|C_JUMP|C_FIRE));
 assert(!q2_pad_event(&c,"p 4005 99999 0 0 0 0 0\n"));
 assert(q2_pad_event(&c,"p 0 0 0 0 0 0 0\n"));
 assert(q2_control_sample(&c,17)==(C_LEFT|C_JUMP));
 assert(q2_control_event(&c,"w -8",20));
 assert(q2_control_sample(&c,21)&C_NEXT);
 assert(!(q2_control_sample(&c,150)&C_NEXT));
 assert(q2_control_event(&c,"k d 170",200));
 q2_control_sample(&c,900);assert(c.quit);
 q2_controls menu={0};
 q2_control_menu(&menu,1);
 assert(q2_control_event(&menu,"w 8",100));
 assert(q2_control_sample(&menu,101)&C_UP);
 assert(q2_control_event(&menu,"k d 223",102));
 assert(q2_control_sample(&menu,103)&C_DOWN);
 assert(q2_control_event(&menu,"k d 222",104));
 assert(q2_control_sample(&menu,105)&C_PAUSE);
 assert(q2_control_event(&menu,"k u 222",106));
 assert(q2_control_event(&menu,"k d 171",107));
 assert(q2_control_sample(&menu,108)&C_JUMP);
 assert(q2_control_event(&menu,"k d 218",108));
 assert(q2_control_event(&menu,"k u 171",109));
 assert(q2_control_sample(&menu,110)&C_JUMP);
 q2_control_menu(&menu,0);
 assert(!(q2_control_sample(&menu,111)&(C_UP|C_DOWN|C_JUMP)));
 q2_controls touch={0};
 assert(q2_control_event(&touch,"t d 10 264",1));
 q2_touch_cancel(&touch);
 assert(q2_control_sample(&touch,2)==0);
 assert(q2_pad_event(&touch,"p 1 0 0 0 0 0 0\n"));
 assert(touch.pad_mode);
 assert(q2_pad_event(&touch,"p 0 0 0 0 0 0 0\n"));
 assert(touch.pad_mode);
 assert(q2_control_event(&touch,"t d 10 264",3));
 assert(!touch.pad_mode);
 return 0;
}

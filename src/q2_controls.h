/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef Q2_CONTROLS_H
#define Q2_CONTROLS_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { C_LEFT=1,C_RIGHT=2,C_UP=4,C_DOWN=8,C_JUMP=16,C_FIRE=32,
 C_PREV=64,C_NEXT=128,C_INV=256,C_MAP=512,C_PAUSE=1024 };
typedef struct { unsigned physical,touch,pad,wheel,edges,return_at,wheel_at;
 unsigned held[5];
 int return_down,quit,menu,pad_mode; } q2_controls;
int q2_control_event(q2_controls *c,const char *line,unsigned now);
int q2_pad_event(q2_controls *c,const char *line);
void q2_touch_cancel(q2_controls *c);
void q2_control_menu(q2_controls *c,int menu);
unsigned q2_control_sample(q2_controls *c,unsigned now);
#ifdef __cplusplus
}
#endif
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef Q2_VIDEO_H
#define Q2_VIDEO_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Native landscape 375x320; physical rows are rotated. */
enum { Q2_W=375, Q2_H=320, GAME_W=320, GAME_H=240 };
int q2_rotate_frame(uint32_t *dst, size_t stride, size_t words,
                    const uint32_t *src, size_t pitch);
void q2_draw_controls(uint32_t *dst,size_t stride,size_t words);
void q2_video_overlay(int visible);
void q2_video_held(unsigned held);
int q2_video_attach(uint32_t *mem,size_t stride,size_t words);
int q2_video_open(void);
int q2_video_present(const uint32_t *src, size_t pitch);
int q2_video_present16(const uint16_t *src, size_t pitch);
void q2_video_close(void);
#ifdef __cplusplus
}
#endif
#endif

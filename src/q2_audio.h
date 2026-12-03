/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef Q2_AUDIO_H
#define Q2_AUDIO_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
void q2_audio_transform(int16_t *samples,size_t frames,unsigned volume,int mono,int swap);
unsigned q2_audio_volume(const char *value);
#ifdef __cplusplus
}
#endif
#endif

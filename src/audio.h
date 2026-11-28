/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PEGO_AUDIO_H
#define PEGO_AUDIO_H
#include "ps.h"
enum { CUE_SHOOT,CUE_HIT,CUE_ORANGE,CUE_FREE,CUE_POWER,CUE_WIN,CUE_LOSE,CUE_MULTI,CUE_PYRAMID,CUE_BLAST,CUE_FLIPPERS,CUE_SPOOKY,CUE_FLOWER,CUE_SPIN,CUE_FIRE,CUE_ZEN,CUE_FLIP,CUE_ODE,CUE_COUNT };
typedef struct { Sound cue[CUE_COUNT]; uint8_t *storage[CUE_COUNT]; } Audio;
int audio_decode(Audio *a,const uint8_t *data,unsigned len);
void audio_free(Audio *a);
#endif

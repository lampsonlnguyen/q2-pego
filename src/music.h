/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PEGO_MUSIC_H
#define PEGO_MUSIC_H
#include <stdio.h>
#include <stdint.h>
#define MUSIC_BUFFER 4096
typedef struct {
    FILE *file;
    uint8_t buf[MUSIC_BUFFER];
    unsigned pos,len;
} MusicStream;
int music_open(MusicStream *s,const char *path);
void music_close(MusicStream *s);
int music_sample(MusicStream *s);
int snd_music_start(const char *path);
void snd_music_pause(int pause);
void snd_music_stop(void);
void snd_music_volume(int percent);
#endif

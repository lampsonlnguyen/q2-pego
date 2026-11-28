/* SPDX-License-Identifier: GPL-3.0-only */
#include "music.h"
void music_close(MusicStream *s) {
    if(s->file) fclose(s->file);
    s->file=0;s->pos=s->len=0;
}
int music_open(MusicStream *s,const char *path) {
    music_close(s);
    FILE *f=fopen(path,"rb");
    if(!f) return 0;
    if(fseek(f,0,SEEK_END) || ftell(f)<MUSIC_BUFFER || fseek(f,0,SEEK_SET)) {
        fclose(f);return 0;
    }
    s->file=f;return 1;
}
/* U8 mono at 22050 Hz, looping. At most one refill + one rewind per sample. */
int music_sample(MusicStream *s) {
    if(!s->file) return 0;
    if(s->pos==s->len) {
        s->pos=0;s->len=(unsigned)fread(s->buf,1,sizeof s->buf,s->file);
        if(!s->len) {
            if(fseek(s->file,0,SEEK_SET)) {music_close(s);return 0;}
            s->len=(unsigned)fread(s->buf,1,sizeof s->buf,s->file);
            if(!s->len) {music_close(s);return 0;}
        }
    }
    return (int)s->buf[s->pos++]-128;
}

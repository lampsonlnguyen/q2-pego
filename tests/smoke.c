/* SPDX-License-Identifier: GPL-3.0-only */
/* Drive game_main with deterministic time, real gfx/ZIP, fake platform.
 * No real hardware or original assets needed for CI. */
#include "pego.h"
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
static uint64_t clock_us;
static unsigned frames,changes,last_hash,event_i,errors,starts,stops,pauses;
static uint32_t pixels[VIEW_W*VIEW_H];
static const struct {unsigned ms;int kind,a,b,c;} events[]={
    {4,'k',1,K_CENTRE,0},{8,'k',1,K_NEXT,0},{16,'k',1,K_CENTRE,0},{24,'k',1,K_PREV,0},
    {40,'k',1,K_CENTRE,0}, {70,'k',1,K_CENTRE,0}, {100,'w',-8,0,0},
    {200,'k',1,K_CENTRE,0},{800,'k',1,K_PLAY,0},
    {1000,'k',1,K_CENTRE,0},{1800,'k',1,K_RETURN,0},
    {2000,'k',1,K_RETURN,0},{2200,'k',1,K_RETURN,0}};
uint64_t now_us(void){return clock_us;}
void sleep_us(unsigned us){clock_us+=us;}
int quit_asked(void){return clock_us>4000000;}
int next_event(int *k,int *a,int *b,int *c){
    if(event_i>=sizeof events/sizeof events[0] || clock_us<events[event_i].ms*1000u)return 0;
    *k=events[event_i].kind;*a=events[event_i].a;*b=events[event_i].b;*c=events[event_i++].c;return 1;
}
void present(const uint32_t *frame){
    unsigned h=2166136261u;
    for(int i=0;i<VIEW_W*VIEW_H;i+=17)h=(h^frame[i])*16777619u;
    if(frames && h!=last_hash)changes++;
    last_hash=h;frames++;
}
void logf_(const char *fmt,...){va_list ap;va_start(ap,fmt);vfprintf(stderr,fmt,ap);va_end(ap);fputc('\n',stderr);}
void ui_label(const char *s,int cx,int y,int scale,uint32_t color){
    /* Platform font deliberately stubbed; real board drawing is unchanged. */
    rect(cx-(int)strlen(s)*scale/2,y,(int)strlen(s)*scale,scale,color,256);
}
void message(const char *title,const char *body){fprintf(stderr,"%s: %s\n",title,body);errors++;}
int snd_play(const Sound *s,int vol,int pan,int loop){(void)s;(void)vol;(void)pan;(void)loop;return 0;}
void snd_shutdown(void){}
void snd_stop_all(void){}
int snd_music_start(const char *path){(void)path;starts++;return 1;}
void snd_music_pause(int pause){(void)pause;pauses++;}
void snd_music_stop(void){stops++;}
int main(void){
    fb=pixels;clip_reset();
    assert(game_main()==0);
    assert(!errors && event_i==sizeof events/sizeof events[0]);
    assert(frames>20 && changes>10 && starts==1 && stops>=1 && pauses==2);
    printf("Game loop smoke: %u frames, %u changed, menu/aim/fire/pause/resume/back/exit OK\n",frames,changes);
    return 0;
}

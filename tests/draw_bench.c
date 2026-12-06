/* SPDX-License-Identifier: GPL-3.0-only */
/* Host draw-cost benchmark: the real game.c draw() with every art flag on,
 * synthetic (non-game) pixels and a dense board. The hash pins the output so
 * renderer optimisations can be checked for pixel-identical frames. Host CPU
 * time only; the Q2 is much slower, so compare runs, not absolute numbers. */
#define _GNU_SOURCE
#include "../src/game.c"
#include <time.h>
#include <stdarg.h>
static uint32_t pix[VIEW_W*VIEW_H];
uint64_t now_us(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000000ull+t.tv_nsec/1000;}
void sleep_us(unsigned us){(void)us;}
int quit_asked(void){return 1;}
int next_event(int*k,int*a,int*b,int*c){(void)k;(void)a;(void)b;(void)c;return 0;}
static unsigned long long hash=1469598103934665603ull;
void present(const uint32_t *f){if(!getenv("NOHASH"))for(int i=0;i<VIEW_W*VIEW_H;i++)hash=(hash^f[i])*1099511628211ull;}
void logf_(const char *fmt,...){(void)fmt;}
void ui_label(const char *s,int cx,int y,int scale,uint32_t color){(void)s;(void)cx;(void)y;(void)scale;(void)color;}
void message(const char *a,const char *b){(void)a;(void)b;}
int snd_play(const Sound *s,int v,int p,int l){(void)s;(void)v;(void)p;(void)l;return 0;}
void snd_shutdown(void){} void snd_stop_all(void){}
int snd_music_start(const char *p){(void)p;return 1;} void snd_music_pause(int p){(void)p;}
void snd_music_stop(void){} void snd_music_volume(int p){(void)p;}
static void fillart(uint32_t *a,unsigned n){for(unsigned i=0;i<n;i++){uint32_t h=i*2654435761u;h^=h>>13;h*=0x5bd1e995u;h^=h>>15;a[i]=h;}}
int main(int argc,char**argv){
  (void)game_main;
  fb=pix;clip_reset();
  fillart(atlas,sizeof atlas/4);fillart(small_font,sizeof small_font/4);fillart(score_font,sizeof score_font/4);
  fillart(ui_art,sizeof ui_art/4);fillart(portraits,sizeof portraits/4);fillart(backdrop,sizeof backdrop/4);
  atlas_ok=font_ok=score_ok=ui_ok=portraits_ok=1;
  memset(&g,0,sizeof g);g.n=0;
  for(int i=0;i<100;i++){Peg*p=&g.peg[g.n++];p->x=55+(i%10)*28;p->y=70+(i/10)*19;p->r=4;p->color=p->base_color=i%4==0?2:1;}
  for(int i=0;i<40;i++){Peg*p=&g.peg[g.n++];p->x=60+(i%8)*34;p->y=95+(i/8)*40;p->r=4;p->half=10;p->angle=.3f*i;p->color=p->base_color=1;}
  game_reset(&g);
  int N=argc>1?atoi(argv[1]):2000;
  /* aiming frames */
  uint64_t t=now_us();for(int i=0;i<N;i++){g.angle=-1+2.0f*i/N;guide_at=0;draw();}
  double aim=(now_us()-t)/(double)N;
  game_fire_preview(&g);
  t=now_us();for(int i=0;i<N;i++){game_tick(&g,1.0f/120);game_tick(&g,1.0f/120);if(!g.flying)game_fire_preview(&g);draw();}
  double fly=(now_us()-t)/(double)N;
  printf("hash=%016llx ",hash);printf("draw: aiming %.1f us/frame, flying %.1f us/frame\n",aim,fly);
  return 0;
}

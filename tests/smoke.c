/* SPDX-License-Identifier: GPL-3.0-only */
/* Drive game_main with deterministic time, real gfx/ZIP, fake platform.
 * No real hardware or original assets needed for CI. */
#include "pego.h"
#include "wheel.h"
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
static uint64_t clock_us;
static unsigned frames,changes,last_hash,event_i,errors,starts,stops,pauses;
static uint32_t pixels[VIEW_W*VIEW_H];
typedef struct {unsigned ms;int kind,a,b,c;} Event;
static const Event adventure_events[]={
    {4,'k',1,K_CENTRE,0},{8,'k',1,K_NEXT,0},{16,'k',1,K_CENTRE,0},{24,'k',1,K_PREV,0},
    {40,'k',1,K_CENTRE,0}, {70,'k',1,K_CENTRE,0}, {100,'w',-8,0,0},
    {200,'k',1,K_CENTRE,0},{800,'k',1,K_PLAY,0},
    {1000,'k',1,K_CENTRE,0},{1800,'k',1,K_RETURN,0},
    {2000,'k',1,K_RETURN,0},{2200,'k',1,K_RETURN,0}};
static const Event quick_events[]={
    {4,'k',1,K_NEXT,0},{12,'k',1,K_CENTRE,0},{40,'k',1,K_CENTRE,0},{70,'k',1,K_CENTRE,0},
    {100,'w',-8,0,0},{200,'k',1,K_CENTRE,0},{800,'k',1,K_PLAY,0},{1000,'k',1,K_CENTRE,0},
    {1800,'k',1,K_RETURN,0},{2000,'k',1,K_RETURN,0},{2200,'k',1,K_RETURN,0}};
static const Event challenge_events[]={
    {4,'k',1,K_NEXT,0},{8,'k',1,K_NEXT,0},{12,'k',1,K_CENTRE,0},{40,'k',1,K_CENTRE,0},{70,'k',1,K_CENTRE,0},
    {100,'w',-8,0,0},{200,'k',1,K_CENTRE,0},{800,'k',1,K_PLAY,0},{1000,'k',1,K_CENTRE,0},
    {1800,'k',1,K_RETURN,0},{2000,'k',1,K_RETURN,0},{2200,'k',1,K_RETURN,0}};
static const Event duel_events[]={
    {4,'w',-84,0,0},{12,'k',1,K_CENTRE,0},{20,'w',140,0,0},
    {40,'k',1,K_CENTRE,0},{70,'k',1,K_CENTRE,0},{100,'k',1,K_CENTRE,0},
    {200,'k',1,K_CENTRE,0},{800,'k',1,K_PLAY,0},{1000,'k',1,K_CENTRE,0},
    {23000,'k',1,K_RETURN,0},{23200,'k',1,K_RETURN,0},{23400,'k',1,K_RETURN,0}};
static const Event audio_events[]={
    {4,'w',-112,0,0},{12,'k',1,K_CENTRE,0},{20,'k',1,K_NEXT,0},{28,'k',1,K_CENTRE,0},{40,'k',1,K_NEXT,0},
    {70,'w',-28,0,0},{100,'k',1,K_PREV,0},{200,'k',1,K_CENTRE,0},
    {250,'w',-28,0,0},{300,'k',1,K_CENTRE,0},
    {400,'k',1,K_RETURN,0},{500,'k',1,K_RETURN,0},{600,'k',1,K_RETURN,0}};
static const Event resume_events[]={
    {4,'w',-112,0,0},{12,'k',1,K_CENTRE,0},{28,'k',1,K_CENTRE,0},{100,'w',-8,0,0},
    {200,'k',1,K_CENTRE,0},{800,'k',1,K_PLAY,0},{1000,'k',1,K_CENTRE,0},
    {1800,'k',1,K_RETURN,0},{2000,'k',1,K_RETURN,0},{2200,'k',1,K_RETURN,0}};
static const Event *events;
static int resumed,missing_label,wrong_label,path_label,more_title,home_rows;
static int cpu_shots,duel_mode;
static unsigned event_count;
static int last_orange;
uint64_t now_us(void){return clock_us;}
void sleep_us(unsigned us){clock_us+=us;}
int quit_asked(void){return clock_us>(duel_mode?25000000u:4000000u);}
int next_event(int *k,int *a,int *b,int *c){
    if(event_i>=event_count || clock_us<events[event_i].ms*1000u)return 0;
    *k=events[event_i].kind;*a=events[event_i].a;*b=events[event_i].b;*c=events[event_i++].c;return 1;
}
void present(const uint32_t *frame){
    unsigned h=2166136261u;
    for(int i=0;i<VIEW_W*VIEW_H;i+=17)h=(h^frame[i])*16777619u;
    if(frames && h!=last_hash)changes++;
    last_hash=h;frames++;
}
void logf_(const char *fmt,...){
    char buf[256];va_list ap;va_start(ap,fmt);vsnprintf(buf,sizeof buf,fmt,ap);va_end(ap);
    fputs(buf,stderr);fputc('\n',stderr);
    if(!strcmp(buf,"Duel CPU shot"))cpu_shots++;
    if(!strncmp(buf,"Resumed adventure stage ",24))resumed++;
    int stage,objects,orange;
    if(sscanf(buf,"Loaded stage %d: %d objects, %d orange",&stage,&objects,&orange)==3)last_orange=orange;
}
void ui_label(const char *s,int cx,int y,int scale,uint32_t color){
    if(!strcmp(s,"NO IPG FOUND"))missing_label++;
    if(!strcmp(s,"WRONG IPG"))wrong_label++;
    if(!strcmp(s,"SD CARD / .PEGO"))path_label++;
    if(!strcmp(s,"OPTIONS") && cx==278 && y==117)more_title++;
    if(!strcmp(s,"ADVENTURE") && cx==278 && y==117)home_rows++;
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
void snd_music_volume(int percent){assert(percent>=0 && percent<=100);}
static void effect_test(void){
    /* This fixture includes the real atlas's opaque-black matte, a dim
     * glow, a transparent colored pixel and a saturated highlight. */
    const uint32_t art[]={0xff000000u,0xff113344u,0x00ffffffu,0xffffffffu,0x80102040u};
    const uint32_t base=0x345678u;
    fb=pixels;clip_reset();fill(base);
    game_effect_cell(art,5,1,0,0,5,1,102.5f,100.5f,1,0);
    assert(fb[100*VIEW_W+100]==base);
    assert(fb[100*VIEW_W+101]==0x4589bcu);
    assert(fb[100*VIEW_W+102]==base);
    assert(fb[100*VIEW_W+103]==0xffffffu);
    assert(fb[100*VIEW_W+104]==0x3c6698u);
    assert(fb[99*VIEW_W+101]==base && fb[100*VIEW_W+105]==base);
    /* Scaled, rotated and clipped effects must also leave black unchanged. */
    fill(base);game_effect_cell(art,5,1,0,0,1,1,0,0,4,PI/4);
    for(int i=0;i<VIEW_W*VIEW_H;i++)assert(fb[i]==base);
    puts("Additive effect transparency passed");
}
int main(int argc,char **argv){
    effect_test();
    FILE *cfg=tmpfile();assert(cfg);
    fputs("[OTHER]\nWHEELSENSITIVITY=200\n[Q2POD]\nWHEELSENSITIVITY=100\n",cfg);
    rewind(cfg);assert(wheel_config(cfg)==100);fclose(cfg);
    assert(wheel_config(NULL)==50 && wheel_units_for(50)==448 && wheel_units_for(100)==224 && wheel_units_for(200)==112);
    Wheel w={0};
    assert(wheel_rows(&w,-27,50,4,5,10)==0);
    assert(wheel_rows(&w,-1,50,4,5,20)==1);
    assert(wheel_rows(&w,-20,50,4,5,30)==0);
    assert(wheel_rows(&w,28,50,4,5,40)==-1);
    assert(wheel_rows(&w,-112,50,4,5,50)==4);
    assert(wheel_rows(&w,-7,200,8,2,60)==1);
    wheel_reset(&w);
    for(unsigned t=100;t<=400;t+=100)assert(wheel_rows(&w,-28,50,1,55,t)==(t==400?2:1));
    assert(wheel_rows(&w,-28,50,1,55,541)==1);
    puts("Q2 Pod wheel sensitivity and list ramp passed");
    if(argc>1 && (!strcmp(argv[1],"missing") || !strcmp(argv[1],"invalid"))){
        int invalid=!strcmp(argv[1],"invalid");
        Event leave={20,'k',1,invalid?K_RETURN:K_CENTRE,0};
        events=&leave;event_count=1;fb=pixels;clip_reset();
        assert(game_main()==1 && !errors && event_i==1 && frames==2);
        assert(missing_label==!invalid && wrong_label==invalid && path_label==1);
        printf("Themed IPG screen: %s passed\n",argv[1]);return 0;
    }
    if(argc>1 && !strcmp(argv[1],"more-empty")){
        static const Event empty_events[]={{4,'w',-112,0,0},{12,'k',1,K_CENTRE,0},
            {40,'k',1,K_CENTRE,0},{80,'k',1,K_RETURN,0},{120,'k',1,K_RETURN,0},{160,'k',1,K_RETURN,0}};
        events=empty_events;event_count=sizeof empty_events/sizeof empty_events[0];
        fb=pixels;clip_reset();assert(game_main()==0 && event_i==event_count && !errors && !starts);
        assert(more_title>=2 && home_rows>=2);puts("Compact More menu without checkpoint passed");return 0;
    }
    int mode=argc>1 && !strcmp(argv[1],"quick")?1:argc>1 && !strcmp(argv[1],"challenge")?2:argc>1 && !strcmp(argv[1],"duel")?3:argc>1 && !strcmp(argv[1],"audio")?4:argc>1 && !strcmp(argv[1],"resume")?5:0;
    if(mode==1){events=quick_events;event_count=sizeof quick_events/sizeof quick_events[0];}
    else if(mode==2){events=challenge_events;event_count=sizeof challenge_events/sizeof challenge_events[0];}
    else if(mode==3){duel_mode=1;events=duel_events;event_count=sizeof duel_events/sizeof duel_events[0];}
    else if(mode==4){events=audio_events;event_count=sizeof audio_events/sizeof audio_events[0];}
    else if(mode==5){events=resume_events;event_count=sizeof resume_events/sizeof resume_events[0];}
    else {events=adventure_events;event_count=sizeof adventure_events/sizeof adventure_events[0];}
    fb=pixels;clip_reset();
    assert(game_main()==0);
    assert(!errors && event_i==event_count);
    if(mode==4){
        assert(frames>=7 && changes>=6 && !starts && !pauses && more_title>=2 && home_rows>=2);
        FILE *file=fopen("audio.txt","r");int m,s,on;
        assert(file && fscanf(file,"PEGOA1 %d %d %d",&m,&s,&on)==3);fclose(file);
        assert(m==85 && s==65 && on==0);
        puts("Audio settings navigation and persisted values passed");return 0;
    }
    assert(frames>20 && changes>10 && starts==1 && stops>=1 && pauses==2);
    if(mode==2)assert(last_orange==35);
    if(mode==5)assert(resumed==1 && more_title>=1);
    if(mode==3) {
        assert(cpu_shots>0);
        FILE *save=fopen("progress.txt","r");int n=0;
        assert(save && fscanf(save,"PEGO1 %d",&n)==1 && n==5);fclose(save);
    } else if(mode) {
        FILE *save=fopen("progress.txt","r");
        assert(!save);
    }
    printf("Game loop smoke mode %d: %u frames, %u changed, menu/aim/fire/pause/resume/back/exit OK\n",mode,frames,changes);
    return 0;
}

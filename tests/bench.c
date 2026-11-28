/* SPDX-License-Identifier: GPL-3.0-only */
/* Host CPU-time measurements; not a substitute for measuring the Q2. */
#include "pego.h"
#include "duel.h"
#include "catalog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdarg.h>
void logf_(const char *fmt,...) {
    va_list ap;va_start(ap,fmt);vfprintf(stderr,fmt,ap);va_end(ap);fputc('\n',stderr);
}
static Game initial,live;
static AimSearch search;
static double ms(clock_t t){return 1000.0*(clock()-t)/CLOCKS_PER_SEC;}
static void fixture(void){
    memset(&initial,0,sizeof initial);
    initial.n=132;initial.mover_count=1;
    initial.movers[0].mode=2;initial.movers[0].period=600;initial.movers[0].radius=25;
    for(int i=0;i<100;i++){
        Peg *p=&initial.peg[i];
        p->x=p->initial_x=55+(i%10)*28;p->y=p->initial_y=70+(i/10)*19;
        p->r=4;p->color=i%4==0?2:1;p->collidable=p->visible=p->alive=1;
        if(i%5==0)p->mover=1;
    }
    for(int i=100;i<initial.n;i++){
        Peg *p=&initial.peg[i];
        p->x=p->initial_x=62+((i-100)%8)*34;p->y=p->initial_y=85+((i-100)/8)*49;
        p->kind=3;p->collidable=p->visible=p->alive=1;p->count=5;
        p->points[0]=(LevelPoint){-6,-2};p->points[1]=(LevelPoint){6,-2};
        p->points[2]=(LevelPoint){6,2};p->points[3]=(LevelPoint){-6,2};p->points[4]=p->points[0];
        if(i%2==0)p->mover=1;
    }
    game_reset(&initial);
}
static void run(const char *name,int shots){
    unsigned ticks=0,checksum=0;
    clock_t begin=clock();
    for(int i=0;i<shots;i++){
        live=initial;live.angle=-1.2f+2.4f*(i%23)/22.0f;game_fire(&live);
        for(int j=0;j<2400 && live.flying;j++){game_tick(&live,1.0f/120);ticks++;}
        checksum+=(unsigned)live.score+(unsigned)live.orange;
    }
    double shot_ms=ms(begin);
    live=initial;
    begin=clock();
    for(int i=0;i<12000;i++)game_tick(&live,1.0f/120);
    double idle_ms=ms(begin);
    begin=clock();aim_search_begin(&search,&initial,2,123);
    unsigned slices=0;double max_slice=0;
    int done;
    do {
        clock_t slice=clock();done=aim_search_step(&search,&initial,32);
        double elapsed=ms(slice);if(elapsed>max_slice)max_slice=elapsed;slices++;
    }while(!done);
    double search_ms=ms(begin);
    printf("%s: ticks=%u sim_ms=%.2f sim_us_per_tick=%.2f idle_us_per_tick=%.2f ai_ms=%.2f slices=%u max_slice_ms=%.3f checksum=%u\n",
        name,ticks,shot_ms,ticks?1000*shot_ms/ticks:0,1000*idle_ms/12000,search_ms,slices,max_slice,checksum);
}
int main(int argc,char **argv){
    printf("Host benchmark: Game=%zu bytes, AimSearch=%zu bytes\n",sizeof(Game),sizeof(AimSearch));
    fixture();run("dense synthetic board",100);
    if(argc<2)return 0;
    Zip *z=zip_open(argv[1]);if(!z)return 2;
    static Catalog cat;BoardDevices dev;unsigned n=0;
    uint8_t *p=zip_read(z,"stages_en.cfg",&n);int ok=catalog_parse(&cat,p,n);free(p);
    p=zip_read(z,"_base.lev",&n);ok=ok && decode_devices(&dev,p,n);free(p);
    if(!ok){zip_close(z);return 2;}
    for(int i=0;i<cat.count;i++){
        char path[48];snprintf(path,sizeof path,"%s.lev",cat.level[i].stem);
        p=zip_read(z,path,&n);ok=parse_level(&initial,p,n);free(p);
        initial.devices=dev;
        if(!ok || !prepare_adventure(&initial,cat.level[i].chapter<10?cat.level[i].chapter:i%10,(unsigned)i+1)){
            fprintf(stderr,"Failed board %s\n",path);zip_close(z);return 2;
        }
        run(path,12);
    }
    zip_close(z);return 0;
}

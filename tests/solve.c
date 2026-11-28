/* SPDX-License-Identifier: GPL-3.0-only */
/* Host-only legal-shot search. An unsolved board is inconclusive, not
 * proof that it is impossible. Never edits pegs or grants extra balls. */
#include "pego.h"
#include "catalog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
void logf_(const char *fmt,...) {(void)fmt;}
static Game initial,live,trial,choice;
static int shot(Game *g,float angle,int wait,int flip) {
    for(int t=0;t<wait;t++)game_tick(g,1.0f/120);
    g->angle=angle;game_fire(g);
    if(!g->flying)return 0;
    for(int t=0;t<3000 && g->flying;t++) {
        if(g->flippers)game_flip(g,flip?(t%36<18):1);
        game_tick(g,1.0f/120);
    }
    int orange=0;
    for(int i=0;i<g->n;i++)orange+=g->peg[i].alive && g->peg[i].color==2;
    return !g->flying && orange==g->orange && g->x>=-10000 &&
        g->x<=10000 && g->y>=-10000 && g->y<=10000;
}
static int solve(const Game *board,int tries) {
    int best_left=board->orange;
    for(int attempt=0;attempt<tries;attempt++){
        live=*board;
        for(int turn=0;turn<64 && !live.outcome;turn++){
            int best=INT_MIN,found=0;
            for(int a=0;a<29;a++) {
                float angle=-1.36f+2.72f*a/28.0f;
                if(attempt)angle=clampf(angle+((attempt%3)-1)*.025f,-1.36f,1.36f);
                trial=live;
                if(!shot(&trial,angle,(attempt*19+a*7+turn*11)%60,attempt&1))continue;
                int value=(live.orange-trial.orange)*200000+
                    (trial.balls-live.balls)*55000+(trial.score-live.score)/8;
                if(trial.outcome>0)value=INT_MAX;
                else if(trial.outcome<0)value-=20000000;
                if(!found || value>best){best=value;choice=trial;found=1;}
                if(best==INT_MAX)break;
            }
            if(!found)break;
            live=choice;
            if(live.orange<best_left)best_left=live.orange;
        }
        if(live.outcome>0)return 0;
    }
    return best_left?best_left:-1;
}
int main(int argc,char **argv) {
    if(argc==1) {
        memset(&initial,0,sizeof initial);initial.n=1;
        initial.peg[0]=(Peg){.x=SHOOT_X,.y=100,.r=5,.color=2};
        game_reset(&initial);
        if(solve(&initial,1)!=0)return 1;
        puts("Completion verifier synthetic fixture passed");return 0;
    }
    if(argc>3){fprintf(stderr,"usage: solve-test IPG [attempts-per-board]\n");return 2;}
    int tries=argc==3?atoi(argv[2]):2;
    if(tries<1 || tries>20)return 2;
    Zip *z=zip_open(argv[1]);if(!z)return 2;
    static Catalog cat;BoardDevices dev;unsigned n=0;
    uint8_t *p=zip_read(z,"stages_en.cfg",&n);
    int ok=catalog_parse(&cat,p,n);free(p);
    if(!ok || cat.count!=CATALOG_MAX){zip_close(z);return 2;}
    p=zip_read(z,"_base.lev",&n);ok=decode_devices(&dev,p,n);free(p);
    if(!ok){zip_close(z);return 2;}
    int won=0,failed=0;
    for(int i=0;i<cat.count;i++){
        char path[48];snprintf(path,sizeof path,"%s.lev",cat.level[i].stem);
        p=zip_read(z,path,&n);ok=parse_level(&initial,p,n);free(p);
        initial.devices=dev;
        if(!ok || !prepare_adventure(&initial,cat.level[i].chapter<10?cat.level[i].chapter:i%10,(unsigned)(i+1)*2654435761u)){
            printf("%02d %s: load failed\n",i+1,path);failed++;continue;
        }
        int left=solve(&initial,tries);
        if(!left){won++;printf("%02d %s: COMPLETED\n",i+1,path);}
        else {failed++;printf("%02d %s: SEARCH INCONCLUSIVE (%d orange remaining)\n",i+1,path,left);}
        fflush(stdout);
    }
    printf("Completion verifier: %d/%d won; %d failed/inconclusive\n",won,cat.count,failed);
    zip_close(z);return failed?1:0;
}

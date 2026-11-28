/* SPDX-License-Identifier: GPL-3.0-only */
#include "duel.h"
#include <string.h>
static unsigned roll(unsigned *s){*s=*s*1664525u+1013904223u;return *s>>16;}
static void store(DuelPlayer *p,const Game *g){
    p->master=g->master;p->balls=g->balls;p->score=g->score;
    p->guide=g->guide;p->pyramid=g->pyramid;p->flippers=g->flippers;
    p->zen=g->zen;p->fire_next=g->fire_next;p->triple=g->triple;p->hat=g->hat;p->catch_streak=g->catch_streak;
}
static void restore(Game *g,const DuelPlayer *p){
    g->master=p->master;g->balls=p->balls;g->score=p->score;
    g->guide=p->guide;g->pyramid=p->pyramid;g->flippers=p->flippers;
    g->zen=p->zen;g->fire_next=p->fire_next;g->triple=p->triple;g->hat=p->hat;g->catch_streak=p->catch_streak;
    g->outcome=0;g->angle=0;g->flip_down=0;g->flip_lift=0;
}
void duel_init(Duel *d,Game *g,int first,int second,int difficulty,int local,unsigned seed){
    memset(d,0,sizeof *d);d->winner=-1;d->difficulty=difficulty;d->local=local;d->seed=seed;
    d->player[0].master=first;d->player[1].master=second;
    d->player[0].balls=d->player[1].balls=5;
    g->duel=1;g->duel_bucket=5000;
    int found=0;
    for(int i=0;i<g->n;i++)if(g->peg[i].alive && g->peg[i].color==3){
        if(found){g->peg[i].color=1;d->reserve_green=1;}
        found=1;
    }
    restore(g,&d->player[0]);
}
int duel_after_shot(Duel *d,Game *g){
    if(d->finished || g->flying)return 0;
    store(&d->player[d->active],g);
    if(!g->orange || (!d->player[0].balls && !d->player[1].balls)){
        d->finished=1;
        d->winner=d->player[0].score==d->player[1].score?-1:d->player[0].score>d->player[1].score?0:1;
        g->outcome=d->winner==0?1:-1;return 1;
    }
    if(d->reserve_green){
        int green=0,blue[MAX_PEGS],n=0;
        for(int i=0;i<g->n;i++)if(g->peg[i].alive){
            green+=g->peg[i].color==3;
            if(g->peg[i].color==1)blue[n++]=i;
        }
        if(!green && n){g->peg[blue[roll(&d->seed)%(unsigned)n]].color=3;d->reserve_green=0;}
    }
    if(d->player[1-d->active].balls)d->active=1-d->active;
    restore(g,&d->player[d->active]);return 0;
}
/* Same physics as live shots, but a bounded, non-mutating search. Normal,
 * Hard, Master sample progressively more angles; Easy samples only two.
 * Time budget is bounded by candidate count and 360 simulation steps. */
float duel_ai_angle(const Game *g,int difficulty,unsigned seed){
    static Game trial;
    int n=difficulty<0?2:difficulty==0?4:difficulty==1?8:14;
    float best=0;int value=-2147483647;
    for(int i=0;i<n;i++){
        float a=-1.34f+2.68f*(i+(roll(&seed)%100)*.01f)/n;
        trial=*g;trial.angle=a;game_fire_preview(&trial);
        for(int t=0;t<360 && trial.flying;t++){
            if(trial.flippers)game_flip(&trial,(t%36)<18);
            game_tick(&trial,1.0f/120);
        }
        int score=trial.score-g->score+trial.shot_score+(g->orange-trial.orange)*5000;
        if(g->orange==trial.orange && trial.flying)score-=g->score/4;
        if(score>value){value=score;best=a;}
    }
    return best;
}
int duel_series_result(int step,int count,int cumulative,int player_total,int cpu_total,int player_score,int cpu_score){
    if(step<0 || step>=count)return -1;
    if(!cumulative && player_score<=cpu_score)return -1;
    if(step+1<count)return 1;
    return (long long)player_total+player_score>(long long)cpu_total+cpu_score?2:-1;
}

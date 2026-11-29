/* SPDX-License-Identifier: GPL-3.0-only */
/* Private corpus validator. Legal input only, no score/peg/ball edits. */
#include "pego.h"
#include "catalog.h"
#include "challenge.h"
#include "duel.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

static Catalog catalog;
static Challenges challenges;
static BoardDevices devices;
static Game live,trial,choice;
static unsigned shots;
static int invalid;
void logf_(const char *fmt,...){(void)fmt;}

static int sane(const Game *g){
    int orange=0,remaining=0;
    if(g->n<1 || g->n>MAX_PEGS || g->balls<0 || g->score<0 ||
       !(g->x>=-10000 && g->x<=10000 && g->y>=-10000 && g->y<=10000 &&
         g->vx>=-10000 && g->vx<=10000 && g->vy>=-10000 && g->vy<=10000))return 0;
    for(int i=0;i<g->n;i++){
        const Peg *p=&g->peg[i];
        if(!(p->x>=-100000 && p->x<=100000 && p->y>=-100000 && p->y<=100000))return 0;
        if(p->alive && !p->hit){orange+=p->color==2;remaining+=p->color!=0;}
    }
    return orange==g->orange && remaining==g->remaining;
}
static int shot(Game *g,float a,int wait,int flip){
    for(int t=0;t<wait;t++)game_tick(g,1.0f/120);
    g->angle=a;game_fire(g);
    if(!g->flying){invalid++;return 0;}
    for(int t=0;t<3000 && g->flying;t++){
        if(g->flippers)game_flip(g,flip?(t%36<18):1);
        game_tick(g,1.0f/120);
    }
    shots++;
    if(g->flying || !sane(g)){invalid++;return 0;}
    return 1;
}
static int choose(Game *g,int attempt,int turn,int score_goal){
    long long best=LLONG_MIN;
    int found=0;
    /* Preserve the baseline search. For all-clear retries, sample a much
     * finer legal angle grid and more release phases when only a few pegs
     * remain. No gameplay rules or live state are altered. */
    int fine=g->clear_all && g->remaining<=10 && attempt>=2;
    int count=fine?181:29;
    for(int i=0;i<count;i++){
        float angle=-1.36f+2.72f*i/(count-1);
        if(attempt)angle=clampf(angle+((attempt%3)-1)*(fine?.004f:.025f),-1.36f,1.36f);
        trial=*g;
        int wait=(attempt*19+i*7+turn*11)%(fine?240:60);
        if(!shot(&trial,angle,wait,attempt&1))return 0;
        long long gain=trial.score-g->score;
        long long value=(game_goal_left(g)-game_goal_left(&trial))*(score_goal?25000LL:200000LL)+
            (trial.balls-g->balls)*55000LL+gain*(score_goal?4:1)/8;
        if(g->duel)value=gain+(g->orange-trial.orange)*5000LL;
        else if(trial.outcome>0 && (!score_goal || trial.score>=score_goal))value=LLONG_MAX;
        else if(trial.outcome<0 && (!score_goal || trial.score<score_goal))value-=20000000;
        if(!found || value>best){best=value;choice=trial;found=1;}
        if(best==LLONG_MAX)break;
    }
    if(found)*g=choice;
    return found;
}
static int load(Zip *z,int i,int master,const Challenge *c){
    unsigned n=0;char name[48];snprintf(name,sizeof name,"%s.lev",catalog.level[i].stem);
    uint8_t *p=zip_read(z,name,&n);int ok=parse_level(&live,p,n);free(p);
    live.devices=devices;
    ok=ok && prepare_targets(&live,master,(unsigned)(i+1)*2654435761u,c?c->orange:25,c?c->balls:12);
    live.clear_all=c?c->clear:0;
    return ok && sane(&live);
}
static int play(int attempt,int goal){
    for(int turn=0;turn<64 && !live.outcome;turn++)if(!choose(&live,attempt,turn,goal))return 0;
    return live.outcome!=0;
}
static int play_duel(const Challenge *c,int step,int board,int master,int attempt,Duel *d){
    int other=challenge_master(c->opponent[step]);
    if(other<0)other=(int)(((unsigned)(board+1)*2654435761u+(unsigned)step)%10);
    duel_init(d,&live,master,other,c->difficulty[step],0,123u+attempt);
    for(int turn=0;turn<10 && !d->finished;turn++){
        if(d->active==0){
            if(!choose(&live,attempt,turn,0))return 0;
        }else {
            float a=duel_ai_angle(&live,d->difficulty,d->seed++);
            if(!shot(&live,a,0,1))return 0;
        }
        duel_after_shot(d,&live);
    }
    return d->finished;
}
static int adventure(Zip *z,int i,int tries){
    int best=MAX_PEGS;
    for(int a=0;a<tries;a++){
        if(!load(z,i,catalog.level[i].chapter<10?catalog.level[i].chapter:(i+a)%10,0))return -1;
        if(!play(a,0) && invalid)return -1;
        if(live.orange<best)best=live.orange;
        if(live.outcome>0){printf("ADVENTURE %02d PASS score=%d attempt=%d\n",i+1,live.score,a+1);return 1;}
    }
    printf("ADVENTURE %02d INCONCLUSIVE remaining=%d\n",i+1,best);return 0;
}
static int challenge(Zip *z,int i,int tries){
    const Challenge *c=&challenges.entry[i];
    int deepest=0,least=MAX_PEGS;
    for(int a=0;a<tries;a++){
        int plan[CHALLENGE_STEPS],master=a%10,total=0,cpu=0;
        if(!challenge_plan(c,CATALOG_MAX,(a*7)%CATALOG_MAX,123u+a,plan))return -1;
        for(int step=0;step<c->count;step++){
            if(!load(z,plan[step],master,c))return -1;
            int result;
            if(c->opponents){
                Duel d;
                if(!play_duel(c,step,plan[step],master,a,&d)){if(invalid)return -1;break;}
                result=duel_series_result(step,c->count,!c->score_reset,total,cpu,d.player[0].score,d.player[1].score);
                total+=d.player[0].score;cpu+=d.player[1].score;
            }else {
                int goal=c->score?c->score-total:0;
                if(!play(a,goal>0?goal:0)){if(invalid)return -1;break;}
                if(c->clear && live.remaining<least)least=live.remaining;
                result=challenge_result(c,step,total,live.score,live.outcome);
                total+=live.score;
            }
            if(result<0)break;
            if(step+1>deepest)deepest=step+1;
            if(result==2){printf("CHALLENGE %02d id=%d PASS score=%d cpu=%d attempt=%d\n",i+1,c->id,total,cpu,a+1);return 1;}
        }
    }
    printf("CHALLENGE %02d id=%d INCONCLUSIVE rounds=%d/%d",i+1,c->id,deepest,c->count);
    if(c->clear)printf(" least_remaining=%d",least);
    putchar('\n');return 0;
}
static int self_test(void){
    live.n=1;live.peg[0]=(Peg){.x=SHOOT_X,.y=100,.r=5,.color=2};
    game_reset(&live);
    if(!play(0,0) || live.outcome!=1 || invalid)return 1;
    puts("Legal-shot validation synthetic fixture passed");return 0;
}
int main(int argc,char **argv){
    if(argc==1)return self_test();
    if(argc<4 || argc>6){fprintf(stderr,"usage: validate-test IPG adventure|challenge attempts [first [last]]\n");return 2;}
    int mode=!strcmp(argv[2],"challenge"),tries=atoi(argv[3]),first=argc>4?atoi(argv[4]):1;
    if(!mode && strcmp(argv[2],"adventure"))return 2;
    int max=mode?CHALLENGE_MAX:CATALOG_MAX,last=argc>5?atoi(argv[5]):max;
    if(tries<1 || tries>20 || first<1 || last<first || last>max)return 2;
    Zip *z=zip_open(argv[1]);if(!z)return 2;
    unsigned n=0;uint8_t *p=zip_read(z,"stages_en.cfg",&n);
    int ok=catalog_parse(&catalog,p,n) && catalog.count==CATALOG_MAX;free(p);
    p=zip_read(z,"_base.lev",&n);ok=ok && decode_devices(&devices,p,n);free(p);
    p=zip_read(z,"trophy_en.cfg",&n);ok=ok && challenge_parse(&challenges,&catalog,p,n) && challenges.count==CHALLENGE_MAX;free(p);
    if(!ok){zip_close(z);puts("Original catalog/device/challenge parsing failed");return 2;}
    int pass=0,inconclusive=0,errors=0;
    for(int i=first-1;i<last;i++){
        invalid=0;
        int result=mode?challenge(z,i,tries):adventure(z,i,tries);
        if(result>0)pass++;else if(!result)inconclusive++;else {errors++;printf("ERROR %02d invalid=%d\n",i+1,invalid);}
        fflush(stdout);
    }
    printf("VALIDATION %s: pass=%d inconclusive=%d errors=%d simulated_shots=%u\n",argv[2],pass,inconclusive,errors,shots);
    zip_close(z);return errors?2:inconclusive?1:0;
}

/* SPDX-License-Identifier: GPL-3.0-only */
#include "pego.h"
#include "audio.h"
#include "music.h"
#include "progress.h"
#include "catalog.h"
#include "challenge.h"
#include "duel.h"
#include "geometry.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void logf_(const char *fmt,...) {(void)fmt;}
static void putf(uint8_t *p,float f) {uint32_t v;memcpy(&v,&f,4);for(int i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));}
int main(int argc,char **argv) {
    static uint8_t bytes[27+96*27],tex[20+278*233*2];
    static uint32_t rgb[278*233];
    static Game g;
    bytes[18]=66;bytes[23]=96;
    for(int i=0;i<96;i++) {
        uint8_t *p=bytes+27+i*27;
        p[0]=1;p[4]=5;p[8]=0xe4;p[12]=i<25?2:1;p[14]=0x13;
        putf(p+15,40+(i%12)*48);putf(p+19,100+(i/12)*45);putf(p+23,10);
    }
    assert(!parse_level(&g,bytes,40));
    assert(parse_level(&g,bytes,sizeof bytes));assert(g.n==96 && g.orange==25 && g.balls==12);
    /* A synthetic 64-entry texture directory, with a single RGBA4444 board. */
    static uint8_t bank[7040+256*512*2];
    static uint32_t atlas_check[256*512];
    memcpy(bank,"images/board.png",17);
    const unsigned fields[]={256*512*2,6408,32819,256,512};
    for(int i=0;i<5;i++) for(int j=0;j<4;j++) bank[90+4*i+j]=(uint8_t)(fields[i]>>(8*j));
    bank[7040]=0x0f;bank[7041]=0xf0;
    assert(decode_atlas(atlas_check,bank,sizeof bank) && atlas_check[0]==0xffff0000u);
    assert(!decode_atlas(atlas_check,bank,sizeof bank-1));
    assert(!decode_sheet(atlas_check,bank,sizeof bank,"images/fever_en.png",256,256));
    assert(fever_bonus(LEFT)==10000 && fever_bonus(187.5f)==100000 && fever_bonus(RIGHT)==10000);
    assert(!decode_bg(rgb,tex,20));tex[20]=0;tex[21]=0xf8;
    assert(decode_bg(rgb,tex,sizeof tex) && rgb[0]==0xff0000);
    game_fire(&g);assert(g.flying && g.balls==11);
    game_fire(&g);assert(g.balls==11);
    for(int i=0;i<2400 && g.flying;i++)game_tick(&g,1.0f/120);
    assert(!g.flying);
    game_reset(&g);assert(g.balls==12 && g.orange==25 && !g.score);
    g.balls=1;game_fire(&g);g.x=LEFT+5;g.y=BOTTOM;g.vx=0;g.vy=0;game_tick(&g,1.0f/120);
    assert(g.outcome==-1);
    game_reset(&g);g.balls=1;game_fire(&g);g.x=g.bucket;g.y=BOTTOM;g.vx=0;g.vy=0;game_tick(&g,1.0f/120);
    assert(g.balls==1 && !g.outcome);
    g.peg[0].x=187;g.peg[0].y=70;g.peg[0].r=5;
    game_fire(&g);g.x=187;g.y=65;g.vx=0;g.vy=100;game_tick(&g,1.0f/120);
    assert(g.peg[0].hit && g.orange==24 && g.vy<0);
    {
        /* A ball wedged in a cup of lit pegs is freed early (the lit pegs
         * pop) instead of waiting for the 18 s shot timeout; an unlit cup
         * nudges the ball out. */
        static Game cup;
        for(int color=0;color<=1;color++){
            memset(&cup,0,sizeof cup);cup.n=3;
            const float cx[]={111,129,120},cy[]={150,150,159};
            for(int i=0;i<3;i++){Peg *p=&cup.peg[i];p->x=cx[i];p->y=cy[i];p->r=5;p->color=p->base_color=color;}
            game_reset(&cup);cup.balls=3;game_fire_preview(&cup);cup.x=120;cup.y=150;cup.vx=cup.vy=0;
            int t=0;for(;t<120*6 && cup.flying;t++)game_tick(&cup,1.0f/120);
            assert(!cup.flying && t<120*4);
            if(color)assert(!cup.peg[0].alive && !cup.peg[1].alive && !cup.peg[2].alive);
        }
        /* A closed basin of unlit bricks (floor plus two slopes) used to hold
         * the ball, rattling, until the 18 s timeout. */
        {
            memset(&cup,0,sizeof cup);cup.n=3;
            const float bx[]={55.8f,83.3f,101.6f},by[]={150.9f,164.2f,142.4f},br[]={4.5f,3.8f,4.0f},bh[]={16.7f,6.1f,18.9f},ba[]={.6f,-.01f,-1.27f};
            for(int i=0;i<3;i++){Peg *p=&cup.peg[i];p->x=bx[i];p->y=by[i];p->r=br[i];p->half=bh[i];p->angle=ba[i];}
            game_reset(&cup);cup.balls=3;game_fire_preview(&cup);cup.x=82;cup.y=148;cup.vx=40;cup.vy=0;
            int t=0;for(;t<120*18 && cup.flying;t++)game_tick(&cup,1.0f/120);
            assert(!cup.flying && t<120*6);
        }
        /* A fast ball must bounce off a thin brick, not tunnel through it. */
        {
            memset(&cup,0,sizeof cup);cup.n=1;
            Peg *p=&cup.peg[0];p->x=187.5f;p->y=150;p->r=.5f;p->half=40;p->color=p->base_color=1;
            game_reset(&cup);cup.balls=3;game_fire_preview(&cup);cup.x=187.5f;cup.y=140;cup.vx=0;cup.vy=330;
            for(int t=0;t<24;t++){game_tick(&cup,1.0f/120);assert(cup.y<150);}
            assert(cup.vy<0 && cup.peg[0].hit);
        }
        /* Wedged between a peg and a steep brick: the ball rests on both, never
         * sinks into either, and is freed once the lit peg pops. */
        {
            memset(&cup,0,sizeof cup);cup.n=2;
            Peg *a=&cup.peg[0];a->x=78.85f;a->y=201.31f;a->r=4.5f;a->color=a->base_color=2;
            Peg *b=&cup.peg[1];b->x=62.5f;b->y=187;b->r=4.6f;b->half=17.8f;b->angle=1.21f;b->color=b->base_color=2;
            game_reset(&cup);cup.balls=3;game_fire_preview(&cup);cup.x=74;cup.y=190;cup.vx=cup.vy=0;
            int t=0;for(;t<120*6 && cup.flying;t++){
                game_tick(&cup,1.0f/120);
                float dx=cup.x-a->x,dy=cup.y-a->y;
                if(a->alive)assert(dx*dx+dy*dy>(a->r+BALL_R-.5f)*(a->r+BALL_R-.5f));
            }
            assert(!cup.flying && !a->alive);
        }
        /* A dead-centre drop must roll off a round peg, not balance on it. */
        memset(&cup,0,sizeof cup);cup.n=1;cup.peg[0].x=SHOOT_X;cup.peg[0].y=150;cup.peg[0].r=5;
        game_reset(&cup);cup.balls=3;game_fire_preview(&cup);
        int t=0;for(;t<120*6 && cup.flying;t++)game_tick(&cup,1.0f/120);
        assert(!cup.flying && t<120*4);
    }
    MusicStream music={0};
    const char *music_path="build/test-music.pcm";
    FILE *mf=fopen(music_path,"wb");assert(mf);
    for(int i=0;i<4097;i++) assert(fputc(i%256,mf)!=EOF);
    assert(fclose(mf)==0);
    assert(music_open(&music,music_path));
    for(int i=0;i<4097;i++) assert(music_sample(&music)==i%256-128);
    assert(music_sample(&music)==-128 && music_sample(&music)==-127);
    music_close(&music);assert(music_sample(&music)==0);remove(music_path);
    const char *save="build/test-progress.txt",*temp="build/test-progress.tmp";
    remove(save);assert(progress_load(save)==0);
    assert(progress_save(save,temp,3) && progress_load(save)==3);
    assert(progress_save(save,temp,STAGE_COUNT) && progress_load(save)==STAGE_COUNT);
    assert(!progress_save(save,temp,STAGE_COUNT+1) && progress_load(save)==STAGE_COUNT);
    remove(save);
    Catalog cat;
    const char cfg[]="Stage\n{\nLevel: A, \"A title\"\n/* Level: ignored, Hidden */\nLevel: B\nDialog: 1,\"^ff8800^Tip^oldclr^\\nNext\",\"Title\"\n}\nStage\n{\nLevel: C, Third\n}\n";
    assert(catalog_parse(&cat,(const uint8_t *)cfg,sizeof cfg-1));
    assert(cat.count==3 && cat.chapters==2 && !strcmp(cat.level[1].title,"B") && cat.level[2].chapter==1);
    assert(!strcmp(cat.level[0].tip,"Tip\nNext") && !strcmp(cat.level[0].tip_title,"Title"));
    game_reset(&g);g.master=1;g.peg[0].color=3;g.peg[0].x=187;g.peg[0].y=70;g.peg[0].r=5;
    game_fire(&g);g.x=187;g.y=65;g.vx=0;g.vy=100;game_tick(&g,1.0f/120);
    assert(g.extra[0].active && g.peg[0].hit);
    g.y=BOTTOM;game_tick(&g,1.0f/120);assert(g.flying && !g.primary_active);
    for(int i=0;i<2400 && g.flying;i++)game_tick(&g,1.0f/120);
    assert(!g.flying);
    /* Synthetic arc geometry (not an original game asset). */
    Peg arc={.x=100,.y=100,.r=4,.half=10,.angle=0,.arc_radius=40,.arc_sweep=.25f};
    float ax,ay;peg_path(&arc,0,&ax,&ay);assert(fabs_(ax-100)<.01f && fabs_(ay-100)<.01f);
    peg_path(&arc,1,&ax,&ay);assert(ax>109 && ay>101);
    peg_path(&arc,-1,&ax,&ay);assert(ax<91 && ay>101);
    game_reset(&g);g.peg[0].color=1;g.peg[1].color=1;
    assert(prepare_adventure(&g,1,123) && g.orange==25);
    int green=0;for(int i=0;i<g.n;i++) green+=g.peg[i].color==3;
    assert(green==2);
    static Game motion;
    motion.n=1;motion.peg[0]=(Peg){.x=120,.y=100,.initial_x=120,.initial_y=100,
        .pivot_x=100,.pivot_y=100,.period=1,.rotating=1,.color=2};
    game_reset(&motion);
    for(int i=0;i<30;i++) game_tick(&motion,1.0f/120);
    assert(fabs_(motion.peg[0].x-100)<.5f && fabs_(motion.peg[0].y-120)<.5f);
    game_reset(&motion);assert(motion.peg[0].x==120 && motion.peg[0].y==100);
    static Game pyramid;
    pyramid.master=2;pyramid.n=2;
    pyramid.peg[0]=(Peg){.x=187,.y=70,.r=5,.color=3};
    pyramid.peg[1]=(Peg){.x=80,.y=100,.r=5,.color=2};
    game_reset(&pyramid);game_fire(&pyramid);
    pyramid.x=187;pyramid.y=65;pyramid.vy=100;pyramid.vx=0;
    game_tick(&pyramid,1.0f/120);
    assert(pyramid.pyramid==5 && pyramid.power_hits==1 && !pyramid.guide_next);
    float ex1,ey1,ex2,ey2;pyramid_edge(pyramid.bucket,1,&ex1,&ey1,&ex2,&ey2);
    pyramid.x=(ex1+ex2)*.5f;pyramid.y=(ey1+ey2)*.5f-4;pyramid.vx=0;pyramid.vy=100;
    game_tick(&pyramid,1.0f/120);assert(pyramid.vy<0 && pyramid.flying);
    pyramid.x=LEFT+5;pyramid.y=BOTTOM;pyramid.vy=100;game_tick(&pyramid,1.0f/120);
    assert(!pyramid.flying && pyramid.pyramid==4);
    game_reset(&pyramid);assert(!pyramid.pyramid);
    /* Round motion uses phase from the file and resets to the saved pose. */
    motion.peg[0]=(Peg){.x=120,.y=100,.initial_x=120,.initial_y=100,
        .pivot_x=100,.pivot_y=100,.period=1,.rotating=2,.color=2,.motion_radius=20};
    game_reset(&motion);
    for(int i=0;i<30;i++) game_tick(&motion,1.0f/120);
    assert(fabs_(motion.peg[0].x-100)<.5f && fabs_(motion.peg[0].y-80)<.5f);
    motion.peg[0].rotating=3;motion.peg[0].motion_height=6;
    game_reset(&motion);
    for(int i=0;i<15;i++) game_tick(&motion,1.0f/120);
    assert(fabs_(motion.peg[0].x-114.142f)<.5f && fabs_(motion.peg[0].y-94)<.5f);
    game_reset(&motion);assert(motion.peg[0].motion_phase==0 && motion.peg[0].x==120);
    /* Exercise the moving-record decoder with synthetic round-peg records. */
    static uint8_t mv[27+96*46];
    mv[18]=66;mv[23]=96;
    for(int i=0;i<96;i++) {
        uint8_t *p=mv+27+i*46;
        p[0]=1;p[4]=5;p[8]=0xec;p[12]=i<25?2:1;p[13]=2;p[14]=1;p[18]=3;
        putf(p+19,300);putf(p+23,250);p[27]=0xe8;p[28]=3;
        p[29]=2;p[30]=0x20;p[31]=45;
        putf(p+33,345);putf(p+37,250);p[41]=0x11;putf(p+42,10);
    }
    assert(parse_level(&motion,mv,sizeof mv) && motion.n==96 && motion.peg[0].mover>0);
    assert(!parse_level(&motion,mv,sizeof mv-1));
    /* Non-scoring moving rectangular pole collision and phase reset. */
    static Game pole;
    pole.n=2;pole.obstacles=1;
    pole.peg[0]=(Peg){.x=150,.y=200,.initial_x=150,.initial_y=200,
        .pivot_x=150,.pivot_y=200,.period=1,.rotating=4,.color=0,
        .half=40,.r=2,.motion_radius=30,.initial_phase=.25f};
    pole.peg[1]=(Peg){.x=80,.y=100,.r=5,.color=2};
    game_reset(&pole);
    game_fire(&pole);pole.x=150;pole.y=195;pole.vx=0;pole.vy=100;
    game_tick(&pole,1.0f/120);
    assert(pole.vy<0 && !pole.peg[0].hit && pole.shot_score==0 && pole.orange==1);
    for(int i=0;i<29;i++) game_tick(&pole,1.0f/120);
    assert(fabs_(pole.peg[0].x-120)<.5f && pole.peg[0].y==200);
    game_reset(&pole);assert(pole.peg[0].x==150 && pole.peg[0].alive);
    /* Compact straight and extended curved tags, synthetic data only. */
    uint8_t brick[38]={0};BrickGeometry geom;
    brick[0]=1;brick[4]=6;brick[8]=0xe4;brick[12]=2;brick[13]=2;brick[14]=0x10;
    putf(brick+15,100);putf(brick+19,200);brick[23]=5;brick[25]=5;
    putf(brick+26,40);putf(brick+30,75);brick[34]=1;brick[35]=2;brick[37]=3;
    assert(brick_geometry(&geom,brick,sizeof brick));
    assert(geom.color==2 && geom.x==100 && geom.y==200 && geom.length==40 && geom.thickness==20);
    brick[37]=9;assert(!brick_geometry(&geom,brick,sizeof brick));
    /* Exercise all ten powers on isolated synthetic boards. */
    static Game power;
    for(int master=0;master<10;master++) {
        memset(&power,0,sizeof power);power.master=master;power.n=3;
        power.peg[0]=(Peg){.x=187,.y=70,.r=5,.color=3};
        power.peg[1]=(Peg){.x=207,.y=70,.r=5,.color=2};
        power.peg[2]=(Peg){.x=90,.y=160,.r=5,.color=2};
        game_reset(&power);game_fire(&power);power.x=187;power.y=65;power.vx=0;power.vy=100;
        game_tick(&power,1.0f/120);
        assert(power.power_hits==1 && power.peg[0].hit);
        switch(master){
        case 0:assert(power.guide_next==1);break;
        case 1:assert(power.extra[0].active);break;
        case 2:assert(power.pyramid==5);break;
        case 3:case 6:assert(power.peg[1].hit && !power.peg[2].hit);break;
        case 4:assert(power.flippers==3);break;
        case 5:assert(power.spooky==1);break;
        case 7:assert(power.spin_result>=1 && power.spin_result<=4 && power.spin_timer>0);break;
        case 8:assert(power.fire_next==1 && !power.fireball);break;
        case 9:assert(power.zen==1);break;
        }
    }
    power.flying=0;power.zen=1;power.angle=.1f;game_fire(&power);
    assert(power.flying && power.zen==0 && fabs_(power.angle-.1f)<=.076f);
    power.flying=0;power.fire_next=1;game_fire(&power);assert(power.fireball && power.fire_cap && !power.fire_next);
    game_reset(&power);power.flippers=3;game_fire(&power);game_flip(&power,1);
    for(int i=0;i<10;i++)game_tick(&power,1.0f/120);
    assert(power.flip_lift>.9f);game_flip(&power,0);
    for(int i=0;i<10;i++)game_tick(&power,1.0f/120);
    assert(power.flip_lift<.1f);
    static Challenges ch;
    const char challenge_cfg[]="Page \"Original rules\"\n{\nDesc: \"A page\"\nTrophy \"Targets\"\n{\nId: 47\nLevels: A\nNumOrange: 35\n}\nTrophy \"Duel\"\n{\nId: 48\nLevels: B,Rand\nOpponents: \"Jimmy Lightning\",Rand\nOpponentDifficulty: 0,2\nScoreReset: false\n}\n}\n";
    assert(challenge_parse(&ch,&cat,(const uint8_t *)challenge_cfg,sizeof challenge_cfg-1));
    assert(ch.count==2 && ch.pages==1 && challenge_supported(&ch.entry[0]) && challenge_supported(&ch.entry[1]));
    assert(ch.entry[1].level[1]==-1 && ch.entry[1].difficulties==2 && ch.entry[1].difficulty[1]==2 && !ch.entry[1].score_reset);
    assert(parse_level(&g,bytes,sizeof bytes) && prepare_targets(&g,0,123,55,2));
    assert(g.orange==55 && g.balls==2);game_reset(&g);assert(g.orange==55 && g.balls==2);
    char done[CHALLENGE_IDS+1],loaded[CHALLENGE_IDS+1];
    challenge_load(done,"build/nonexistent-challenge");done[47]='1';
    assert(challenge_save(done,"build/challenge-test","build/challenge-tmp"));
    challenge_load(loaded,"build/challenge-test");assert(!strcmp(done,loaded));remove("build/challenge-test");
    /* All-clear does not end when just the orange target is gone. */
    static Game clear;
    clear.n=2;clear.clear_all=1;
    clear.peg[0]=(Peg){.x=187,.y=70,.r=5,.color=2};
    clear.peg[1]=(Peg){.x=90,.y=120,.r=5,.color=1};
    game_reset(&clear);game_fire(&clear);clear.x=187;clear.y=65;clear.vx=0;clear.vy=100;
    game_tick(&clear,1.0f/120);
    assert(!clear.orange && game_goal_left(&clear)==1);
    clear.x=LEFT+5;clear.y=BOTTOM;clear.vy=100;game_tick(&clear,1.0f/120);
    assert(!clear.outcome && !clear.flying);
    game_fire(&clear);clear.x=90;clear.y=115;clear.vx=0;clear.vy=100;
    game_tick(&clear,1.0f/120);assert(!game_goal_left(&clear));
    clear.y=BOTTOM;clear.vy=100;game_tick(&clear,1.0f/120);assert(clear.outcome==1);
    Challenge series={.count=3,.level={0,-2,-2},.orange=25,.balls=10};
    int plan[CHALLENGE_STEPS];
    assert(challenge_supported(&series) && challenge_plan(&series,5,-1,123,plan));
    assert(plan[0]==0 && plan[1]>0 && plan[2]>0 && plan[1]!=plan[2]);
    assert(challenge_result(&series,0,0,100,1)==1);
    assert(challenge_result(&series,1,100,100,-1)==-1);
    assert(challenge_result(&series,2,200,100,1)==2);
    series.score=300;
    assert(challenge_result(&series,0,0,100,-1)==1);
    assert(challenge_result(&series,2,200,99,1)==-1);
    assert(challenge_result(&series,2,200,100,-1)==2);
    series.count=1;series.level[0]=-3;
    assert(!challenge_plan(&series,5,6,123,plan) && challenge_plan(&series,5,4,123,plan) && plan[0]==4);
    static Game dg;
    Duel match;
    dg.n=4;
    dg.peg[0]=(Peg){.x=100,.y=100,.r=5,.color=2};
    dg.peg[1]=(Peg){.x=200,.y=100,.r=5,.color=2};
    dg.peg[2]=(Peg){.x=120,.y=100,.r=5,.color=3};
    dg.peg[3]=(Peg){.x=140,.y=100,.r=5,.color=3};
    game_reset(&dg);duel_init(&match,&dg,0,2,1,0,42);
    assert(dg.duel && dg.balls==5 && dg.master==0 && match.reserve_green);
    assert(dg.peg[2].color==3 && dg.peg[3].color==1);
    dg.score=4000;dg.guide=2;game_fire(&dg);
    dg.x=LEFT+5;dg.y=BOTTOM;dg.vy=100;game_tick(&dg,1.0f/120);
    assert(!dg.flying && dg.score==3000 && dg.balls==4);
    assert(!duel_after_shot(&match,&dg) && match.active==1 && dg.master==2 && dg.guide==0);
    assert(match.player[0].score==3000 && match.player[0].balls==4);
    dg.score=8000;dg.balls=4;dg.pyramid=4;
    assert(!duel_after_shot(&match,&dg) && match.active==0 && dg.master==0 && dg.guide==1);
    assert(match.player[1].pyramid==4);
    float a=duel_ai_angle(&dg,0,55);assert(a>=-1.36f && a<=1.36f && dg.score==3000 && dg.balls==4 && !dg.flying);
    dg.orange=0;dg.score=9000;assert(duel_after_shot(&match,&dg) && match.winner==0 && dg.outcome==1);
    assert(duel_series_result(0,3,1,0,0,100,200)==1);
    assert(duel_series_result(2,3,1,300,400,201,100)==2);
    assert(duel_series_result(2,3,1,300,400,200,100)==-1);
    /* Style points never contribute toward extra-ball thresholds. */
    static Game styles;
    styles.n=2;styles.peg[0]=(Peg){.x=100,.y=100,.r=5,.color=2};
    styles.peg[1]=(Peg){.x=200,.y=100,.r=5,.color=2};
    game_reset(&styles);game_fire(&styles);
    styles.shot_hits=1;styles.shot_score=21000;styles.caught=1;
    styles.primary_active=0;game_tick(&styles,1.0f/120);
    assert(!styles.flying && styles.balls==12 && styles.score==26000);
    assert(styles.style_last==STYLE_FREEBALL && !styles.style_points);
    game_reset(&styles);game_fire(&styles);
    styles.x=100;styles.y=95;styles.vx=0;styles.vy=100;game_tick(&styles,1.0f/120);
    styles.x=200;styles.y=95;styles.vx=0;styles.vy=100;game_tick(&styles,1.0f/120);
    assert(styles.style_mask&(1u<<STYLE_LONG));
    assert(styles.style_points==25000 && styles.shot_score<25000);
    game_reset(&styles);assert(styles.style_last==-1 && !styles.style_mask && !styles.catch_streak);
    /* Two distant hits made by different balls cannot create a long shot. */
    game_reset(&styles);game_fire(&styles);
    styles.x=100;styles.y=95;styles.vx=0;styles.vy=100;
    styles.extra[0]=(ExtraBall){200,95,0,100,1};
    game_tick(&styles,1.0f/120);
    assert(styles.peg[0].hit && styles.peg[1].hit);
    assert(!(styles.style_mask&(1u<<STYLE_LONG)));
    /* A green peg hit by Space Blast propagates its own blast. */
    static Game chain;
    chain.master=3;chain.n=4;
    chain.peg[0]=(Peg){.x=100,.y=100,.r=5,.color=3};
    chain.peg[1]=(Peg){.x=140,.y=100,.r=5,.color=3};
    chain.peg[2]=(Peg){.x=180,.y=100,.r=5,.color=2};
    chain.peg[3]=(Peg){.x=290,.y=100,.r=5,.color=2};
    game_reset(&chain);game_fire(&chain);chain.x=100;chain.y=95;chain.vx=0;chain.vy=100;
    game_tick(&chain,1.0f/120);
    assert(chain.power_hits==2 && chain.peg[2].hit && !chain.peg[3].hit && chain.orange==1);
    /* Bounded search slices must reproduce the blocking reference and
       must not change the board being searched. */
    static AimSearch search;static Game before;
    game_reset(&styles);before=styles;
    float expected=duel_ai_angle(&styles,2,1234);
    aim_search_begin(&search,&styles,2,1234);int slices=0;
    while(!aim_search_step(&search,&styles,17)){assert(++slices<400);}
    assert(search.best==expected && slices>0 && !memcmp(&styles,&before,sizeof styles));
    styles.zen=1;styles.angle=.1f;before=styles;
    aim_search_begin(&search,&styles,-2,0);
    while(!aim_search_step(&search,&styles,23)){}
    assert(!memcmp(&styles,&before,sizeof styles));
    game_fire(&styles);assert(styles.angle==search.best && styles.zen==0);
    /* Round-boundary recovery preserves gameplay without replacing geometry. */
    static Game saved,restored;
    saved.n=3;saved.master=0;
    saved.peg[0]=(Peg){.x=100,.y=100,.r=5,.color=2,.base_color=2};
    saved.peg[1]=(Peg){.x=200,.y=100,.r=5,.color=2,.base_color=2};
    saved.peg[2]=(Peg){.x=150,.y=150,.r=5,.color=4,.base_color=4};
    game_reset(&saved);restored=saved;
    saved.peg[0].alive=0;saved.orange=1;saved.remaining=2;saved.balls=7;saved.score=12345;
    saved.guide=2;saved.zen=1;saved.angle=.4f;saved.clock=12.5f;saved.rng=123;
    Checkpoint snap,readback;
    assert(checkpoint_capture(&snap,&saved,2,1234));
    assert(checkpoint_save(&snap,"build/test-resume.dat","build/test-resume.tmp"));
    assert(checkpoint_load(&readback,"build/test-resume.dat"));
    assert(!checkpoint_restore(&readback,&restored,2,1235));
    assert(restored.orange==2 && restored.score==0);
    assert(checkpoint_restore(&readback,&restored,2,1234));
    assert(restored.orange==1 && restored.remaining==2 && restored.balls==7 && restored.score==12345);
    assert(restored.guide==2 && restored.zen==1 && restored.angle==saved.angle && restored.rng==123);
    assert(!restored.peg[0].alive && restored.peg[0].x==100);
    readback.peg[1].color=1;assert(!checkpoint_restore(&readback,&restored,2,1234));
    FILE *bad=fopen("build/test-resume.dat","ab");assert(bad);fputc(1,bad);fclose(bad);
    assert(!checkpoint_load(&readback,"build/test-resume.dat"));remove("build/test-resume.dat");
    saved.flying=1;assert(!checkpoint_capture(&snap,&saved,2,1234));
    Records rec={0},rec2;
    record_attempt(&rec,2);record_clear(&rec,2,12345,1);record_attempt(&rec,2);
    record_clear(&rec,2,1000,0);assert(records_save(&rec,"build/test-levels.txt","build/test-levels.tmp"));
    records_load(&rec2,"build/test-levels.txt");
    assert(rec2.level[2].best==12345 && rec2.level[2].attempts==2 && rec2.level[2].clears==2 && rec2.level[2].perfect==1);
    remove("build/test-levels.txt");
    Audio empty;
    assert(!audio_decode(&empty,0,0));
    static uint8_t bad_audio[7233];
    bad_audio[0]='a';bad_audio[90]=2;
    assert(!audio_decode(&empty,bad_audio,sizeof bad_audio));
    if(argc>1) {
        Zip *z=zip_open(argv[1]);assert(z);
        unsigned n=0;char name[32];uint8_t *p;
        static uint32_t atlas[256*512];
        p=zip_read(z,"texturebank_en.dat",&n);assert(decode_atlas(atlas,p,n));
        assert(decode_sheet(atlas,p,n,"images/fever_en.png",256,256));
        static uint32_t thumbs[512*378];
        assert(decode_sheet(thumbs,p,n,"images\\thumbnails_565.png",512,378));
        assert(decode_sheet(atlas,p,n,"images\\Locked_en.png",50,50));
        assert(decode_sheet(atlas,p,n,"images\\masterstage_565_en.png",142,110));
        free(p);
        p=zip_read(z,"stages_en.cfg",&n);assert(catalog_parse(&cat,p,n));free(p);
        assert(cat.count==55 && cat.chapters==11 && !strcmp(cat.level[5].stem,"Plinko"));
        p=zip_read(z,"trophy_en.cfg",&n);assert(challenge_parse(&ch,&cat,p,n));free(p);
        assert(ch.count==75 && ch.pages==15);
        int supported=0;for(int i=0;i<ch.count;i++)supported+=challenge_supported(&ch.entry[i]);
        assert(supported==75);
        BoardDevices dev;
        p=zip_read(z,"_base.lev",&n);assert(decode_devices(&dev,p,n));free(p);
        assert(dev.ready && dev.flipper[0].count==13 && dev.flipper[1].count==11 && dev.fever_score[2]==100000);
        assert(fabs_(dev.bucket_period-6)<.01f && fabs_(dev.bucket_half-28.86f)<.01f);
        for(int i=0;i<STAGE_COUNT;i++) {
            snprintf(name,sizeof name,"%.25s.lev",cat.level[i].stem);
            p=zip_read(z,name,&n);assert(parse_level(&g,p,n));free(p);
            snprintf(name,sizeof name,"%.25s.tex",cat.level[i].stem);
            p=zip_read(z,name,&n);assert(decode_bg(rgb,p,n));free(p);
            g.devices=dev;int authored=g.orange;
            assert(g.n>50 && g.n<=MAX_PEGS);
            assert(prepare_adventure(&g,cat.level[i].chapter,(unsigned)i+1) && g.orange==(authored>25?authored:25));
            game_fire(&g);for(int t=0;t<2400 && g.flying;t++)game_tick(&g,1.0f/120);
            assert(!g.flying);
            printf("Level %d: %d pegs/bricks, %d orange\n",i+1,g.n,g.orange);
        }
        Audio audio;
        p=zip_read(z,"soundbank.dat",&n);assert(audio_decode(&audio,p,n));
        assert(audio.cue[CUE_SHOOT].len==10592 && audio.cue[CUE_SHOOT].rate==22050);
        for(int i=CUE_STYLE;i<CUE_COUNT;i++)assert(audio.storage[i] && audio.cue[i].len>0);
        audio_free(&audio);assert(!audio_decode(&audio,p,n-1));free(p);
        zip_close(z);
    }
    puts("Pego engine tests passed");return 0;
}

/* SPDX-License-Identifier: GPL-3.0-only */
#include "pego.h"
#include "audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static Game g;
static uint32_t bg[278*233],backdrop[VIEW_W*VIEW_H];
static int paused,best,stage,atlas_ok;
static uint32_t atlas[256*512];
static Zip *archive;
static Audio audio;
static int sound_ok;
static void cue(int id) {if(sound_ok) snd_play(&audio.cue[id],190,0,0);}
static const char *titles[]={"Peggleland","Slip and Slide","Bjorn's Gazebo","Das Bucket","Snow Day"};
static const uint32_t colors[]={0,0x2979e6,0xff8d24,0x36cc6e,0xd75ced};

static void load_best(void) {
    FILE *f=fopen("best.txt","r");
    if(f) {if(fscanf(f,"%d",&best)!=1 || best<0) best=0;fclose(f);}
}
static void save_best(void) {
    if(g.score<=best) return;
    best=g.score;
    FILE *f=fopen("best.tmp","w");
    if(f) {
        int ok=fprintf(f,"%d\n",best)>0;
        if(fclose(f)!=0) ok=0;
        if(ok) rename("best.tmp","best.txt");else unlink("best.tmp");
    }
}
static int load_stage(int s) {
    char name[32];unsigned n=0;
    snprintf(name,sizeof name,"level%d.lev",s+1);
    uint8_t *p=zip_read(archive,name,&n);
    int ok=parse_level(&g,p,n);free(p);
    snprintf(name,sizeof name,"level%d.tex",s+1);n=0;
    p=zip_read(archive,name,&n);ok=ok && decode_bg(bg,p,n);free(p);
    if(!ok) return 0;
    stage=s;
    for(int y=0;y<VIEW_H;y++) for(int x=0;x<VIEW_W;x++) {
        uint32_t c=0x081424;
        if(x>=LEFT && x<RIGHT && y>=TOP && y<BOTTOM)
            c=bg[(y-TOP)*233/(BOTTOM-TOP)*278+(x-LEFT)*278/(RIGHT-LEFT)];
        backdrop[y*VIEW_W+x]=c;
    }
    logf_("Loaded stage %d: %d objects, %d orange",s+1,g.n,g.orange);
    return 1;
}
static void peg_sprite(int x,int y,int color,int hit) {
    static const int ys[]={0,223,234,310,299};
    int sy=hit?210:ys[color],sx=242,size=hit?12:10;
    for(int yy=0;yy<size;yy++) for(int xx=0;xx<size;xx++) {
        uint32_t c=atlas[(sy+yy)*256+sx+xx];
        if(c>>24) rect(x+xx-size/2,y+yy-size/2,1,1,c,(int)(c>>24)+1);
    }
}
static void draw(void) {
    memcpy(fb,backdrop,sizeof backdrop);
    char label[80];
    rect(88,10,199,24,0x091628,240);
    snprintf(label,sizeof label,"BALLS %d   ORANGE %d",g.balls,g.orange);
    ui_label(label,187,16,1,0xffffff);
    rect(77,289,221,21,0x091628,240);
    snprintf(label,sizeof label,"SCORE %d   BEST %d",g.score+g.shot_score,best);
    ui_label(label,187,296,1,0xffffff);
    for(int i=0;i<g.n;i++) {
        Peg *p=&g.peg[i];
        if(!p->alive) continue;
        int x=(int)(p->x+0.5f),y=(int)(p->y+0.5f),r=(int)(p->r+0.5f);
        if(p->half>0) {
            float ux=fcos(p->angle),uy=fsin(p->angle);
            for(int j=-(int)p->half;j<=(int)p->half;j++)
                disc(x+(int)(ux*j),y+(int)(uy*j),r,p->hit?0xffe6a1:colors[p->color],256);
        } else if(atlas_ok) peg_sprite(x,y,p->color,p->hit);
        else {
            disc(x,y,r+1,0x102031,256);
            disc(x,y,r,p->hit?0xffe6a1:colors[p->color],256);
            disc(x-1,y-1,1,0xffffff,200);
        }
    }
    int bx=(int)g.bucket;
    rect(bx-26,BOTTOM-3,52,4,0x111b30,256);
    rect(bx-26,BOTTOM-3,4,8,0xf8c555,256);
    rect(bx+22,BOTTOM-3,4,8,0xf8c555,256);
    rect(bx-26,BOTTOM+3,52,3,0xf8c555,256);
    float dx=fsin(g.angle),dy=fcos(g.angle);
    line((int)SHOOT_X,(int)SHOOT_Y,(int)(SHOOT_X+dx*18),(int)(SHOOT_Y+dy*18),0xf9db7b,256);
    disc((int)SHOOT_X,(int)SHOOT_Y,6,0x253a57,256);
    if(g.flying) disc((int)g.x,(int)g.y,4,0xf9fafb,256);
    else if(!g.outcome) {
        Game sim=g;game_fire(&sim);
        for(int t=0;t<(g.guide?110:36) && sim.flying;t++) {
            game_tick(&sim,1.0f/120);
            if(t%6==0) disc((int)sim.x,(int)sim.y,1,0xffffff,185);
            if(sim.shot_score>0 && !g.guide) break;
        }
        if(g.guide) ui_label("SUPER GUIDE",187,65,1,0x69ff96);
    }
    if(paused || g.outcome) {
        darken(170);rect(63,107,249,105,0x142741,256);
        ui_label(paused?"PAUSED":g.outcome>0?"EXTREME FEVER!":"OUT OF BALLS",187,119,2,0xffd37c);
        ui_label(paused?"CENTRE / PLAY TO RESUME":g.outcome>0&&stage<4?"CENTRE FOR NEXT LEVEL":"CENTRE TO PLAY AGAIN",187,157,1,0xffffff);
        ui_label("RETURN TO EXIT",187,180,1,0xffffff);
        ui_label(titles[stage],187,195,1,0xffd37c);
    }
    present(fb);
}
int game_main(void) {
    archive=zip_open("Peggle (v1.1).ipg");
    if(!archive) archive=zip_open("Peggle.ipg");
    unsigned n=0;
    uint8_t *bank=zip_read(archive,"texturebank_en.dat",&n);
    atlas_ok=decode_atlas(atlas,bank,n);free(bank);
    int ok=load_stage(0);
    if(!ok) {
        message("PEGO - IPG REQUIRED","Copy your own Peggle (v1.1).ipg into .pego on the SD card. Centre or Return to exit.");
        while(!quit_asked()) {
            int k,a,b,c;
            if(next_event(&k,&a,&b,&c) && k=='k' && a && (b==K_CENTRE || b==K_RETURN)) break;
            sleep_us(20000);
        }
        zip_close(archive);return 1;
    }
    n=0;bank=zip_read(archive,"soundbank.dat",&n);
    sound_ok=audio_decode(&audio,bank,n);free(bank);
    logf_("Original effects: %s",sound_ok?"ready":"unavailable");
    load_best();
    uint64_t last=now_us(),acc=0,frame=0;
    int dirty=1,exit=0;
    while(!quit_asked() && !exit) {
        int k,a,b,c;
        while(next_event(&k,&a,&b,&c)) {
            if(k=='k' && a && b==K_RETURN) {exit=1;break;}
            if(k=='k' && a && b==K_PLAY && !g.outcome) {paused=!paused;dirty=1;continue;}
            if(k=='k' && a && b==K_CENTRE) {
                if(paused) paused=0;
                else if(g.outcome) {
                    if(g.outcome>0 && stage<4) {
                        if(!load_stage(stage+1)) {message("PEGO","Next level unsupported. Check pego.log.");sleep_us(2000000);exit=1;}
                    } else game_reset(&g);
                }
                else {game_fire(&g);if(g.flying && g.elapsed==0) cue(CUE_SHOOT);}
                dirty=1;
            }
            if(!paused && !g.flying && !g.outcome) {
                if(k=='w') g.angle=clampf(g.angle-clampi(a,-200,200)*0.013f,-1.36f,1.36f);
                if(k=='k' && a && b==K_PREV) g.angle=clampf(g.angle-0.035f,-1.36f,1.36f);
                if(k=='k' && a && b==K_NEXT) g.angle=clampf(g.angle+0.035f,-1.36f,1.36f);
                if(k=='t' && (a=='d'||a=='m') && c>60 && b>=LEFT && b<RIGHT && c<BOTTOM)
                    g.angle=clampf(fatan2(b-SHOOT_X,c-SHOOT_Y),-1.36f,1.36f);
            }
        }
        uint64_t now=now_us(),delta=now-last;last=now;
        if(delta>100000) delta=100000;
        if(!paused && !g.outcome) {
            acc+=delta;
            while(acc>=8333) {
                int orange=g.orange,score=g.shot_score,balls=g.balls,flying=g.flying,power=g.guide_next;
                game_tick(&g,1.0f/120);acc-=8333;
                if(g.orange<orange) cue(CUE_ORANGE);
                else if(g.shot_score>score) cue(CUE_HIT);
                if(g.guide_next && !power) cue(CUE_POWER);
                if(g.balls>balls) cue(CUE_FREE);
                if(flying && !g.flying && g.outcome) cue(g.outcome>0?CUE_WIN:CUE_LOSE);
            }
            if(g.outcome) {save_best();dirty=1;}
        } else acc=0;
        if(dirty || (!paused && !g.outcome && now-frame>=33333)) {draw();frame=now;dirty=0;}
        sleep_us(4000);
    }
    save_best();snd_shutdown();audio_free(&audio);zip_close(archive);return 0;
}

/* SPDX-License-Identifier: GPL-3.0-only */
#include "pego.h"
#include <string.h>

static float read_float(const uint8_t *p) {
    uint32_t v=(uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
    float f;
    memcpy(&f,&v,4);
    return f;
}

/* Observed v1.1 level1 records: little endian, 27 bytes, E4 round object.
 * Color interpretation: 1 blue, 2 orange, 3 green, 4 purple.
 * Other object records remain unsupported. */
int parse_level(Game *g,const uint8_t *data,unsigned len) {
    static const uint8_t sig[]={1,0,0,0,5,0,0,0,0xe4,0,0,0};
    memset(g,0,sizeof *g);
    if (!data || len<54 || len>65536) return 0;
    for(unsigned i=27;i+27<=len;i++) {
        if(memcmp(data+i,sig,sizeof sig) || data[i+14]!=0x13) continue;
        int c=data[i+12];
        float x=read_float(data+i+15),y=read_float(data+i+19),r=read_float(data+i+23);
        if(c<1 || c>4 || !(x>=0 && x<=640 && y>=0 && y<=520 && r>=4 && r<=24) || g->n>=MAX_PEGS) return 0;
        Peg *p=&g->peg[g->n++];
        p->x=LEFT+x*0.45f;p->y=TOP+y*0.45f;p->r=r*0.45f;p->color=c;
        i+=26;
    }
    if(g->n!=96) return 0;
    int orange=0;
    for(int i=0;i<g->n;i++) orange+=g->peg[i].color==2;
    if(orange!=25) return 0;
    game_reset(g);
    return 1;
}
int decode_bg(uint32_t *out,const uint8_t *data,unsigned len) {
    if(!out || !data || len!=20+278*233*2) return 0;
    for(unsigned i=0;i<278*233;i++) {
        unsigned v=data[20+i*2] | (unsigned)data[21+i*2]<<8;
        out[i]=((v>>11)*255/31)<<16 | (((v>>5)&63)*255/63)<<8 | (v&31)*255/31;
    }
    return 1;
}
void game_reset(Game *g) {
    g->orange=0;
    for(int i=0;i<g->n;i++) {
        g->peg[i].alive=1;g->peg[i].hit=0;g->orange+=g->peg[i].color==2;
    }
    g->balls=12;g->score=0;g->shot_score=0;g->flying=0;g->outcome=0;
    g->guide=0;g->guide_next=0;g->angle=0;g->clock=0;g->elapsed=0;g->bucket=187.5f;
}
void game_fire(Game *g) {
    if(g->flying || g->outcome || !g->balls) return;
    g->balls--;g->flying=1;g->shot_score=0;g->elapsed=0;g->guide_next=0;
    g->x=SHOOT_X;g->y=SHOOT_Y;
    g->vx=fsin(g->angle)*155.0f;g->vy=fcos(g->angle)*155.0f;
}
static void finish(Game *g,int caught) {
    if(caught) g->balls++;
    if(g->shot_score>=25000) g->balls++;
    g->score+=g->shot_score;g->shot_score=0;
    for(int i=0;i<g->n;i++) if(g->peg[i].hit) {g->peg[i].alive=0;g->peg[i].hit=0;}
    g->flying=0;
    if(g->guide>0) g->guide--;
    if(g->guide_next) g->guide=3;
    if(!g->orange) g->outcome=1;
    else if(!g->balls) g->outcome=-1;
}
void game_tick(Game *g,float dt) {
    if(!(dt>0 && dt<=0.02f) || g->outcome) return;
    g->clock+=dt;if(g->clock>1000.0f) g->clock-=1000.0f;
    g->bucket=187.5f+109.0f*fsin(g->clock*1.55f);
    if(!g->flying) return;
    g->elapsed+=dt;g->vy+=210.0f*dt;
    g->x+=g->vx*dt;g->y+=g->vy*dt;
    if(g->x<LEFT+BALL_R) {g->x=LEFT+BALL_R;g->vx=fabs_(g->vx)*0.9f;}
    if(g->x>RIGHT-BALL_R) {g->x=RIGHT-BALL_R;g->vx=-fabs_(g->vx)*0.9f;}
    if(g->y<TOP+BALL_R) {g->y=TOP+BALL_R;g->vy=fabs_(g->vy)*0.9f;}
    for(int i=0;i<g->n;i++) {
        Peg *p=&g->peg[i];
        if(!p->alive) continue;
        float dx=g->x-p->x,dy=g->y-p->y,r=p->r+BALL_R,d2=dx*dx+dy*dy;
        if(d2>=r*r) continue;
        float d=fsqrt(d2),nx=d>0.01f?dx/d:0,ny=d>0.01f?dy/d:-1;
        g->x=p->x+nx*(r+0.1f);g->y=p->y+ny*(r+0.1f);
        float v=g->vx*nx+g->vy*ny;
        if(v<0) {g->vx-=1.8f*v*nx;g->vy-=1.8f*v*ny;}
        if(!p->hit) {
            p->hit=1;
            if(p->color==2) g->orange--;
            if(p->color==3) g->guide_next=1;
            int mult=g->orange<=3?10:g->orange<=6?5:g->orange<=10?3:g->orange<=15?2:1;
            g->shot_score+=(p->color==4?500:p->color==2?100:10)*mult;
        }
    }
    float speed2=g->vx*g->vx+g->vy*g->vy;
    if(speed2>330.0f*330.0f) {float f=330.0f/fsqrt(speed2);g->vx*=f;g->vy*=f;}
    if(g->y>=BOTTOM-BALL_R || g->elapsed>=18.0f)
        finish(g,g->y>=BOTTOM-BALL_R && fabs_(g->x-g->bucket)<25.0f);
}

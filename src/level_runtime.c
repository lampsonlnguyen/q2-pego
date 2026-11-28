/* SPDX-License-Identifier: GPL-3.0-only */
#include "pego.h"
#include <string.h>
#define SCALE .444f
static int safe(float x) {return x>=-100000 && x<=100000;}
static float cycle(float x) {x-=(int)x;return x<0?x+1:x;}
/* Peggle mover time is in hundredths of a second. Recursive linked
 * movement adds displacement relative to the authored parent reference. */
static void motion(const Game *g,int index,float time,int depth,LevelPoint *pos,float *angle) {
    *pos=(LevelPoint){0,0};*angle=0;
    if(index<=0 || index>g->mover_count || depth>=8)return;
    const LevelMover *m=&g->movers[index-1];
    float period=m->period>0?m->period:1;
    float t=time*100+m->offset;
    if(m->pause1>0 || m->pause2>0) {
        float full=period+m->pause1+m->pause2;
        if(full>0) {
            t=cycle((t+m->post_delay*full)/full)*full;
            float first=m->phase1*period*.01f,second=m->phase2*period*.01f;
            if(t>first) t=t<first+m->pause1?first:t-m->pause1;
            if(t>second) t=t<second+m->pause2?second:t-m->pause2;
        }
    }
    float u=cycle(m->phase+t/period),a=TAU*u*(m->mode<0?-1:1);
    int mode=m->mode<0?-m->mode:m->mode;
    float x=0,y=0,ry=m->radius2?m->radius2:m->radius;
    if(mode==1)y=-ry*fsin(a);
    if(mode==2)x=m->radius*fcos(a);
    if(mode==3 || mode==13) {x=m->radius*fcos(a);y=-ry*fsin(a);}
    if(mode==4) {x=m->radius*fcos(a);y=-ry*.5f*fsin(2*a);}
    if(mode==12)x=m->radius*u*(m->mode<0?-1:1);
    float co=fcos(m->path_angle),si=fsin(m->path_angle);
    pos->x=m->anchor.x+x*co+y*si;pos->y=m->anchor.y+y*co-x*si;
    if(mode==8 || mode==13)*angle=-a;
    if(mode==9)*angle=m->max_angle*fsin(a);
    if(m->parent) {
        LevelPoint p;float ignored;motion(g,m->parent,time,depth+1,&p,&ignored);
        pos->x+=p.x-m->parent_last.x;pos->y+=p.y-m->parent_last.y;
    }
}
/* _base.lev is the original common-device file, independent of a board.
 * Keep only the required geometry and movement data in the simulation. */
int decode_devices(BoardDevices *out,const uint8_t *data,unsigned len) {
    static LevelData l;BoardDevices d={0};int bucket=0,fever=0,flips=0;
    memset(out,0,sizeof *out);
    if(!level_decode(&l,data,len))return 0;
    for(int i=0;i<l.objects;i++) {
        const LevelObject *o=&l.object[i];
        int mi=level_mover_index(&l,o->mover);
        const LevelMover *m=mi>=0?&l.mover[mi]:0;
        if(!strcmp(o->name,"freeball") && o->kind==8 && m && m->mode==2) {
            if(!(m->anchor.x>=0 && m->anchor.x<=650 && m->radius>0 && m->period>0 &&
                 o->w>0 && o->w<300 && safe(m->phase)))return 0;
            d.bucket_x=LEFT+m->anchor.x*SCALE;d.bucket_radius=m->radius*SCALE;
            d.bucket_period=m->period*.01f;d.bucket_phase=m->phase;d.bucket_half=o->w*SCALE*.5f;bucket++;
        } else if(!strcmp(o->name,"fever") && o->kind==8 && m && o->subid>=1 && o->subid<=5) {
            int j=o->subid-1;
            if(d.fever_score[j] || !safe(m->anchor.x) || o->portal_score<=0 || o->portal_score>1000000)return 0;
            d.fever_x[j]=LEFT+m->anchor.x*SCALE;d.fever_score[j]=o->portal_score;fever++;
        } else if(!strcmp(o->name,"flipper") && o->kind==3 && m) {
            int j=m->anchor.x<325?0:1;FlipperDef *p=&d.flipper[j];
            if(p->count || o->count<3 || o->count>LEVEL_POINTS || !safe(m->anchor.x) ||
               !safe(m->anchor.y) || !safe(o->poly_rotation) || !(m->max_angle>0 && m->max_angle<=PI))return 0;
            p->x=LEFT+m->anchor.x*SCALE;p->y=TOP+m->anchor.y*SCALE;
            p->angle=o->poly_rotation;p->lift=m->max_angle;p->count=o->count;
            for(int k=0;k<o->count;k++){
                if(!safe(o->points[k].x)||!safe(o->points[k].y))return 0;
                p->point[k]=(LevelPoint){o->points[k].x*SCALE,o->points[k].y*SCALE};
            }flips++;
        }
    }
    if(bucket!=1 || fever!=5 || flips!=2)return 0;
    d.ready=1;*out=d;return 1;
}
void level_motion(Game *g,float time) {
    /* Same-time objects sharing a mover reuse its pose. Toggle movers keep
     * their own time, and linked parent recursion is unchanged. */
    LevelPoint cached[LEVEL_MOVERS];float angles[LEVEL_MOVERS];
    unsigned char valid[LEVEL_MOVERS]={0};
    for(int i=0;i<g->n;i++) {
        Peg *p=&g->peg[i];
        if(!p->mover)continue;
        LevelPoint now;float a;
        float at=p->move_toggle?(p->toggle_stopped?p->toggle_at:time-p->toggle_offset):time;
        int index=p->mover-1;
        if(!p->move_toggle && index>=0 && index<g->mover_count && valid[index]){now=cached[index];a=angles[index];}
        else {
            motion(g,p->mover,at,0,&now,&a);
            if(!p->move_toggle && index>=0 && index<g->mover_count){cached[index]=now;angles[index]=a;valid[index]=1;}
        }
        p->x=p->initial_x+(now.x-p->motion_x0)*SCALE;
        p->y=p->initial_y+(now.y-p->motion_y0)*SCALE;
        p->angle=wrap_pi(p->initial_angle+wrap_pi(a-p->motion_angle0));
    }
}
int parse_level(Game *g,const uint8_t *data,unsigned len) {
    static LevelData l;memset(g,0,sizeof *g);
    if(!level_decode(&l,data,len))return 0;
    g->mover_count=l.movers;
    memcpy(g->movers,l.mover,(unsigned)l.movers*sizeof(LevelMover));
    for(int i=0;i<l.movers;i++) {
        LevelMover *m=&g->movers[i];
        if(!safe(m->anchor.x)||!safe(m->anchor.y)||!safe(m->phase)||!safe(m->path_angle)||
           !safe(m->post_delay)||!safe(m->max_angle)||!safe(m->parent_last.x)||!safe(m->parent_last.y))return 0;
        m->parent=m->parent?level_mover_index(&l,m->parent)+1:0;
    }
    for(int i=0;i<l.objects;i++) {
        const LevelObject *o=&l.object[i];
        if(g->n>=MAX_PEGS)return 0;
        Peg *p=&g->peg[g->n++];
        p->kind=o->kind;p->source_id=o->id;p->top=o->top;
        p->color=o->peg==3?4:o->peg==4?3:o->peg;
        p->collidable=p->color || ((o->flags&32)!=0);
        p->visible=p->color || ((o->flags&64)!=0);
        if(!o->top)p->collidable=p->visible=0;
        memcpy(p->image,o->image,sizeof p->image);
        p->move_toggle=!strcmp(o->logic,"movetoggle");p->toggle_stopped=p->move_toggle;
        p->flipper_rule=o->flipper;
        p->mover=o->mover?level_mover_index(&l,o->mover)+1:0;
        LevelPoint pos=o->pos;float a=0;
        if(p->mover) {
            const LevelMover *m=&g->movers[p->mover-1];
            motion(g,p->mover,0,0,&pos,&a);
            p->motion_x0=pos.x;p->motion_y0=pos.y;p->motion_angle0=a;
            if(m->flags&8192u)pos=m->current;
            p->rotating=1;
        }
        if(o->kind==2) {
            pos.x=(o->points[0].x+o->points[1].x)*.5f;
            pos.y=(o->points[0].y+o->points[1].y)*.5f;
        }
        if(!safe(pos.x)||!safe(pos.y))return 0;
        p->x=p->initial_x=LEFT+pos.x*SCALE;p->y=p->initial_y=TOP+pos.y*SCALE;
        if(o->kind==5) {
            if(!(o->radius>0 && o->radius<500))return 0;
            p->r=o->radius*SCALE;
        } else if(o->kind==6) {
            if(!(o->radius>0 && o->radius<=2000 && o->thickness>0 && o->thickness<200)||
               !safe(o->rotation)||!safe(o->sweep))return 0;
            p->r=o->thickness*.5f*SCALE;
            p->angle=wrap_pi(PI/2-o->rotation*PI/180);
            if(o->shape==5)p->half=o->radius*.5f*SCALE;
            else {
                p->arc_radius=o->radius*SCALE;p->arc_sweep=o->sweep*PI/360;
                p->half=p->arc_radius*p->arc_sweep;
            }
        } else if(o->kind==2 || o->kind==3) {
            p->count=o->count;p->angle=o->poly_rotation;
            if(!safe(p->angle))return 0;
            for(int j=0;j<o->count;j++) {
                LevelPoint v=o->points[j];
                if(o->kind==2){v.x-=pos.x;v.y-=pos.y;}
                if(!safe(v.x)||!safe(v.y))return 0;
                p->points[j]=(LevelPoint){v.x*SCALE,v.y*SCALE};
            }
        } else if(o->kind==8) {
            if(o->w<=0 || o->h<=0 || o->w>1000 || o->h>1000)return 0;
            p->portal_w=o->w*SCALE*.5f;p->portal_h=o->h*SCALE*.5f;
            p->portal_vx=o->velocity.x*SCALE;p->portal_vy=o->velocity.y*SCALE;
            p->portal_delay=clampf(o->out_delay*.01f,.15f,2);
            p->dest=o->dest;
        }
        p->initial_angle=p->angle;
        if(!p->color && p->top)g->obstacles++;
    }
    for(int i=0;i<g->n;i++)if(g->peg[i].dest) {
        int id=g->peg[i].dest;g->peg[i].dest=0;
        for(int j=0;j<g->n;j++)if(g->peg[j].source_id==id){g->peg[i].dest=j+1;break;}
        if(!g->peg[i].dest)return 0;
    }
    game_reset(g);return 1;
}

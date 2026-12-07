/* SPDX-License-Identifier: GPL-3.0-only */
#include "pego.h"
#include "geometry.h"
#include <string.h>

static unsigned le32(const uint8_t *p) {
    return (unsigned)p[0] | (unsigned)p[1]<<8 | (unsigned)p[2]<<16 | (unsigned)p[3]<<24;
}
/* Shared arc centerline for rendering and collision. Source orientation is
 * reconstructed from the saved tangent angle; endcaps are rounded. */
void peg_path(const Peg *p,float t,float *x,float *y) {
    float u=p->half*t,v=0;
    if(p->arc_radius>0) {
        float a=t*p->arc_sweep;
        u=p->arc_radius*fsin(a);v=p->arc_radius*(1-fcos(a));
    }
    float co=fcos(p->angle),si=fsin(p->angle);
    *x=p->x+u*co-v*si;*y=p->y+u*si+v*co;
}
static unsigned next_seed(unsigned *s) {
    *s=*s*1664525u+1013904223u;return *s;
}
/* The original trophy config specifies normal 25 orange. Some boards
 * preassign fewer colors. Retain all authored colors; fill from blue.
 * The precise original random selection algorithm is not known. */
int prepare_targets(Game *g,int master,unsigned seed,int orange_target,int balls) {
    if(orange_target<25 || orange_target>55 || balls<1 || balls>12)return 0;
    int orange=0,green=0,purple=0;
    for(int i=0;i<g->n;i++) {orange+=g->peg[i].color==2;green+=g->peg[i].color==3;purple+=g->peg[i].color==4;}
    /* Some authored boards specify more than 25; preserve those targets. */
    for(int color=2;color<=4;color++) {
        int need=color==2?orange_target-orange:color==3?2-green:1-purple;
        while(need>0) {
            int blue[MAX_PEGS],n=0;
            for(int i=0;i<g->n;i++) if(g->peg[i].color==1) blue[n++]=i;
            if(!n) return 0;
            g->peg[blue[next_seed(&seed)%(unsigned)n]].color=color;need--;
        }
    }
    for(int i=0;i<g->n;i++)g->peg[i].base_color=g->peg[i].color;
    g->master=master>=0 && master<10?master:0;g->rng=seed;g->start_balls=balls;game_reset(g);return 1;
}
int prepare_adventure(Game *g,int master,unsigned seed) {return prepare_targets(g,master,seed,25,12);}
/* Fixed 64 x 110-byte directory. Payloads follow in entry order.
 * The board entry is GL_RGBA / GL_UNSIGNED_SHORT_4_4_4_4. */
int decode_sheet(uint32_t *out,const uint8_t *data,unsigned len,const char *name,unsigned w,unsigned h) {
    if(!out || !data || !name || len<7040 || !w || !h || w>1024 || h>1024) return 0;
    unsigned off=7040,board=0,rgb565=0;
    for(unsigned i=0;i<64;i++) {
        const uint8_t *p=data+i*110;
        unsigned n=le32(p+90);
        if(!p[0]) {if(n) return 0;continue;}
        if(!n || n>len-off) return 0;
        if(memchr(p,0,90) && !strcmp((const char *)p,name)) {
            unsigned fmt=le32(p+94),type=le32(p+98);
            if(board || n!=w*h*2 || !((fmt==6408 && type==32819)||(fmt==6407 && type==33635)) || le32(p+102)!=w || le32(p+106)!=h) return 0;
            board=off;rgb565=type==33635;
        }
        off+=n;
    }
    if(off!=len || !board) return 0;
    for(unsigned i=0;i<w*h;i++) {
        unsigned v=data[board+i*2] | (unsigned)data[board+i*2+1]<<8;
        out[i]=rgb565?(0xff000000u | ((v>>11)*255/31)<<16 | (((v>>5)&63)*255/63)<<8 | (v&31)*255/31):((v&15)*17)<<24 | ((v>>12)*17)<<16 | (((v>>8)&15)*17)<<8 | ((v>>4)&15)*17;
    }
    return 1;
}
int decode_atlas(uint32_t *out,const uint8_t *data,unsigned len) {
    return decode_sheet(out,data,len,"images/board.png",256,512);
}
int game_fever_bonus(const Game *g,float x) {
    if(!g->devices.ready)return fever_bonus(x);
    int best=0;for(int i=1;i<5;i++)if(fabs_(x-g->devices.fever_x[i])<fabs_(x-g->devices.fever_x[best]))best=i;
    return g->devices.fever_score[best];
}
int fever_bonus(float x) {
    int bin=clampi((int)((x-LEFT)*5/(RIGHT-LEFT)),0,4);
    static const int value[]={10000,50000,100000,50000,10000};
    return value[bin];
}
int decode_bg(uint32_t *out,const uint8_t *data,unsigned len) {
    if(!out || !data || len!=20+278*233*2) return 0;
    for(unsigned i=0;i<278*233;i++) {
        unsigned v=data[20+i*2] | (unsigned)data[21+i*2]<<8;
        out[i]=((v>>11)*255/31)<<16 | (((v>>5)&63)*255/63)<<8 | (v&31)*255/31;
    }
    return 1;
}
static void update_motion(Game *g,float dt) {
    if(g->mover_count) {
        for(int i=0;i<g->n;i++) {
            Peg *p=&g->peg[i];if(!p->mover)continue;
            p->move_vx=p->x;p->move_vy=p->y;p->move_omega=p->angle;
            if(p->toggle_cooldown>0)p->toggle_cooldown-=dt;
        }
        level_motion(g,g->clock);
        for(int i=0;i<g->n;i++) {
            Peg *p=&g->peg[i];if(!p->mover)continue;
            p->move_vx=clampf((p->x-p->move_vx)/dt,-180,180);
            p->move_vy=clampf((p->y-p->move_vy)/dt,-180,180);
            p->move_omega=clampf(wrap_pi(p->angle-p->move_omega)/dt,-12,12);
        }
        return;
    }
    for(int i=0;i<g->n;i++) {
        Peg *p=&g->peg[i];
        if(!p->rotating) continue;
        if(p->rotating>=2) {
            p->motion_phase+=dt/p->period;
            if(p->motion_phase>=1) p->motion_phase-=1;
            float a=p->motion_phase*TAU;
            p->x=p->pivot_x+p->motion_radius*fcos(a);
            p->y=p->pivot_y-(p->rotating==4?0:p->rotating==3?p->motion_height*fsin(2*a):p->motion_radius*fsin(a));
            continue;
        }
        float a=wrap_pi(p->angle+TAU*dt/p->period);
        float phase=a-p->initial_angle,co=fcos(phase),si=fsin(phase);
        float x=p->initial_x-p->pivot_x,y=p->initial_y-p->pivot_y;
        p->x=p->pivot_x+x*co-y*si;p->y=p->pivot_y+x*si+y*co;p->angle=a;
    }
}
int game_multiplier(const Game *g){return g->orange<=3?10:g->orange<=6?5:g->orange<=10?3:g->orange<=15?2:1;}
int game_goal_left(const Game *g){return g->clear_all?g->remaining:g->orange;}
void game_reset(Game *g) {
    g->orange=0;g->remaining=0;
    for(int i=0;i<g->n;i++) {
        g->peg[i].toggle_stopped=g->peg[i].move_toggle;
        g->peg[i].toggle_at=g->peg[i].toggle_offset=g->peg[i].toggle_cooldown=0;
        g->peg[i].flipper_hidden=0;
        Peg *p=&g->peg[i];p->move_vx=p->move_vy=p->move_omega=0;
        p->bound=0;
        if(p->kind==2 || p->kind==3){
            float max=0;for(int j=0;j<p->count;j++){
                float x=p->points[j].x,y=p->points[j].y,d=x*x+y*y;if(d>max)max=d;
            }
            p->bound=fsqrt(max)+BALL_R+.1f;
        }
        if(g->peg[i].base_color)g->peg[i].color=g->peg[i].base_color;
        g->peg[i].alive=1;g->peg[i].hit=0;g->orange+=g->peg[i].color==2;g->remaining+=g->peg[i].color!=0;
        if(g->peg[i].rotating) {g->peg[i].x=g->peg[i].initial_x;g->peg[i].y=g->peg[i].initial_y;g->peg[i].angle=g->peg[i].initial_angle;g->peg[i].motion_phase=g->peg[i].initial_phase;}
    }
    g->style_points=g->catch_streak=g->fever_landings=0;g->style_last=-1;g->style_time=0;g->style_mask=0;
    g->start_orange=g->orange;
    g->balls=g->start_balls?g->start_balls:12;g->score=0;g->shot_score=0;g->flying=0;g->outcome=0;
    g->primary_active=0;g->caught=0;g->bonus=0;memset(g->extra,0,sizeof g->extra);
    g->pyramid=0;g->power_hits=0;g->spooky=g->fireball=g->blast=g->flower=0;g->portal_cooldown=0;g->shot_base=g->shot_hits=0;
    g->flippers=g->flip_down=g->zen=g->fire_next=g->fire_cap=g->triple=g->hat=g->spin_result=0;
    g->flip_lift=g->spin_timer=g->zen_shift=0;g->last_power=-1;
    if(!g->rng)g->rng=0x70656767u;
    g->guide=0;g->guide_next=0;g->angle=0;g->clock=0;g->elapsed=0;g->bucket=g->devices.ready?g->devices.bucket_x:187.5f;
}
void game_fire_preview(Game *g) {
    if(g->flying || g->outcome || !g->balls) return;
    g->shot_orange_start=g->orange;
    g->style_points=g->rim_hit=g->pyramid_hit=g->hot_hit=g->flip_pending=g->flip_hits=g->fever_after=g->fever_landings=g->ball_slot=0;
    memset(g->contact,0,sizeof g->contact);memset(g->extra_portal,0,sizeof g->extra_portal);
    memset(g->stuck_t,0,sizeof g->stuck_t);memset(g->low_t,0,sizeof g->low_t);memset(g->ghost_t,0,sizeof g->ghost_t);
    for(int i=0;i<3;i++)g->low_y[i]=0;
    g->style_mask=0;g->style_last=-1;g->style_time=0;
    g->balls--;g->flying=1;g->primary_active=1;g->caught=0;g->bonus=0;memset(g->extra,0,sizeof g->extra);g->shot_score=0;g->elapsed=0;g->guide_next=0;g->power_hits=0;
    g->shot_base=g->shot_hits=0;g->portal_cooldown=0;g->spin_result=0;g->spin_timer=0;
    g->last_power=-1;g->fireball=g->fire_next>0;g->fire_cap=g->fireball;
    if(g->fire_next>0)g->fire_next--;
    g->x=SHOOT_X;g->y=SHOOT_Y;
    g->vx=fsin(g->angle)*155.0f;g->vy=fcos(g->angle)*155.0f;
}
/* Same candidate order, scoring and physics as the synchronous searches.
 * mode -2 is Zen, -1 Easy, 0 Normal, 1 Hard, 2 Master.
 * Each call runs at most budget simulation ticks, so UI remains cooperative. */
void aim_search_begin(AimSearch *s,const Game *g,int mode,unsigned seed){
    s->seed=seed;s->mode=mode;s->index=s->ticks=0;s->value=-2147483647;
    s->count=mode==-2?7:mode<0?2:mode==0?4:mode==1?8:14;
    s->limit=mode==-2?720:360;s->best=g->angle;s->angle=g->angle;
}
int aim_search_step(AimSearch *s,const Game *g,int budget){
    static const float offset[]={0,-.025f,.025f,-.05f,.05f,-.075f,.075f};
    while(s->index<s->count && budget>0){
        if(!s->ticks){
            s->angle=s->mode==-2?clampf(g->angle+offset[s->index],-1.36f,1.36f):
                -1.34f+2.68f*(s->index+((next_seed(&s->seed)>>16)%100)*.01f)/s->count;
            s->trial=*g;s->trial.angle=s->angle;game_fire_preview(&s->trial);
        }
        if(s->trial.flying && s->ticks<s->limit){
            if(s->mode!=-2 && s->trial.flippers)game_flip(&s->trial,(s->ticks%36)<18);
            game_tick(&s->trial,1.0f/120);s->ticks++;budget--;
        }
        if(!s->trial.flying || s->ticks>=s->limit){
            int score=s->trial.score-g->score+s->trial.shot_score+
                (g->orange-s->trial.orange)*(s->mode==-2?3000:5000);
            if(s->mode==-2)score+=s->trial.caught*4000;
            else if(g->orange==s->trial.orange && s->trial.flying)score-=g->score/4;
            if(score>s->value){s->value=score;s->best=s->angle;}
            s->index++;s->ticks=0;
        }
    }
    return s->index>=s->count;
}
void game_fire_chosen(Game *g,float angle){
    if(g->flying || g->outcome || !g->balls)return;
    g->zen_shift=0;
    if(g->zen>0){g->zen--;g->zen_shift=angle-g->angle;}
    g->angle=angle;game_fire_preview(g);
}
void game_fire(Game *g){
    if(g->flying || g->outcome || !g->balls)return;
    float a=g->angle;
    if(g->zen>0){
        static AimSearch search;
        aim_search_begin(&search,g,-2,0);
        while(!aim_search_step(&search,g,720)){}
        a=search.best;
    }
    game_fire_chosen(g,a);
}
void game_flip(Game *g,int down) {g->flip_down=!!down;}
void flipper_vertex(const Game *g,int side,int vertex,float *x,float *y) {
    const FlipperDef *p=&g->devices.flipper[side<0?0:1];
    if(vertex<0 || vertex>=p->count){*x=p->x;*y=p->y;return;}
    float a=p->angle+side*g->flip_lift*p->lift,co=fcos(a),si=fsin(a);
    LevelPoint v=p->point[vertex];*x=p->x+v.x*co-v.y*si;*y=p->y+v.x*si+v.y*co;
}
void flipper_edge(const Game *g,int side,float *x1,float *y1,float *x2,float *y2) {
    if(g->devices.ready) {
        const FlipperDef *p=&g->devices.flipper[side<0?0:1];int tip=0;
        for(int j=1;j<p->count;j++)if(p->point[j].x*(-side)>p->point[tip].x*(-side))tip=j;
        *x1=p->x;*y1=p->y;flipper_vertex(g,side,tip,x2,y2);return;
    }
    *x1=side<0?LEFT+5:RIGHT-5;*y1=BOTTOM-12;
    float a=.34f-1.05f*g->flip_lift;
    *x2=*x1-side*43*fcos(a);*y2=*y1+43*fsin(a);
}
/* Style awards are a separate ledger: never use them for free-ball thresholds. */
static void style(Game *g,int id) {
    static const int normal[STYLE_COUNT]={5000,25000,50000,25000,25000,25000,100000,50000,50000,50000,25000,100000,10000,25000,10000,25000,25000};
    static const int duel[STYLE_COUNT]={2500,5000,10000,5000,5000,5000,10000,5000,5000,0,5000,10000,5000,5000,2500,5000,0};
    if(id<0 || id>=STYLE_COUNT || (g->style_mask&(1u<<id)))return;
    int points=g->duel?duel[id]:normal[id];if(!points)return;
    g->style_mask|=1u<<id;g->style_points+=points;g->style_last=id;g->style_time=1.8f;
}
const char *game_style_name(const Game *g) {
    static const char *names[STYLE_COUNT]={"FREE BALL SKILLZ","LONG SHOT","SUPER LONG SHOT","KICK THE BUCKET","LUCKY BOUNCE","MAD SKILLZ","CRAZY MAD SKILLZ","EXTREME SLIDE","ORANGE ATTACK","COOL CLEAR","MULTIBALL MADNESS","FREE BALL FRENZY","PYRAMID PICKUP","FLIPPER MANIAC","HAT TRICK","HOT STUFF","DOUBLE POWER"};
    static const char *double_name[]={"DOUBLE GUIDE","TRIPLE PLAY","PYRAMID PILEUP","BIG BANG","FLIP OUT","SPOOKTACULAR","PETAL TO THE METAL","SPIN AGAIN","GREAT BALLS OF FIRE","ZEN MANIAC"};
    if(g->style_last==STYLE_DOUBLE && g->master>=0 && g->master<10)return double_name[g->master];
    return g->style_last>=0 && g->style_last<STYLE_COUNT?names[g->style_last]:"";
}
static void finish(Game *g) {
    if(g->caught && g->shot_hits==1)style(g,STYLE_FREEBALL);
    if(g->caught && g->shot_hits){
        if(g->caught>1)style(g,STYLE_FRENZY);
        if(g->rim_hit && g->elapsed-g->rim_time>.35f)style(g,STYLE_LUCKY);
        if(g->pyramid_hit)style(g,STYLE_PYRAMID);
        if(g->hot_hit)style(g,STYLE_HOT);
        if(g->hat)style(g,STYLE_HAT);
    }
    if(g->caught){g->catch_streak++;if(g->catch_streak==5 && g->shot_hits)style(g,STYLE_MAD);
        if(g->catch_streak==10 && g->shot_hits)style(g,STYLE_CRAZY);
    }else g->catch_streak=0;
    if(g->shot_orange_start>=5 && g->shot_orange_start-g->orange>=(g->shot_orange_start*4+4)/5)style(g,STYLE_ORANGE);
    if(g->power_hits>=2)style(g,STYLE_DOUBLE);
    if(!g->remaining && g->fever_after && g->shot_hits>1)style(g,STYLE_CLEAR);
    if(!game_goal_left(g)) {
        if(!g->duel && !g->remaining)g->bonus=g->fever_landings*100000;
        g->shot_score+=g->bonus+g->balls*(g->duel?5000:10000);
    } else if(g->duel){
        int thresholds=(g->shot_score>=25000)+(g->shot_score>=75000)+(g->shot_score>=125000);
        g->shot_score+=thresholds*2500;
        for(int i=0;i<g->caught;i++){g->shot_score+=g->duel_bucket;g->duel_bucket+=5000;}
    } else {
        g->balls+=g->caught;
        g->balls+=(g->shot_score>=25000)+(g->shot_score>=75000)+(g->shot_score>=125000);
    }
    g->score+=g->shot_score+g->style_points;
    g->style_points=0;
    if(g->duel && g->orange==g->shot_orange_start)g->score-=g->score/4;
    g->shot_score=0;
    for(int i=0;i<g->n;i++) if(g->peg[i].hit) {g->peg[i].alive=0;g->peg[i].hit=0;}
    g->flying=0;g->spooky=g->fireball=g->fire_cap=0;g->flip_down=0;
    if(g->flippers>0)g->flippers--;
    if(g->triple>0)g->triple--;
    if(g->hat>0)g->hat--;
    if(g->pyramid>0) g->pyramid--;
    if(g->guide>0) g->guide--;
    if(g->guide_next) g->guide+=3*g->guide_next;
    if(!game_goal_left(g)) g->outcome=1;
    else if(!g->balls) g->outcome=-1;
    if(!g->outcome) {
        int blue[MAX_PEGS],n=0,previous=-1;
        for(int i=0;i<g->n;i++)if(g->peg[i].alive){
            if(g->peg[i].color==4){g->peg[i].color=1;previous=i;}
            else if(g->peg[i].color==1)blue[n++]=i;
        }
        /* The purple peg must move if any other blue peg remains. */
        if(n)g->peg[blue[next_seed(&g->rng)%(unsigned)n]].color=4;
        else if(previous>=0)g->peg[previous].color=4;
    }
}
/* Reconstructed slope geometry; shared by rendering and physics.
 * Central opening remains clear for free-ball catches. */
void pyramid_edge(float bucket,int side,float *x1,float *y1,float *x2,float *y2) {
    *x1=bucket+side*25.0f;*y1=BOTTOM-16.0f;
    *x2=bucket+side*49.0f;*y2=BOTTOM-2.0f;
}
static void bounce_pyramid(Game *g) {
    if(!g->pyramid || !game_goal_left(g) || g->y<BOTTOM-24 || g->vy<=0) return;
    for(int side=-1;side<=1;side+=2) {
        float x1,y1,x2,y2;pyramid_edge(g->bucket,side,&x1,&y1,&x2,&y2);
        float ux=x2-x1,uy=y2-y1;
        float t=clampf(((g->x-x1)*ux+(g->y-y1)*uy)/(ux*ux+uy*uy),0,1);
        float cx=x1+t*ux,cy=y1+t*uy,dx=g->x-cx,dy=g->y-cy;
        float d2=dx*dx+dy*dy,r=BALL_R+1.5f;
        if(d2>=r*r || dy>1.0f) continue;
        float d=fsqrt(d2),nx=d>.01f?dx/d:0,ny=d>.01f?dy/d:-1;
        float v=g->vx*nx+g->vy*ny;
        if(v>=0) continue;
        g->x=cx+nx*(r+.1f);g->y=cy+ny*(r+.1f);
        g->vx-=2.0f*v*nx;g->vy-=2.0f*v*ny;g->pyramid_hit=1;
        if(g->vy>-65) g->vy=-65;
        break;
    }
}
static void score_peg(Game *g,Peg *p) {
    if(!p->alive || !p->color || p->hit)return;
    p->hit=1;
    int was_fever=!game_goal_left(g);
    if(p->color==2){g->orange--;if(!g->orange && g->rim_hit)style(g,STYLE_KICK);}
    g->remaining--;
    if(was_fever)g->fever_after=1;
    int mult=game_multiplier(g);
    g->shot_base+=was_fever?(p->color==4?10000:1000):(p->color==4?500:p->color==2?100:10)*mult;
    g->shot_hits++;g->shot_score=g->shot_base*g->shot_hits*(g->triple?3:1);
}
/* Direct contacts only: area powers must not manufacture travel-based style shots.
 * Distances use the board width; slide uses close successive contact centers. */
static void direct_style(Game *g,const Peg *p) {
    if(p->hit || !p->color)return;
    StyleContact *c=&g->contact[g->ball_slot];
    if(c->hits){
        float dx=p->x-c->peg_x,dy=p->y-c->peg_y;
        c->slide=dx*dx+dy*dy<=16*16?c->slide+1:1;
        if(c->slide>=12)style(g,STYLE_SLIDE);
    }else c->slide=1;
    c->hits++;c->peg_x=p->x;c->peg_y=p->y;
    if(p->color!=1){
        if(c->color_hit && c->hits-c->color_hit<=3){
            float dx=p->x-c->color_x,dy=p->y-c->color_y,d=dx*dx+dy*dy;
            float span=(RIGHT-LEFT)/3.0f;
            if(d>=4*span*span)style(g,STYLE_SUPERLONG);
            else if(d>=span*span)style(g,STYLE_LONG);
        }
        c->color_hit=c->hits;c->color_x=p->x;c->color_y=p->y;
    }
    if(g->flip_pending){g->flip_pending=0;if(++g->flip_hits>=4)style(g,STYLE_FLIPPER);}
}
static void activate_power(Game *g,int power,Peg *p,float nx) {
    g->last_power=power;
    switch(power) {
    case 0:g->guide_next++;break;
    case 1:
        if(!g->orange)style(g,STYLE_MULTI);
        for(int j=0;j<2;j++) if(!g->extra[j].active) {
            float side=nx<0?1.0f:-1.0f;
            g->extra[j]=(ExtraBall){clampf(p->x+side*(p->r+BALL_R+1),LEFT+BALL_R,RIGHT-BALL_R),p->y,side*135.0f,-35.0f,1};
            g->contact[j+1]=(StyleContact){0};g->extra_portal[j]=0;g->stuck_t[j+1]=g->low_t[j+1]=g->ghost_t[j+1]=0;g->low_y[j+1]=0;break;
        }
        break;
    case 2:g->pyramid+=5;break;
    case 3: {
        /* Newly lit green pegs trigger a second blast. The hit flag is
         * set before enqueuing, so a peg cannot enqueue twice. */
        int queue[MAX_PEGS],head=0,tail=1;
        queue[0]=(int)(p-g->peg);
        while(head<tail){
            Peg *center=&g->peg[queue[head++]];
            for(int j=0;j<g->n;j++){
                Peg *q=&g->peg[j];float u=q->x-center->x,v=q->y-center->y;
                if(u*u+v*v<45*45 && q->alive && !q->hit && q->color){
                    score_peg(g,q);
                    if(q->color==3){g->power_hits++;if(tail<MAX_PEGS)queue[tail++]=j;}
                }
            }
        }
        break;
    }
    case 4:g->flippers+=3;break;
    case 5:g->spooky++;break;
    case 6: {
        int n=(g->orange+4)/5;
        while(n-->0) {
            int best=-1;float dist=1e20f;
            for(int j=0;j<g->n;j++) {
                Peg *q=&g->peg[j];float dx=q->x-p->x,dy=q->y-p->y,d=dx*dx+dy*dy;
                if(q->color==2 && q->alive && !q->hit && d<dist){dist=d;best=j;}
            }
            if(best>=0)score_peg(g,&g->peg[best]);
        }
        break;
    }
    case 7: {
        unsigned spin=next_seed(&g->rng)>>16;
        g->spin_result=1+(int)(spin%4);g->spin_timer=.9f;
        if(g->spin_result==1)g->balls++;
        else if(g->spin_result==2){g->triple+=2;g->shot_score=g->shot_base*g->shot_hits*3;}
        else if(g->spin_result==3)g->hat+=2;
        else {
            int other=(int)((next_seed(&g->rng)>>16)%9);if(other>=7)other++;
            activate_power(g,other,p,nx);
        }
        break;
    }
    case 8:g->fire_next++;break;
    case 9:g->zen++;break;
    default:break;
    }
}
static void bounce_flippers(Game *g) {
    if(!g->flippers || !game_goal_left(g) || g->y<BOTTOM-85)return;
    for(int side=-1;side<=1;side+=2) {
        float x1,y1,x2,y2;flipper_edge(g,side,&x1,&y1,&x2,&y2);
        if(g->devices.ready) {
            const FlipperDef *p=&g->devices.flipper[side<0?0:1];
            float best=BALL_R*BALL_R,bx=0,by=0;int found=0;
            for(int j=1;j<p->count;j++) {
                float ax,ay,cx,cy;flipper_vertex(g,side,j-1,&ax,&ay);flipper_vertex(g,side,j,&cx,&cy);
                float ux=cx-ax,uy=cy-ay,d=ux*ux+uy*uy;if(d<.001f)continue;
                float t=clampf(((g->x-ax)*ux+(g->y-ay)*uy)/d,0,1);
                float qx=ax+t*ux,qy=ay+t*uy,dx=g->x-qx,dy=g->y-qy;
                if(dx*dx+dy*dy<best && dy<=1){best=dx*dx+dy*dy;bx=qx;by=qy;found=1;}
            }
            if(found && g->vy>=0){g->x=bx;g->y=by-BALL_R-.1f;g->vy=g->flip_down?-235:-fabs_(g->vy)*.65f;g->vx-=side*(g->flip_down?120:25);g->flip_pending=1;return;}
            continue;
        }
        float ux=x2-x1,uy=y2-y1;
        float t=clampf(((g->x-x1)*ux+(g->y-y1)*uy)/(ux*ux+uy*uy),0,1);
        float cx=x1+t*ux,cy=y1+t*uy,dx=g->x-cx,dy=g->y-cy,r=BALL_R+3;
        if(dx*dx+dy*dy>=r*r || dy>1 || g->vy<0)continue;
        g->y=cy-r;g->flip_pending=1;
        if(g->flip_down) {g->vy=-235;g->vx=-side*(70+80*t);}
        else {g->vy=-fabs_(g->vy)*.65f;g->vx-=side*25;}
        break;
    }
}
static int polygon_contact(const Peg *p,float x,float y,float *cx,float *cy) {
    float co=fcos(p->angle),si=fsin(p->angle),best=BALL_R*BALL_R;
    int hit=0;
    for(int j=1;j<p->count;j++) {
        LevelPoint a=p->points[j-1],b=p->points[j];
        float ax=p->x+a.x*co-a.y*si,ay=p->y+a.x*si+a.y*co;
        float bx=p->x+b.x*co-b.y*si,by=p->y+b.x*si+b.y*co;
        float u=bx-ax,v=by-ay,d=u*u+v*v;
        if(d<.0001f)continue;
        float t=clampf(((x-ax)*u+(y-ay)*v)/d,0,1);
        float px=ax+t*u,py=ay+t*v,dx=x-px,dy=y-py;
        if(dx*dx+dy*dy<best){best=dx*dx+dy*dy;*cx=px;*cy=py;hit=1;}
    }
    return hit;
}
/* Closest point on a solid peg's surface to the ball, sharing the exact
 * shapes used for rendering. Returns 0 when the peg is out of reach. */
static int peg_contact(const Game *g,const Peg *p,float *pcx,float *pcy,float *pdx,float *pdy,float *pr){
    float dx=g->x-p->x,dy=g->y-p->y,r=p->r+BALL_R*(g->fireball?1.3f:1);
    float cx=p->x,cy=p->y;
    if(p->kind==2 || p->kind==3) {
        if(p->bound>0 && (fabs_(dx)>p->bound || fabs_(dy)>p->bound))return 0;
        if(!polygon_contact(p,g->x,g->y,&cx,&cy))return 0;
        dx=g->x-cx;dy=g->y-cy;r=BALL_R;
    } else if(p->color==0 && p->rotating==4) {
        /* Exact rectangle closest point; inside contacts resolve to
         * the nearest face, rather than treating poles as round pegs. */
        float u=clampf(dx,-p->half,p->half),v=clampf(dy,-p->r,p->r);
        if(u==dx && v==dy) {
            if(p->half-fabs_(dx)<p->r-fabs_(dy)) u=dx<0?-p->half:p->half;
            else v=dy<0?-p->r:p->r;
            cx=p->x+u;cy=p->y+v;
            dx=u-dx;dy=v-dy;
        } else {cx=p->x+u;cy=p->y+v;dx=g->x-cx;dy=g->y-cy;}
        r=BALL_R;
    } else if(p->half>0) {
        /* Bound expensive trig to nearby arcs. */
        float reach=p->half+r;
        if(dx*dx+dy*dy>reach*reach) return 0;
        float co=fcos(p->angle),si=fsin(p->angle);
        float u=dx*co+dy*si,v=-dx*si+dy*co;
        float t=p->arc_radius>0?clampf(fatan2(u,p->arc_radius-v)/p->arc_sweep,-1,1):
                clampf(u/p->half,-1,1);
        peg_path(p,t,&cx,&cy);dx=g->x-cx;dy=g->y-cy;
    }
    *pcx=cx;*pcy=cy;*pdx=dx;*pdy=dy;*pr=r;return 1;
}
/* Position-only passes: a ball pressed between two pegs is pushed out of
 * one into the other by a single sequential pass, and sinks over time. */
static int relax_contacts(Game *g,int ghost,int skip_movers){
    for(int pass=0;pass<8;pass++){
        int moved=0;
        for(int i=0;i<g->n;i++){
            const Peg *p=&g->peg[i];
            if(!p->alive || p->kind==8 || (p->kind && !p->collidable) || (ghost && !p->color) || (g->fireball && p->color))continue;
            if(skip_movers && (p->rotating || p->mover))continue;
            float cx,cy,dx,dy,r;
            if(!peg_contact(g,p,&cx,&cy,&dx,&dy,&r))continue;
            float d2=dx*dx+dy*dy;if(d2>=r*r)continue;
            float d=fsqrt(d2),nx=d>0.01f?dx/d:0,ny=d>0.01f?dy/d:-1;
            g->x=cx+nx*(r+0.1f);g->y=cy+ny*(r+0.1f);moved=1;
        }
        if(!moved)return 1;
    }
    return 0;
}
/* Stuck ball. A ball is stuck when it stays inside a STUCK_BOX square for
 * STUCK_TIME s (resting, or rattling in a pocket), or reaches no new low
 * point for LOW_TIME s (riding a moving peg). Then lit pegs it touches are
 * removed early, as in the original. If nothing lit holds it, unlit
 * obstacles become passable for GHOST_TIME s so it drops out; a nudge can
 * bounce straight back into a closed pocket. Walls and pegs stay solid. */
#define STUCK_BOX 18.0f
#define STUCK_TIME 1.2f
#define LOW_TIME 5.0f
#define STUCK_GRACE .25f
#define GHOST_TIME .6f
static void stuck_reset(Game *g,int slot){
    float *b=g->stuck_box[slot];b[0]=b[2]=g->x;b[1]=b[3]=g->y;
    g->stuck_t[slot]=0;g->low_y[slot]=g->y;g->low_t[slot]=0;
}
static int step_ball(Game *g,float dt) {
    int slot=g->ball_slot;
    float *box=g->stuck_box[slot];
    if(g->stuck_t[slot]<=0 && g->low_t[slot]<=0)stuck_reset(g,slot);
    if(g->x<box[0])box[0]=g->x;
    if(g->x>box[2])box[2]=g->x;
    if(g->y<box[1])box[1]=g->y;
    if(g->y>box[3])box[3]=g->y;
    if(box[2]-box[0]>STUCK_BOX || box[3]-box[1]>STUCK_BOX){box[0]=box[2]=g->x;box[1]=box[3]=g->y;g->stuck_t[slot]=0;}
    g->stuck_t[slot]+=dt;
    if(g->y>g->low_y[slot]+3){g->low_y[slot]=g->y;g->low_t[slot]=0;}
    g->low_t[slot]+=dt;
    if(g->ghost_t[slot]>0){g->ghost_t[slot]-=dt;if(g->ghost_t[slot]<0)g->ghost_t[slot]=0;}
    int ghost=g->ghost_t[slot]>0,touched=0;
    float stuck_for=g->stuck_t[slot]-STUCK_TIME,low_for=g->low_t[slot]-LOW_TIME;
    float over=stuck_for>low_for?stuck_for:low_for;
    int armed=over>=0,popped=0;
    float px=g->x,py=g->y;
    g->vy+=210.0f*dt;
    g->x+=g->vx*dt;g->y+=g->vy*dt;
    if(g->x<LEFT+BALL_R) {g->x=LEFT+BALL_R;g->vx=fabs_(g->vx)*0.9f;}
    if(g->x>RIGHT-BALL_R) {g->x=RIGHT-BALL_R;g->vx=-fabs_(g->vx)*0.9f;}
    if(g->y<TOP+BALL_R) {g->y=TOP+BALL_R;g->vy=fabs_(g->vy)*0.9f;}
    for(int i=0;i<g->n;i++) {
        Peg *p=&g->peg[i];
        if(!p->alive) continue;
        if(p->kind==8) {
            if(p->top && p->dest && g->portal_cooldown<=0 && fabs_(g->x-p->x)<p->portal_w && fabs_(g->y-p->y)<p->portal_h) {
                const Peg *target=&g->peg[p->dest-1];g->x=target->x;g->y=target->y;
                stuck_reset(g,slot);
                if(p->portal_vx || p->portal_vy){g->vx=p->portal_vx;g->vy=p->portal_vy;}
                else if(g->vy<60)g->vy=60;
                g->portal_cooldown=p->portal_delay+.2f;
            }
            continue;
        }
        if(p->kind && !p->collidable)continue;
        if(ghost && !p->color)continue;
        float dx=g->x-p->x,dy=g->y-p->y,r=p->r+BALL_R*(g->fireball?1.3f:1);
        if(g->hat && p->color && !p->hit && dx*dx+(dy-8)*(dy-8)<(p->r+7)*(p->r+7)) {
            score_peg(g,p);if(p->color==3){g->power_hits++;activate_power(g,g->master,p,dx<0?-1:1);}
        }
        float cx,cy;int round_peg=!p->kind && p->half<=0;
        if(!peg_contact(g,p,&cx,&cy,&dx,&dy,&r))continue;
        float d2=dx*dx+dy*dy;
        if(d2>=r*r) continue;
        touched=1;
        if(armed && p->hit && p->color){p->alive=0;popped=1;continue;}
        float d=fsqrt(d2),nx=d>0.01f?dx/d:0,ny=d>0.01f?dy/d:-1;
        if(p->move_toggle && p->toggle_cooldown<=0) {
            if(p->toggle_stopped)p->toggle_offset=g->clock-p->toggle_at;
            else p->toggle_at=g->clock-p->toggle_offset;
            p->toggle_stopped=!p->toggle_stopped;p->toggle_cooldown=.3f;
        }
        if(!(g->fireball && p->color)) {
            g->x=cx+nx*(r+0.1f);g->y=cy+ny*(r+0.1f);
            float vx=p->move_vx-(cy-p->y)*p->move_omega,vy=p->move_vy+(cx-p->x)*p->move_omega;
            float v=(g->vx-vx)*nx+(g->vy-vy)*ny;
            if(v<0) {g->vx-=1.8f*v*nx;g->vy-=1.8f*v*ny;}
            /* A ball cannot balance on a round peg's apex: break the
             * symmetry so it rolls off instead of bouncing in place. */
            if(round_peg && ny<-.98f && fabs_(g->vx-vx)<6.0f)
                g->vx+=(((int)(g->elapsed*120)&1)?12.0f:-12.0f);
        }
        if(p->color && !p->hit) {
            direct_style(g,p);score_peg(g,p);
            if(p->color==3) {
                g->power_hits++;
                activate_power(g,g->master,p,nx);
            }
        }
    }
    /* No valid spot. If a moving peg is crushing the ball against fixed
     * shapes, keep it clear of the fixed ones and let the mover pass over
     * it. Otherwise (a jam between fixed shapes) stay where the ball last
     * was, at rest, so the stuck rules free it instead of letting it creep
     * through a gap narrower than itself. */
    if(touched && !relax_contacts(g,ghost,0) && !relax_contacts(g,ghost,1))
        {g->x=px;g->y=py;g->vx=g->vy=0;}
    if(popped)stuck_reset(g,slot);
    else if(armed && over>=STUCK_GRACE && (touched || stuck_for>=0)){
        g->ghost_t[slot]=GHOST_TIME;stuck_reset(g,slot);
    }
    bounce_pyramid(g);bounce_flippers(g);
    /* Bucket rim has two solid edges, leaving the original catch width open.
     * Resolve against a moving surface rather than a stationary wall. */
    if(game_goal_left(g) && g->vy>0 && g->y>BOTTOM-18 && g->y<BOTTOM-3){
        float half=g->devices.ready?g->devices.bucket_half:25.0f;
        for(int side=-1;side<=1;side+=2){
            float cx=g->bucket+side*half,cy=BOTTOM-7;
            float dx=g->x-cx,dy=g->y-cy,rr=BALL_R+2,d2=dx*dx+dy*dy;
            if(d2>=rr*rr || dy>0)continue;
            float d=fsqrt(d2),nx=d>.01f?dx/d:0,ny=d>.01f?dy/d:-1;
            float v=(g->vx-g->bucket_vx)*nx+g->vy*ny;
            if(v>=0)continue;
            g->x=cx+nx*(rr+.1f);g->y=cy+ny*(rr+.1f);
            g->vx-=1.8f*v*nx;g->vy-=1.8f*v*ny;
            g->rim_hit=1;g->rim_time=g->elapsed;break;
        }
    }
    if(g->fire_cap && game_goal_left(g) && g->vy>0 && g->y>=BOTTOM-12 && g->y<BOTTOM && fabs_(g->x-g->bucket)<(g->devices.ready?g->devices.bucket_half:25.0f)) {
        g->y=BOTTOM-13;g->vy=-200;g->fire_cap=0;g->hot_hit=1;
    }
    float speed2=g->vx*g->vx+g->vy*g->vy;
    if(speed2>330.0f*330.0f) {float f=330.0f/fsqrt(speed2);g->vx*=f;g->vy*=f;}
    if(g->y>=BOTTOM-BALL_R || g->elapsed>=18.0f) {
        if(g->spooky && game_goal_left(g) && g->elapsed<18.0f) {g->spooky--;g->y=TOP+BALL_R;g->vy=fabs_(g->vy);stuck_reset(g,slot);return 1;}
        if(!game_goal_left(g)) {g->fever_landings++;g->bonus+=game_fever_bonus(g,g->x)/(g->duel?2:1);}
        else if(g->y>=BOTTOM-BALL_R && fabs_(g->x-g->bucket)<(g->devices.ready?g->devices.bucket_half:25.0f)) g->caught++;
        return 0;
    }
    return 1;
}
/* Move at most SUBSTEP_PX per collision pass so a fast ball cannot sink
 * into, or pass through, a thin brick or peg between two checks. */
#define SUBSTEP_PX 1.5f
static int substep_ball(Game *g,float dt){
    float speed=fsqrt(g->vx*g->vx+g->vy*g->vy)+210.0f*dt;
    int n=clampi((int)(speed*dt/SUBSTEP_PX)+1,1,4);
    for(int i=0;i<n;i++)if(!step_ball(g,dt/n))return 0;
    return 1;
}
void game_tick(Game *g,float dt) {
    if(!(dt>0 && dt<=0.02f) || g->outcome) return;
    if(g->spin_timer>0){g->spin_timer-=dt;return;}
    g->flip_lift=clampf(g->flip_lift+(g->flip_down?1:-1)*dt*16,0,1);
    if(g->style_time>0)g->style_time-=dt;
    float old_bucket=g->bucket;
    g->clock+=dt;if(g->clock>1000.0f) g->clock-=1000.0f;
    if(g->devices.ready)g->bucket=g->devices.bucket_x+g->devices.bucket_radius*fcos(TAU*(g->devices.bucket_phase+g->clock/g->devices.bucket_period));
    else g->bucket=187.5f+109.0f*fsin(g->clock*1.55f);
    if(g->pyramid) g->bucket=clampf(g->bucket,LEFT+49,RIGHT-49);
    g->bucket_vx=clampf((g->bucket-old_bucket)/dt,-250,250);
    update_motion(g,dt);
    if(!g->flying) return;
    g->elapsed+=dt;g->portal_cooldown-=dt;g->ball_slot=0;
    if(g->primary_active) g->primary_active=substep_ball(g,dt);
    float x=g->x,y=g->y,vx=g->vx,vy=g->vy,portal=g->portal_cooldown;
    for(int i=0;i<2;i++) if(g->extra[i].active) {
        ExtraBall *b=&g->extra[i];g->x=b->x;g->y=b->y;g->vx=b->vx;g->vy=b->vy;
        g->ball_slot=i+1;g->portal_cooldown=g->extra_portal[i]-dt;
        int active=substep_ball(g,dt);g->extra_portal[i]=g->portal_cooldown;
        *b=(ExtraBall){g->x,g->y,g->vx,g->vy,active};
    }
    g->x=x;g->y=y;g->vx=vx;g->vy=vy;g->portal_cooldown=portal;g->ball_slot=0;
    if(!g->primary_active && !g->extra[0].active && !g->extra[1].active) finish(g);
}

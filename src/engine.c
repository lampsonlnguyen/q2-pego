/* SPDX-License-Identifier: GPL-3.0-only */
#include "pego.h"
#include <string.h>

static float read_float(const uint8_t *p) {
    uint32_t v=(uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
    float f;
    memcpy(&f,&v,4);
    return f;
}

/* Record boundaries are validated against the archive's object count.
 * First nine adventure levels use round type 5, brick type 6 and scenery
 * types 2/3. Scenery is deliberately non-colliding in this alpha. */
static unsigned le32(const uint8_t *p) {
    return (unsigned)p[0] | (unsigned)p[1]<<8 | (unsigned)p[2]<<16 | (unsigned)p[3]<<24;
}
static int boundary(const uint8_t *p) {
    return le32(p)==1 && le32(p+4)>=2 && le32(p+4)<=8;
}
int parse_level(Game *g,const uint8_t *data,unsigned len) {
    memset(g,0,sizeof *g);
    if(!data || len<54 || len>65536 || !boundary(data+27)) return 0;
    unsigned expected=le32(data+23), count=0, i=27;
    if(!expected || expected>MAX_PEGS) return 0;
    int orange=0;
    while(i<len) {
        if(len-i<12 || !boundary(data+i)) return 0;
        unsigned j=i+12;
        while(j+12<=len && !boundary(data+j)) j++;
        if(j+12>len) j=len;
        unsigned size=j-i;
        const uint8_t *p=data+i;
        unsigned type=le32(p+4);
        float x=0,y=0,r=0,half=0,angle=0,arc_radius=0,arc_sweep=0;
        int c=0,rotating=0;
        float px=0,py=0,period=0,phase=0,motion_radius=0,motion_height=0;
        if(type==5 && le32(p+8)==0xe4 && size>=27 && size<=29) {
            c=p[12];x=read_float(p+size-12);y=read_float(p+size-8);r=read_float(p+size-4);
        } else if(type==5 && le32(p+8)==0xec && size>=46 && size<=53) {
            /* Round peg motion types 3 (circle) and 4 (figure eight).
             * Position at the stored phase is also present in the record. */
            unsigned a=p[13]==2?14:15;
            if(le32(p+a)!=1 || (p[a+4]!=3 && p[a+4]!=4)) return 0;
            unsigned mode=p[a+4],ms=p[a+13]|(unsigned)p[a+14]<<8;
            unsigned flag=p[a+15],end=size-13;
            if(ms<100 || ms>10000 || p[a+16]!=0x20 || p[size-5]!=0x11) return 0;
            if(mode==3 && (flag==2 || flag==6)) {
                if(end!=a+19+(flag==6?4:0)) return 0;
            } else if(mode==4 && (flag==0x12 || flag==0x16)) {
                if(end!=a+21+(flag==0x16?4:0)) return 0;
                unsigned h=a+19+(flag==0x16?4:0);
                motion_height=(p[h]|(unsigned)p[h+1]<<8)*.5f;
            } else return 0;
            c=p[12];px=read_float(p+a+5);py=read_float(p+a+9);
            motion_radius=p[a+17]|(unsigned)p[a+18]<<8;
            if(flag&4) phase=read_float(p+a+19);
            if(!(px>=0 && px<=650 && py>=0 && py<=540 && motion_radius>=1 &&
                 motion_radius<=400 && motion_height<=200 && phase>=0 && phase<=1)) return 0;
            period=ms*.001f;x=read_float(p+end);y=read_float(p+end+4);
            r=read_float(p+size-4);rotating=mode==3?2:3;
        } else if(type==6 && p[8]==0xec && p[9]==24 && (size==86 || size==89 || size==90)) {
            /* Owl circular motion records: source pivot, duration in ms,
             * saved position and curve tail. Initial pose is retained.
             * Direction/timing interpretation is provisional. */
            unsigned a=p[21]==2?22:23;
            if(p[20]<1 || p[20]>4 || le32(p+a)!=1 ||
               (p[a+4]!=13 && p[a+4]!=243) ||
               p[a+15]!=6 || (p[a+16]!=0x60 && p[a+16]!=0x68) ||
               p[size-22]!=0x90 || p[size-28]!=4 || p[size-27]!=8) return 0;
            c=p[20];px=read_float(p+a+5);py=read_float(p+a+9);
            unsigned ms=p[a+13]|(unsigned)p[a+14]<<8;
            if(ms<100 || ms>10000 || !(px>=0 && px<=650 && py>=0 && py<=540)) return 0;
            period=ms*0.001f;
            if(p[a+4]==243) period=-period;
            x=read_float(p+size-36);y=read_float(p+size-32);
            float sweep=read_float(p+size-20),thickness=read_float(p+size-16);
            arc_radius=read_float(p+size-12);
            angle=read_float(p+size-8)*(-PI/180.0f)+PI/2;
            if(!(sweep>=1 && sweep<=90 && thickness>=2 && thickness<=32 &&
                 arc_radius>=10 && arc_radius<=400 && angle>=-10 && angle<=10)) return 0;
            r=thickness*0.5f;arc_sweep=sweep*(PI/360.0f);half=arc_radius*arc_sweep;
            rotating=1;
        } else if(type==6 && p[8]==0xe4 && !p[9] && size>=43 && size<=48 &&
                  (p[size-19]==0x84 || p[size-23]==0x94)) {
            /* TotemPole compact straight brick: authored thickness, length,
             * orientation. The 0x94 variant has an extra float before those
             * dimensions; retained geometry does not interpret that field. */
            unsigned k=p[13]==2?14:15;
            if(p[k]!=0x10 || p[k+1]!=8 ||
               !((size-k==29 && p[k+10]==0x84) || (size-k==33 && p[k+10]==0x94))) return 0;
            c=p[12];x=read_float(p+k+2);y=read_float(p+k+6);
            float thickness=read_float(p+size-16),length=read_float(p+size-12);
            angle=PI/2-read_float(p+size-8)*(PI/180.0f);
            if(!(thickness>=6 && thickness<=32 && length>=8 && length<=120 && angle>=-10 && angle<=10)) return 0;
            r=thickness*.5f;half=length*.5f;
        } else if(type==6 && p[8]==0xe4 && size>=46 && size<=56) {
            /* Static curve: optional two float fields (flags 8/16), color
             * and variant bytes, then 10 08 position and tagged arc geometry.
             * Decode dimensions from the tail rather than record length. */
            unsigned flags=p[9];
            if(flags&~24u || p[10] || p[11]) return 0;
            unsigned start=12+4*((flags&8)!=0)+4*((flags&16)!=0),k=start+2;
            while(k<=start+5 && k+11<size && (p[k]!=0x10 || p[k+1]!=8)) k++;
            if(k>start+5 || k+11>=size || p[k]!=0x10 || p[k+1]!=8) return 0;
            unsigned tag=p[k+10],tail=size-k;
            if(!((tag==0x13 && tail==28) ||
                 ((tag==0x91 || tag==0x92 || tag==0x93) && tail==32) ||
                 ((tag==0x9a || tag==0x9b) && tail==33))) return 0;
            c=p[start];x=read_float(p+k+2);y=read_float(p+k+6);
            float sweep=read_float(p+size-(tag==0x13?16:20));
            float thickness=tag==0x13?20.0f:read_float(p+size-16);
            arc_radius=read_float(p+size-12);
            angle=read_float(p+size-8)*(-PI/180.0f)+PI/2;
            if(!(sweep>=1 && sweep<=90 && thickness>=2 && thickness<=32 &&
                 arc_radius>=10 && arc_radius<=400 && angle>=-10 && angle<=10)) return 0;
            r=thickness*0.5f;
            arc_sweep=sweep*(PI/360.0f);
            half=arc_radius*arc_sweep;
        } else if(type==3 && (size==99 || size==107 || size==111) &&
                  le32(p+8)==0x00101de8 && !memcmp(p+18,"pole",4)) {
            /* FourDoors: named rectangle with closed vertex list and
             * type-2 translation controller. Reject any other polygon. */
            if(le32(p+30)!=1 || p[34]!=2 || p[45]!=6 ||
               le32(p+size-44)!=5 || (p[46]!=0 && p[46]!=0x20)) return 0;
            float hx=-read_float(p+size-40),hy=-read_float(p+size-36);
            if(!(hx>0 && hx<=150 && hy>0 && hy<=20)) return 0;
            for(int v=0;v<5;v++) {
                static const int sx[]={-1,-1,1,1,-1},sy[]={-1,1,1,-1,-1};
                if(read_float(p+size-40+v*8)!=sx[v]*hx ||
                   read_float(p+size-36+v*8)!=sy[v]*hy) return 0;
            }
            px=read_float(p+35);py=read_float(p+39);
            unsigned ms=p[43]|(unsigned)p[44]<<8;
            motion_radius=p[47]|(unsigned)p[48]<<8;
            phase=read_float(p+49);
            if(!(px>=-150 && px<=800 && py>=0 && py<=540 &&
                 ms>=100 && ms<=10000 && motion_radius>=1 && motion_radius<=400 &&
                 phase>=0 && phase<1) || g->n>=MAX_PEGS) return 0;
            Peg *pole=&g->peg[g->n++];
            pole->color=0;pole->rotating=4;pole->r=hy*.444f;pole->half=hx*.444f;
            pole->pivot_x=LEFT+px*.444f;pole->pivot_y=TOP+py*.444f;
            pole->x=pole->initial_x=pole->pivot_x;
            pole->y=pole->initial_y=pole->pivot_y;
            pole->motion_radius=motion_radius*.444f;
            pole->period=ms*.001f;pole->initial_phase=pole->motion_phase=phase;
            g->obstacles++;count++;i=j;continue;
        } else if((type==2 && size==29) || (type==3 && size>=30 && size<=256)) {
            count++;i=j;continue;
        } else return 0;
        if(c<1 || c>4 || !(x>=0 && x<=650 && y>=0 && y<=540 && r>=3 && r<=24) || g->n>=MAX_PEGS) return 0;
        Peg *peg=&g->peg[g->n++];
        peg->x=LEFT+x*0.444f;peg->y=TOP+y*0.444f;
        peg->r=r*0.444f;peg->color=c;peg->half=half*0.444f;peg->angle=angle;
        peg->arc_radius=arc_radius*0.444f;peg->arc_sweep=arc_sweep;
        peg->rotating=rotating;peg->pivot_x=LEFT+px*.444f;peg->pivot_y=TOP+py*.444f;
        peg->initial_x=peg->x;peg->initial_y=peg->y;peg->initial_angle=angle;peg->period=period;
        peg->initial_phase=peg->motion_phase=phase;peg->motion_radius=motion_radius*.444f;peg->motion_height=motion_height*.444f;
        orange+=c==2;count++;i=j;
    }
    if(count!=expected || g->n<50 || orange<1 || orange>35) return 0;
    game_reset(g);return 1;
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
int prepare_adventure(Game *g,int master,unsigned seed) {
    int orange=0,green=0;
    for(int i=0;i<g->n;i++) {orange+=g->peg[i].color==2;green+=g->peg[i].color==3;}
    /* Some authored boards specify more than 25; preserve those targets. */
    for(int color=2;color<=3;color++) {
        int need=color==2?25-orange:master==1||master==2?2-green:0;
        while(need>0) {
            int blue[MAX_PEGS],n=0;
            for(int i=0;i<g->n;i++) if(g->peg[i].color==1) blue[n++]=i;
            if(!n) return 0;
            g->peg[blue[next_seed(&seed)%(unsigned)n]].color=color;need--;
        }
    }
    g->master=master;game_reset(g);return 1;
}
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
void game_reset(Game *g) {
    g->orange=0;
    for(int i=0;i<g->n;i++) {
        g->peg[i].alive=1;g->peg[i].hit=0;g->orange+=g->peg[i].color==2;
        if(g->peg[i].rotating) {g->peg[i].x=g->peg[i].initial_x;g->peg[i].y=g->peg[i].initial_y;g->peg[i].angle=g->peg[i].initial_angle;g->peg[i].motion_phase=g->peg[i].initial_phase;}
    }
    g->balls=12;g->score=0;g->shot_score=0;g->flying=0;g->outcome=0;
    g->primary_active=0;g->caught=0;g->bonus=0;memset(g->extra,0,sizeof g->extra);
    g->pyramid=0;g->power_hits=0;
    g->guide=0;g->guide_next=0;g->angle=0;g->clock=0;g->elapsed=0;g->bucket=187.5f;
}
void game_fire(Game *g) {
    if(g->flying || g->outcome || !g->balls) return;
    g->balls--;g->flying=1;g->primary_active=1;g->caught=0;g->bonus=0;memset(g->extra,0,sizeof g->extra);g->shot_score=0;g->elapsed=0;g->guide_next=0;g->power_hits=0;
    g->x=SHOOT_X;g->y=SHOOT_Y;
    g->vx=fsin(g->angle)*155.0f;g->vy=fcos(g->angle)*155.0f;
}
static void finish(Game *g) {
    if(!g->orange) {
        g->shot_score+=g->bonus+g->balls*10000;
    } else g->balls+=g->caught;
    if(g->orange && g->shot_score>=25000) g->balls++;
    g->score+=g->shot_score;g->shot_score=0;
    for(int i=0;i<g->n;i++) if(g->peg[i].hit) {g->peg[i].alive=0;g->peg[i].hit=0;}
    g->flying=0;
    if(g->pyramid>0) g->pyramid--;
    if(g->guide>0) g->guide--;
    if(g->guide_next) g->guide+=3*g->guide_next;
    if(!g->orange) g->outcome=1;
    else if(!g->balls) g->outcome=-1;
}
/* Reconstructed slope geometry; shared by rendering and physics.
 * Central opening remains clear for free-ball catches. */
void pyramid_edge(float bucket,int side,float *x1,float *y1,float *x2,float *y2) {
    *x1=bucket+side*25.0f;*y1=BOTTOM-16.0f;
    *x2=bucket+side*49.0f;*y2=BOTTOM-2.0f;
}
static void bounce_pyramid(Game *g) {
    if(!g->pyramid || !g->orange || g->y<BOTTOM-24 || g->vy<=0) return;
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
        g->vx-=2.0f*v*nx;g->vy-=2.0f*v*ny;
        if(g->vy>-65) g->vy=-65;
        break;
    }
}
static int step_ball(Game *g,float dt) {
    g->vy+=210.0f*dt;
    g->x+=g->vx*dt;g->y+=g->vy*dt;
    if(g->x<LEFT+BALL_R) {g->x=LEFT+BALL_R;g->vx=fabs_(g->vx)*0.9f;}
    if(g->x>RIGHT-BALL_R) {g->x=RIGHT-BALL_R;g->vx=-fabs_(g->vx)*0.9f;}
    if(g->y<TOP+BALL_R) {g->y=TOP+BALL_R;g->vy=fabs_(g->vy)*0.9f;}
    for(int i=0;i<g->n;i++) {
        Peg *p=&g->peg[i];
        if(!p->alive) continue;
        float dx=g->x-p->x,dy=g->y-p->y,r=p->r+BALL_R;
        float cx=p->x,cy=p->y;
        if(p->color==0 && p->rotating==4) {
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
            if(dx*dx+dy*dy>reach*reach) continue;
            float co=fcos(p->angle),si=fsin(p->angle);
            float u=dx*co+dy*si,v=-dx*si+dy*co;
            float t=p->arc_radius>0?clampf(fatan2(u,p->arc_radius-v)/p->arc_sweep,-1,1):
                    clampf(u/p->half,-1,1);
            peg_path(p,t,&cx,&cy);dx=g->x-cx;dy=g->y-cy;
        }
        float d2=dx*dx+dy*dy;
        if(d2>=r*r) continue;
        float d=fsqrt(d2),nx=d>0.01f?dx/d:0,ny=d>0.01f?dy/d:-1;
        g->x=cx+nx*(r+0.1f);g->y=cy+ny*(r+0.1f);
        float v=g->vx*nx+g->vy*ny;
        if(v<0) {g->vx-=1.8f*v*nx;g->vy-=1.8f*v*ny;}
        if(p->color && !p->hit) {
            p->hit=1;
            if(p->color==2) g->orange--;
            if(p->color==3) {
                g->power_hits++;
                if(g->master==1) {
                    for(int j=0;j<2;j++) if(!g->extra[j].active) {
                        float side=nx<0?1.0f:-1.0f;
                        g->extra[j]=(ExtraBall){clampf(p->x+side*(p->r+BALL_R+1),LEFT+BALL_R,RIGHT-BALL_R),p->y,side*135.0f,-35.0f,1};
                        break;
                    }
                } else if(g->master==2) g->pyramid+=5;
                else g->guide_next++;
            }
            int mult=g->orange<=3?10:g->orange<=6?5:g->orange<=10?3:g->orange<=15?2:1;
            g->shot_score+=(p->color==4?500:p->color==2?100:10)*mult;
        }
    }
    bounce_pyramid(g);
    float speed2=g->vx*g->vx+g->vy*g->vy;
    if(speed2>330.0f*330.0f) {float f=330.0f/fsqrt(speed2);g->vx*=f;g->vy*=f;}
    if(g->y>=BOTTOM-BALL_R || g->elapsed>=18.0f) {
        if(!g->orange) g->bonus+=fever_bonus(g->x);
        else if(g->y>=BOTTOM-BALL_R && fabs_(g->x-g->bucket)<25.0f) g->caught++;
        return 0;
    }
    return 1;
}
void game_tick(Game *g,float dt) {
    if(!(dt>0 && dt<=0.02f) || g->outcome) return;
    g->clock+=dt;if(g->clock>1000.0f) g->clock-=1000.0f;
    g->bucket=187.5f+109.0f*fsin(g->clock*1.55f);
    if(g->pyramid) g->bucket=clampf(g->bucket,LEFT+49,RIGHT-49);
    update_motion(g,dt);
    if(!g->flying) return;
    g->elapsed+=dt;
    if(g->primary_active) g->primary_active=step_ball(g,dt);
    float x=g->x,y=g->y,vx=g->vx,vy=g->vy;
    for(int i=0;i<2;i++) if(g->extra[i].active) {
        ExtraBall *b=&g->extra[i];g->x=b->x;g->y=b->y;g->vx=b->vx;g->vy=b->vy;
        int active=step_ball(g,dt);
        *b=(ExtraBall){g->x,g->y,g->vx,g->vy,active};
    }
    g->x=x;g->y=y;g->vx=vx;g->vy=vy;
    if(!g->primary_active && !g->extra[0].active && !g->extra[1].active) finish(g);
}

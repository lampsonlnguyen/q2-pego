/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PEGO_H
#define PEGO_H
#include "ps.h"
#include "level_data.h"
#define MAX_PEGS 160
#define LEFT 43
#define RIGHT 332
#define TOP 36
#define BOTTOM 283
#define SHOOT_X 187.5f
#define SHOOT_Y 45.0f
#define BALL_R 3.6f
typedef struct { float x,y,vx,vy; int active; } ExtraBall;
typedef struct { float x,y,r; int color,hit,alive; float half,angle,arc_radius,arc_sweep;
    float pivot_x,pivot_y,initial_x,initial_y,initial_angle,period;
    int rotating;
    float motion_phase,initial_phase,motion_radius,motion_height;
    int kind,mover,collidable,visible,count,dest,source_id,top,base_color;
    LevelPoint points[LEVEL_POINTS];
    char image[32];
    float portal_w,portal_h,portal_vx,portal_vy,portal_delay;
} Peg;
typedef struct {
    Peg peg[MAX_PEGS];
    int n,orange,balls,score,shot_score,flying,outcome,guide,guide_next;
    float x,y,vx,vy,angle,bucket,clock,elapsed;
    ExtraBall extra[2];
    int master,primary_active,caught,bonus,pyramid,power_hits;
    int obstacles,mover_count,shot_base,shot_hits,spooky,fireball,blast,flower;
    int flippers,flip_down,zen,fire_next,fire_cap,triple,hat,spin_result,last_power;
    float flip_lift,spin_timer,zen_shift;
    unsigned rng;
    float portal_cooldown;
    LevelMover movers[LEVEL_MOVERS];
} Game;
void pyramid_edge(float bucket,int side,float *x1,float *y1,float *x2,float *y2);
void level_motion(Game *g,float time);
void peg_path(const Peg *p,float t,float *x,float *y);
int prepare_adventure(Game *g,int master,unsigned seed);
int parse_level(Game *g,const uint8_t *data,unsigned len);
int decode_sheet(uint32_t *out,const uint8_t *data,unsigned len,const char *name,unsigned w,unsigned h);
int fever_bonus(float x);
int decode_atlas(uint32_t *out,const uint8_t *data,unsigned len);
int decode_bg(uint32_t *out,const uint8_t *data,unsigned len);
void game_reset(Game *g);
void game_fire(Game *g);
void game_fire_preview(Game *g);
void game_flip(Game *g,int down);
void flipper_edge(const Game *g,int side,float *x1,float *y1,float *x2,float *y2);
void game_tick(Game *g,float dt);
#endif

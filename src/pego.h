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
typedef struct { float color_x,color_y,peg_x,peg_y; int hits,color_hit,slide; } StyleContact;
enum {STYLE_FREEBALL,STYLE_LONG,STYLE_SUPERLONG,STYLE_KICK,STYLE_LUCKY,
    STYLE_MAD,STYLE_CRAZY,STYLE_SLIDE,STYLE_ORANGE,STYLE_CLEAR,STYLE_MULTI,
    STYLE_FRENZY,STYLE_PYRAMID,STYLE_FLIPPER,STYLE_HAT,STYLE_HOT,STYLE_DOUBLE,STYLE_COUNT};
typedef struct { float x,y,angle,lift; int count; LevelPoint point[LEVEL_POINTS]; } FlipperDef;
typedef struct { int ready; float bucket_x,bucket_radius,bucket_period,bucket_phase,bucket_half;
    float fever_x[5]; int fever_score[5]; FlipperDef flipper[2]; } BoardDevices;
typedef struct { float x,y,r; int color,hit,alive; float half,angle,arc_radius,arc_sweep;
    float pivot_x,pivot_y,initial_x,initial_y,initial_angle,period;
    int rotating;
    float motion_phase,initial_phase,motion_radius,motion_height;
    int kind,mover,collidable,visible,count,dest,source_id,top,base_color;
    LevelPoint points[LEVEL_POINTS];
    char image[32];
    float portal_w,portal_h,portal_vx,portal_vy,portal_delay;
    float motion_x0,motion_y0,motion_angle0,move_vx,move_vy,move_omega;
    float toggle_at,toggle_offset,toggle_cooldown,bound;
    int move_toggle,toggle_stopped,flipper_rule,flipper_hidden;
} Peg;
typedef struct {
    Peg peg[MAX_PEGS];
    int n,orange,balls,score,shot_score,flying,outcome,guide,guide_next;
    float x,y,vx,vy,angle,bucket,clock,elapsed;
    ExtraBall extra[2];
    int master,primary_active,caught,bonus,pyramid,power_hits;
    int obstacles,mover_count,shot_base,shot_hits,spooky,fireball,blast,flower;
    int start_balls,start_orange,clear_all,remaining;
    int duel,duel_bucket,shot_orange_start;
    int style_points,style_last,catch_streak,fever_landings;
    unsigned style_mask;
    float style_time,rim_time;
    int rim_hit,pyramid_hit,hot_hit,flip_pending,flip_hits,fever_after,ball_slot;
    StyleContact contact[3];
    float extra_portal[2];
    float bucket_vx;
    int flippers,flip_down,zen,fire_next,fire_cap,triple,hat,spin_result,last_power;
    float flip_lift,spin_timer,zen_shift;
    unsigned rng;
    float portal_cooldown;
    /* Per-ball stuck detection (primary, extra 0, extra 1): the box the ball
     * has stayed inside and for how long, the lowest point reached and the
     * time since, and a short window where unlit obstacles are passable. */
    float stuck_box[3][4],stuck_t[3],low_y[3],low_t[3],ghost_t[3];
    LevelMover movers[LEVEL_MOVERS];
    BoardDevices devices;
} Game;
/* Incremental search; callers keep the source board frozen until done. */
typedef struct { Game trial; unsigned seed; int mode,count,index,ticks,limit,value; float best,angle; } AimSearch;
void aim_search_begin(AimSearch *s,const Game *g,int mode,unsigned seed);
int aim_search_step(AimSearch *s,const Game *g,int budget);
void game_fire_chosen(Game *g,float angle);
void pyramid_edge(float bucket,int side,float *x1,float *y1,float *x2,float *y2);
void level_motion(Game *g,float time);
int decode_devices(BoardDevices *out,const uint8_t *data,unsigned len);
int game_fever_bonus(const Game *g,float x);
void flipper_vertex(const Game *g,int side,int vertex,float *x,float *y);
void peg_path(const Peg *p,float t,float *x,float *y);
int prepare_adventure(Game *g,int master,unsigned seed);
int prepare_targets(Game *g,int master,unsigned seed,int orange_target,int balls);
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
/* Black-backed light effects only; black leaves the framebuffer unchanged. */
void game_effect_cell(const uint32_t *sheet,int sw,int sh,int sx,int sy,int w,int h,
                      float cx,float cy,float scale,float angle);
int game_goal_left(const Game *g);
const char *game_style_name(const Game *g);
int game_multiplier(const Game *g);
#endif

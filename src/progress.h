/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PEGO_PROGRESS_H
#define PEGO_PROGRESS_H
#include "pego.h"
#define STAGE_COUNT 55 /* all original adventure layouts */
typedef struct { int best,attempts,clears,perfect; } LevelRecord;
typedef struct { LevelRecord level[STAGE_COUNT]; } Records;
void records_load(Records *r,const char *path);
int records_save(const Records *r,const char *path,const char *temp);
void record_attempt(Records *r,int stage);
void record_clear(Records *r,int stage,int score,int perfect);
/* Versioned shot-boundary snapshot. Geometry is always rebuilt from the IPG. */
typedef struct {
    int color,alive,stopped;
    float at,offset,cooldown;
} SavedPeg;
typedef struct {
    uint32_t layout,rng;
    int stage,master,n,balls,score,guide,pyramid,flippers,zen,fire_next,triple,hat,catch_streak;
    float clock,angle;
    SavedPeg peg[MAX_PEGS];
} Checkpoint;
uint32_t checkpoint_hash(const void *data,unsigned len);
int checkpoint_capture(Checkpoint *c,const Game *g,int stage,uint32_t layout);
int checkpoint_restore(const Checkpoint *c,Game *g,int stage,uint32_t layout);
int checkpoint_load(Checkpoint *c,const char *path);
int checkpoint_save(const Checkpoint *c,const char *path,const char *temp);
int progress_load(const char *path);
int progress_save(const char *path,const char *temp,int unlocked);
#endif

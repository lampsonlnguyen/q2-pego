/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PEGO_DUEL_H
#define PEGO_DUEL_H
#include "pego.h"
typedef struct {
    int master,balls,score,guide,pyramid,flippers,zen,fire_next,triple,hat,catch_streak;
} DuelPlayer;
typedef struct {
    DuelPlayer player[2];
    int active,finished,winner,reserve_green,difficulty,local;
    unsigned seed;
} Duel;
void duel_init(Duel *d,Game *g,int first,int second,int difficulty,int local,unsigned seed);
int duel_after_shot(Duel *d,Game *g);
float duel_ai_angle(const Game *g,int difficulty,unsigned seed);
int duel_series_result(int step,int count,int cumulative,int player_total,int cpu_total,int player_score,int cpu_score);
#endif

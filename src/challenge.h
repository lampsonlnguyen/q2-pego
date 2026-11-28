/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PEGO_CHALLENGE_H
#define PEGO_CHALLENGE_H
#include "catalog.h"
#define CHALLENGE_MAX 75
#define CHALLENGE_IDS 84
#define CHALLENGE_PAGES 15
#define CHALLENGE_STEPS 10
typedef struct {
    char title[48],desc[192],small[64];
    int id,page,count,level[CHALLENGE_STEPS],orange,balls,score,clear,score_reset;
    int opponents,difficulties,difficulty[CHALLENGE_STEPS];
    char opponent[CHALLENGE_STEPS][32];
} Challenge;
typedef struct {
    char title[48],desc[192],small[64];
} ChallengePage;
typedef struct {
    Challenge entry[CHALLENGE_MAX];
    ChallengePage page[CHALLENGE_PAGES];
    int count,pages;
} Challenges;
int challenge_parse(Challenges *out,const Catalog *cat,const uint8_t *data,unsigned len);
int challenge_supported(const Challenge *c);
int challenge_master(const char *name);
int challenge_available_for(const Challenge *c,int unlocked);
int challenge_plan(const Challenge *c,int unlocked,int picked,unsigned seed,int *levels);
/* -1 failure, 1 next board, 2 challenge completed. */
int challenge_result(const Challenge *c,int step,int total,int board_score,int board_outcome);
void challenge_load(char *done,const char *path);
int challenge_save(const char *done,const char *path,const char *tmp);
#endif

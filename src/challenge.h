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
void challenge_load(char *done,const char *path);
int challenge_save(const char *done,const char *path,const char *tmp);
#endif

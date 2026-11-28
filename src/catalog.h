/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PEGO_CATALOG_H
#define PEGO_CATALOG_H
#include <stdint.h>
#define CATALOG_MAX 55
typedef struct { char stem[32],title[64],tip_title[48],tip[320]; int chapter; } StageEntry;
typedef struct { StageEntry level[CATALOG_MAX]; int count,chapters; } Catalog;
int catalog_parse(Catalog *out,const uint8_t *data,unsigned len);
#endif

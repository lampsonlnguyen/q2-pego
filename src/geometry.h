/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PEGO_GEOMETRY_H
#define PEGO_GEOMETRY_H
#include <stdint.h>
typedef struct { float x,y,thickness,length,sweep,radius,degrees; int color; } BrickGeometry;
int brick_geometry(BrickGeometry *g,const uint8_t *p,unsigned size);
#endif

/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PEGO_LEVEL_DATA_H
#define PEGO_LEVEL_DATA_H
#include <stdint.h>
#define LEVEL_OBJECTS 160
#define LEVEL_MOVERS 160
#define LEVEL_POINTS 16
typedef struct { float x,y; } LevelPoint;
typedef struct {
    int id,mode,period,radius,radius2,offset,pause1,pause2,phase1,phase2,parent;
    unsigned flags;
    float phase,path_angle,post_delay,max_angle,current_angle,rotation;
    LevelPoint anchor,parent_last,current;
} LevelMover;
typedef struct {
    int id,kind,top,peg,pegflags,mover,shape,curvepoints,dest,w,h,out_delay,subid,flipper,portal_score;
    unsigned flags,shape_flags,poly_flags,poly_flags_b,indices;
    int count;
    char image[32],logic[32],name[32];
    float radius,sweep,thickness,rotation,poly_rotation,left_angle,right_angle,right_angle2,pivot_x,pivot_y,rolly,bouncy;
    LevelPoint pos,points[LEVEL_POINTS],velocity;
    int has_pos;
} LevelObject;
typedef struct { unsigned version; int declared,objects,movers,refs,next_id; LevelObject object[LEVEL_OBJECTS]; LevelMover mover[LEVEL_MOVERS]; } LevelData;
int level_decode(LevelData *out,const uint8_t *data,unsigned len);
int level_mover_index(const LevelData *l,int id);
int level_object_index(const LevelData *l,int id);
#endif

/* SPDX-License-Identifier: GPL-3.0-only */
/* Q2 Pod raw wheel: 200 units/revolution, positive travels backward.
 * Reference: DiamondBond/q2-pod playback.c and navigation.c, 6ce8575. */
#ifndef PEGO_WHEEL_H
#define PEGO_WHEEL_H
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
typedef struct { int carry,dir,context,units,spin; uint32_t last; } Wheel;
static inline int wheel_config(FILE *file){
    char line[256];int section=0,pct=50;
    if(!file)return pct;
    while(fgets(line,sizeof line,file)){
        char *p=line;while(*p==' '||*p=='\t')p++;
        char *endline=p;
        while(*endline && *endline!='\r' && *endline!='\n')endline++;
        *endline=0;
        if(*p=='['){section=!strcmp(p,"[Q2POD]");continue;}
        if(section && !strncmp(p,"WHEELSENSITIVITY=",17)){
            char *v=p+17,*end;long n=strtol(v,&end,10);
            char canonical[16];snprintf(canonical,sizeof canonical,"%ld",n);
            pct=n>=10 && n<=200 && n%10==0 && !*end && !strcmp(v,canonical)?(int)n:50;
        }
    }
    return pct;
}
static inline int wheel_units_for(int pct){return (28*16*50+pct/2)/pct;}
static inline void wheel_reset(Wheel *w){w->carry=w->dir=w->spin=0;w->last=0;}
/* Raw datagrams contain travel, not native ticks. Preserve fractional
 * travel, discard carry on reversal and reset across menu transitions.
 * No lift event is exposed by this protocol; 500ms idle approximates lift.
 * Long lists use the native 300/200ms ramp and 140ms tick-run window. */
static inline int wheel_rows(Wheel *w,int raw,int pct,int context,int count,uint32_t now){
    if(!raw)return 0;
    if(raw>200)raw=200;
    if(raw<-200)raw=-200;
    int units=wheel_units_for(pct),dir=raw>0?1:-1;
    if(w->context!=context || (w->dir && w->dir!=dir) || (w->last && now-w->last>500))wheel_reset(w);
    w->context=context;
    if(w->units && w->units!=units)w->carry=w->carry*units/w->units;
    w->units=units;w->dir=dir;w->carry+=raw*16;
    int rows=0;
    while(w->carry>=units || w->carry<=-units){
        w->carry-=dir*units;
        uint32_t gap=now-w->last;
        if(count<=16 || !w->spin || gap>140)w->spin=1;
        else {w->spin+=(int)gap;if(w->spin>1501)w->spin=1501;}
        w->last=now;
        int speed=count<=16 || w->spin<=300?1:2+(w->spin-301)/200;
        rows-=dir*speed;
    }
    return rows;
}
static inline float wheel_aim(int raw,int pct){
    if(raw>200)raw=200;
    if(raw<-200)raw=-200;
    return -raw*.013f*pct/50.0f;
}
#endif

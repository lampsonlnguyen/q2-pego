/* SPDX-License-Identifier: GPL-3.0-only */
#include "geometry.h"
#include <string.h>
static float rf(const uint8_t *p) {
    uint32_t v=(uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
    float f;memcpy(&f,&v,4);return f;
}
/* Static brick shape footer distinguishes straight (01 02) and curved
 * (03 04 / 05 06). The high tag bit indicates explicit thickness.
 * Optional leading metadata is preserved in the IPG, not interpreted here. */
int brick_geometry(BrickGeometry *g,const uint8_t *p,unsigned size) {
    if(!g || !p || size<38 || size>80 || p[4]!=6 ||
       (p[8]!=0xe4 && p[8]!=0xa4 && p[8]!=0x64 && p[8]!=0x84) || (p[9]&~24u) || p[10]) return 0;
    unsigned start=12+4*((p[9]&8)!=0)+4*((p[9]&16)!=0);
    for(unsigned shift=0;shift<2;shift++) {
        unsigned ci=start-shift;
        if(p[ci]<1 || p[ci]>4) continue;
        for(unsigned k=ci+2;k<ci+8 && k+10<size;k++) {
            if(p[k]!=0x10) continue;
            for(int off=2;off>=1;off--) {
                if(off==2 && p[k+1]!=8) continue;
                unsigned t=k+(unsigned)off+8,L=size-t;
                if(L<15) continue;
                unsigned tag=p[t],low=tag&15u;
                const uint8_t *end=p+size-4;
                BrickGeometry a={0};a.color=p[ci];
                a.x=rf(p+k+off);a.y=rf(p+k+off+4);a.degrees=rf(p+size-8);
                if(!(a.x>=0 && a.x<=650 && a.y>=0 && a.y<=540 && a.degrees>=-720 && a.degrees<=720)) continue;
                if(end[0]==1 && end[1]==2 && !end[2] && (end[3]==3 || end[3]==5)) {
                    if(low<4 || low>7 || !(L==15 || L==19 || L==23 || L==31) || ((tag&128) && L<19)) continue;
                    a.thickness=tag&128?rf(p+size-16):20.0f;a.length=rf(p+size-12);
                    if(!(a.length>=8 && a.length<=200)) continue;
                } else if(!end[2] && ((end[0]==3 && end[1]==4 && end[3]==7) || (end[0]==5 && end[1]==6 && end[3]==11))) {
                    if(!((low<=3)||(low>=9 && low<=11)) || !(L==18 || L==19 || L==22 || L==23 || L==30 || L==34)) continue;
                    a.thickness=tag&128?rf(p+size-16):20.0f;
                    a.sweep=rf(p+size-((tag&128)?20:16));a.radius=rf(p+size-12);
                    if(!(a.sweep>=1 && a.sweep<=90 && a.radius>=10 && a.radius<=1000)) continue;
                } else continue;
                if(!(a.thickness>=5 && a.thickness<=40)) continue;
                *g=a;return 1;
            }
        }
    }
    return 0;
}

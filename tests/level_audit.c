/* SPDX-License-Identifier: GPL-3.0-only */
/* Full private archive audit; never copies assets into CI or source. */
#include "pego.h"
#include "catalog.h"
#include "progress.h"
#include <stdio.h>
#include <stdlib.h>
void logf_(const char *fmt,...) {(void)fmt;}
int main(int argc,char **argv) {
    if(argc!=2) {fprintf(stderr,"usage: level-audit IPG\n");return 2;}
    Zip *z=zip_open(argv[1]);if(!z) return 2;
    Catalog cat;unsigned n=0;uint8_t *p=zip_read(z,"stages_en.cfg",&n);
    int ok=catalog_parse(&cat,p,n);free(p);
    if(!ok || cat.count!=CATALOG_MAX) {zip_close(z);return 2;}
    BoardDevices dev;
    n=0;p=zip_read(z,"_base.lev",&n);ok=decode_devices(&dev,p,n);free(p);
    if(!ok){zip_close(z);return 2;}
    static Game g;static uint32_t bg[278*233];int parsed=0,enabled=0,failed=0,shots=0;
    for(int i=0;i<cat.count;i++) {
        char path[48];
        snprintf(path,sizeof path,"%s.lev",cat.level[i].stem);
        n=0;p=zip_read(z,path,&n);int geometry=parse_level(&g,p,n);free(p);
        snprintf(path,sizeof path,"%s.tex",cat.level[i].stem);
        n=0;p=zip_read(z,path,&n);int background=decode_bg(bg,p,n);free(p);
        g.devices=dev;
        int setup=geometry && prepare_adventure(&g,cat.level[i].chapter<10?cat.level[i].chapter:i%10,(unsigned)i+1);
        if(setup && background) parsed++;
        if(i<STAGE_COUNT) {
            if(setup && background) enabled++;else failed++;
        }
        printf("%02d %-24s %-12s %s\n",i+1,cat.level[i].stem,
               !geometry?"GEOMETRY":!background?"BACKGROUND":!setup?"SETUP":"LOAD OK",
               i<STAGE_COUNT?"enabled":"not enabled");
        if(setup && background) {
            /* Twelve varied aim angles, checking termination, finite ball
             * state and consistency of the remaining authored targets. */
            for(int s=0;s<12 && !g.outcome;s++) {
                g.angle=-1.2f+.21f*s;
                game_fire(&g);
                if(!g.flying){failed++;break;}
                shots++;
                for(int t=0;t<2400 && g.flying;t++) {
                    game_tick(&g,1.0f/120);
                    if(!(g.x>=-10000 && g.x<=10000 && g.y>=-10000 && g.y<=10000 &&
                         g.vx>=-10000 && g.vx<=10000 && g.vy>=-10000 && g.vy<=10000)) {
                        fprintf(stderr,"invalid ball state on %s\n",path);failed++;break;
                    }
                }
                if(g.flying) {fprintf(stderr,"shot timeout on %s\n",path);failed++;break;}
                int left=0;for(int j=0;j<g.n;j++)left+=g.peg[j].alive && g.peg[j].color==2;
                if(left!=g.orange) {fprintf(stderr,"orange count mismatch on %s\n",path);failed++;break;}
            }
        }
    }
    printf("%d/%d load; %d/%d enabled boards load; %d shots; %d failures\n",
           parsed,cat.count,enabled,STAGE_COUNT,shots,failed);
    zip_close(z);return failed?1:0;
}

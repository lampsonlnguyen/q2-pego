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
    static Game g;static uint32_t bg[278*233];int parsed=0,enabled=0,failed=0;
    for(int i=0;i<cat.count;i++) {
        char path[48];
        snprintf(path,sizeof path,"%s.lev",cat.level[i].stem);
        n=0;p=zip_read(z,path,&n);int geometry=parse_level(&g,p,n);free(p);
        snprintf(path,sizeof path,"%s.tex",cat.level[i].stem);
        n=0;p=zip_read(z,path,&n);int background=decode_bg(bg,p,n);free(p);
        int setup=geometry && prepare_adventure(&g,cat.level[i].chapter,(unsigned)i+1);
        if(setup && background) parsed++;
        if(i<STAGE_COUNT) {
            if(setup && background) enabled++;else failed++;
        }
        printf("%02d %-24s %-12s %s\n",i+1,cat.level[i].stem,
               !geometry?"GEOMETRY":!background?"BACKGROUND":!setup?"SETUP":"LOAD OK",
               i<STAGE_COUNT?"enabled":"not enabled");
        if(setup && background) {
            game_fire(&g);
            for(int t=0;t<2400 && g.flying;t++)game_tick(&g,1.0f/120);
            if(g.flying) {fprintf(stderr,"shot timeout on %s\n",path);failed++;}
        }
    }
    printf("%d/%d load; %d/%d enabled boards load; %d failures\n",
           parsed,cat.count,enabled,STAGE_COUNT,failed);
    zip_close(z);return failed?1:0;
}

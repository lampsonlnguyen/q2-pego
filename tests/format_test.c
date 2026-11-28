/* SPDX-License-Identifier: GPL-3.0-only */
#include "ps.h"
#include "catalog.h"
#include "level_data.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void logf_(const char *fmt,...) {(void)fmt;}
static void putf(uint8_t *p,float x) {uint32_t n;memcpy(&n,&x,4);for(int i=0;i<4;i++)p[i]=(uint8_t)(n>>(8*i));}
int main(int argc,char **argv) {
    static LevelData l;
    uint8_t data[54]={0};
    data[18]=66;data[23]=1;
    uint8_t *p=data+27;p[0]=1;p[4]=5;p[8]=0xe4;p[12]=4;p[13]=2;p[14]=0x13;
    putf(p+15,100);putf(p+19,200);putf(p+23,10);
    assert(level_decode(&l,data,sizeof data));
    assert(l.objects==1 && l.object[0].peg==4 && l.object[0].radius==10);
    for(unsigned i=0;i<sizeof data;i++)assert(!level_decode(&l,data,i));
    data[18]=0;assert(!level_decode(&l,data,sizeof data));
    if(argc>1) {
        Zip *z=zip_open(argv[1]);assert(z);
        Catalog cat;unsigned n=0;uint8_t *q=zip_read(z,"stages_en.cfg",&n);
        assert(catalog_parse(&cat,q,n));free(q);assert(cat.count==55);
        int objects=0,movers=0;
        for(int i=0;i<cat.count;i++) {
            char name[48];snprintf(name,sizeof name,"%s.lev",cat.level[i].stem);
            n=0;q=zip_read(z,name,&n);
            assert(level_decode(&l,q,n));free(q);objects+=l.objects;movers+=l.movers;
            printf("%02d %s: version %u, %d objects, %d movers\n",i+1,name,l.version,l.objects,l.movers);
        }
        assert(objects==5893 && movers==848);zip_close(z);
    }
    puts("Level format tests passed");return 0;
}

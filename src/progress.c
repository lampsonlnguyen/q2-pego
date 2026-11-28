/* SPDX-License-Identifier: GPL-3.0-only */
#include "progress.h"
#include <stdio.h>
#include <unistd.h>
int progress_load(const char *path) {
    FILE *f=fopen(path,"r");
    int n=0;
    if(f) {if(fscanf(f,"PEGO1 %d",&n)!=1 || n<0 || n>=STAGE_COUNT) n=0;fclose(f);}
    return n;
}
int progress_save(const char *path,const char *temp,int unlocked) {
    if(unlocked<0 || unlocked>=STAGE_COUNT) return 0;
    FILE *f=fopen(temp,"w");
    if(!f) return 0;
    int ok=fprintf(f,"PEGO1 %d\n",unlocked)>0;
    if(fclose(f)!=0) ok=0;
    if(ok && rename(temp,path)==0) return 1;
    unlink(temp);return 0;
}

/* SPDX-License-Identifier: GPL-3.0-only */
#include "challenge.h"
#include "save_file.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int space(char c){return c==' ' || c=='\t' || c=='\r' || c=='\n';}
static char *trim(char *s){while(space(*s))s++;unsigned n=(unsigned)strlen(s);while(n && space(s[n-1]))s[--n]=0;return s;}
static char lower(char c){return c>='A' && c<='Z'?c+('a'-'A'):c;}
static int same(const char *a,const char *b){while(*a && *b && lower(*a)==lower(*b)){a++;b++;}return !*a && !*b;}
static int copy_text(char *out,unsigned cap,char *s){
    s=trim(s);unsigned n=0;int quoted=*s=='"';if(quoted)s++;
    while(*s && (!quoted || *s!='"')){
        char c=*s++;if(quoted && c=='\\' && *s){c=*s++;if(c=='n')c='\n';}
        if(n+1>=cap)return 0;
        out[n++]=c;
    }
    if(quoted && (*s!='"' || *trim(s+1)))return 0;
    out[n]=0;return n>0;
}
static int num(char *s,int limit,int *out){
    s=trim(s);int n=0;if(!*s)return 0;
    while(*s>='0' && *s<='9'){
        int digit=*s++-'0';if(n>(limit-digit)/10)return 0;n=n*10+digit;
    }
    if(*trim(s) || n>limit)return 0;
    *out=n;return 1;
}
static int boolean(char *s,int *v){if(same(s,"true")){*v=1;return 1;}if(same(s,"false")){*v=0;return 1;}return 0;}
static int level_id(const Catalog *cat,char *s){
    if(same(s,"Rand"))return -1;
    if(same(s,"Rand2"))return -2;
    if(same(s,"pick"))return -3;
    for(int i=0;i<cat->count;i++)if(same(s,cat->level[i].stem))return i;
    return -4;
}
static int list(Challenge *c,const Catalog *cat,char *s,int type){
    int n=0;
    while(s && *s){
        char *end=strchr(s,',');if(end)*end=0;s=trim(s);
        if(n>=CHALLENGE_STEPS || !*s)return 0;
        if(type==0){int id=level_id(cat,s);if(id==-4)return 0;c->level[n]=id;}
        else if(type==1){if(!copy_text(c->opponent[n],sizeof c->opponent[n],s))return 0;}
        else if(!num(s,2,&c->difficulty[n]))return 0;
        n++;s=end?end+1:0;if(s && !*trim(s))return 0;
    }
    if(type==0)c->count=n;else if(type==1)c->opponents=n;else c->difficulties=n;
    return n>0;
}
int challenge_master(const char *name){
    static const char *names[]={"Bjorn","Jimmy Lightning","Kat Tut","Splork","Claude","Renfield","Tula","Warren","Cinderbottom","Master Hu"};
    if(same(name,"Rand"))return -1;
    for(int i=0;i<10;i++)if(same(name,names[i]))return i;
    return -2;
}
int challenge_supported(const Challenge *c){
    if(c->count<1 || c->count>CHALLENGE_STEPS || c->orange<25 ||
       c->orange>55 || c->balls<1 || c->balls>12)return 0;
    if(c->opponents && (c->opponents!=c->count || c->difficulties!=c->count))return 0;
    for(int i=0;i<c->count;i++){
        if(c->level[i]<-3 || c->level[i]>=CATALOG_MAX)return 0;
        if(c->opponents && (challenge_master(c->opponent[i])<-1 || c->difficulty[i]<0 || c->difficulty[i]>2))return 0;
    }
    return 1;
}
int challenge_available_for(const Challenge *c,int unlocked){
    if(!challenge_supported(c) || unlocked<0)return 0;
    for(int i=0;i<c->count;i++)if(c->level[i]>unlocked)return 0;
    return 1;
}
int challenge_plan(const Challenge *c,int unlocked,int picked,unsigned seed,int *levels){
    if(!levels || !challenge_available_for(c,unlocked))return 0;
    int max=unlocked<CATALOG_MAX?unlocked:CATALOG_MAX-1;
    for(int i=0;i<c->count;i++){
        int v=c->level[i];
        if(v==-3){if(picked<0 || picked>max)return 0;v=picked;}
        else if(v<0){
            int pool[CATALOG_MAX],n=0;
            for(int j=0;j<=max;j++){
                int used=0;for(int k=0;k<i;k++)if(levels[k]==j)used=1;
                if(!used)pool[n++]=j;
            }
            seed=seed*1664525u+1013904223u;
            v=n?pool[(seed>>16)%(unsigned)n]:(int)((seed>>16)%(unsigned)(max+1));
        }
        levels[i]=v;
    }
    return 1;
}
int challenge_result(const Challenge *c,int step,int total,int board_score,int board_outcome){
    if(step<0 || step>=c->count || !board_outcome || total<0 || board_score<0)return -1;
    /* Score cups require total points rather than clearing every board.
     * All-clear and sequential win challenges require a win on each board. */
    if((!c->score || c->clear) && board_outcome<0)return -1;
    if(step+1<c->count)return 1;
    if(c->score && (long long)total+board_score<c->score)return -1;
    return 2;
}
int challenge_parse(Challenges *out,const Catalog *cat,const uint8_t *data,unsigned len){
    memset(out,0,sizeof *out);if(!cat || !data || !len || len>65536)return 0;
    char line[512];unsigned used=0;int depth=0,pending=0;Challenge *c=0;ChallengePage *p=0;
    unsigned char ids[CHALLENGE_IDS]={0};
    for(unsigned i=0;i<=len;i++){
        char ch=i<len?(char)data[i]:'\n';
        if(ch!='\n'){if(!ch || used>=sizeof line-1)return 0;line[used++]=ch;continue;}
        line[used]=0;used=0;char *s=trim(line);
        if(!*s || !strncmp(s,"//",2))continue;
        if(!strncmp(s,"Page ",5)){
            if(depth || pending || out->pages>=CHALLENGE_PAGES)return 0;
            p=&out->page[out->pages++];if(!copy_text(p->title,sizeof p->title,s+5))return 0;
            pending=1;continue;
        }
        if(!strncmp(s,"Trophy ",7)){
            if(depth!=1 || pending || out->count>=CHALLENGE_MAX)return 0;
            c=&out->entry[out->count++];c->id=-1;c->page=out->pages-1;
            c->orange=25;c->balls=12;c->score_reset=1;
            if(!copy_text(c->title,sizeof c->title,s+7))return 0;
            pending=2;continue;
        }
        if(!strcmp(s,"{")){if(pending!=depth+1)return 0;depth++;pending=0;continue;}
        if(!strcmp(s,"}")){
            if(!depth || pending)return 0;
            if(depth==2){
                if(!c || c->id<0 || c->id>=CHALLENGE_IDS || ids[c->id] || !c->count ||
                   (c->opponents && (c->opponents!=c->count || c->difficulties!=c->count)))return 0;
                ids[c->id]=1;c=0;
            }else p=0;
            depth--;continue;
        }
        if(pending || !depth || !p)return 0;
        char *v=strchr(s,':');if(!v)return 0;*v++=0;s=trim(s);v=trim(v);
        if(!strcmp(s,"Desc")){
            if(depth==2){if(!copy_text(c->desc,sizeof c->desc,v))return 0;}
            else if(!copy_text(p->desc,sizeof p->desc,v))return 0;
        }else if(!strcmp(s,"SmallDesc")){
            if(depth==2){if(!copy_text(c->small,sizeof c->small,v))return 0;}
            else if(!copy_text(p->small,sizeof p->small,v))return 0;
        }else if(depth!=2 || !c)return 0;
        else if(!strcmp(s,"Id")){if(c->id>=0 || !num(v,CHALLENGE_IDS-1,&c->id))return 0;}
        else if(!strcmp(s,"Levels")){if(c->count || !list(c,cat,v,0))return 0;}
        else if(!strcmp(s,"NumOrange")){if(!num(v,160,&c->orange))return 0;}
        else if(!strcmp(s,"Balls")){if(!num(v,99,&c->balls))return 0;}
        else if(!strcmp(s,"ScoreReq")){if(!num(v,2000000000,&c->score))return 0;}
        else if(!strcmp(s,"ClearLevel")){if(!boolean(v,&c->clear))return 0;}
        else if(!strcmp(s,"ScoreReset")){if(!boolean(v,&c->score_reset))return 0;}
        else if(!strcmp(s,"Opponents")){if(c->opponents || !list(c,cat,v,1))return 0;}
        else if(!strcmp(s,"OpponentDifficulty")){if(c->difficulties || !list(c,cat,v,2))return 0;}
        else return 0;
    }
    return !pending && !depth && out->count>0;
}
void challenge_load(char *done,const char *path){
    memset(done,'0',CHALLENGE_IDS);done[CHALLENGE_IDS]=0;
    FILE *f=fopen(path,"r");if(!f)return;
    char buf[CHALLENGE_IDS+1];
    int ok=fscanf(f,"PEGOCH1 %84s",buf)==1;fclose(f);
    if(!ok || strlen(buf)!=CHALLENGE_IDS)return;
    for(int i=0;i<CHALLENGE_IDS;i++)if(buf[i]!='0' && buf[i]!='1')return;
    memcpy(done,buf,CHALLENGE_IDS);
}
int challenge_save(const char *done,const char *path,const char *tmp){
    FILE *f=fopen(tmp,"w");if(!f)return 0;
    int ok=fprintf(f,"PEGOCH1 %s\n",done)>0;
    ok=save_file_close(f,ok);
    if(ok && rename(tmp,path)==0)return 1;
    unlink(tmp);return 0;
}

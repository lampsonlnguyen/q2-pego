/* SPDX-License-Identifier: GPL-3.0-only */
#include "progress.h"
#include "save_file.h"
#include <stdio.h>
#include <unistd.h>
int progress_load(const char *path) {
    FILE *f=fopen(path,"r");
    int n=0;
    if(f) {if(fscanf(f,"PEGO1 %d",&n)!=1 || n<0 || n>STAGE_COUNT) n=0;fclose(f);}
    return n;
}
int progress_save(const char *path,const char *temp,int unlocked) {
    if(unlocked<0 || unlocked>STAGE_COUNT) return 0;
    FILE *f=fopen(temp,"w");
    if(!f) return 0;
    int ok=fprintf(f,"PEGO1 %d\n",unlocked)>0;
    ok=save_file_close(f,ok);
    if(ok && rename(temp,path)==0) return 1;
    unlink(temp);return 0;
}

#include <string.h>

static int replace_file(FILE *f,int ok,const char *path,const char *temp){
    ok=save_file_close(f,ok);
    if(ok && rename(temp,path)==0)return 1;
    unlink(temp);return 0;
}
void records_load(Records *r,const char *path){
    memset(r,0,sizeof *r);
    FILE *f=fopen(path,"r");if(!f)return;
    Records candidate={0};int count=0;
    int ok=fscanf(f,"PEGOLEVEL1 %d",&count)==1 && count==STAGE_COUNT;
    for(int i=0;i<STAGE_COUNT && ok;i++){
        int id;LevelRecord *v=&candidate.level[i];
        ok=fscanf(f,"%d %d %d %d %d",&id,&v->best,&v->attempts,&v->clears,&v->perfect)==5 &&
           id==i && v->best>=0 && v->attempts>=0 && v->attempts<=100000000 &&
           v->clears>=0 && v->clears<=v->attempts && v->perfect>=0 && v->perfect<=v->clears;
    }
    fclose(f);if(ok)*r=candidate;
}
int records_save(const Records *r,const char *path,const char *temp){
    FILE *f=fopen(temp,"w");if(!f)return 0;
    int ok=fprintf(f,"PEGOLEVEL1 %d\n",STAGE_COUNT)>0;
    for(int i=0;i<STAGE_COUNT && ok;i++){
        const LevelRecord *v=&r->level[i];
        ok=fprintf(f,"%d %d %d %d %d\n",i,v->best,v->attempts,v->clears,v->perfect)>0;
    }
    return replace_file(f,ok,path,temp);
}
void record_attempt(Records *r,int stage){
    if(stage>=0 && stage<STAGE_COUNT && r->level[stage].attempts<100000000)r->level[stage].attempts++;
}
void record_clear(Records *r,int stage,int score,int perfect){
    if(stage<0 || stage>=STAGE_COUNT || score<0)return;
    LevelRecord *v=&r->level[stage];
    if(v->clears<v->attempts){v->clears++;if(perfect)v->perfect++;}
    if(score>v->best)v->best=score;
}
uint32_t checkpoint_hash(const void *data,unsigned len){
    const uint8_t *p=data;uint32_t h=2166136261u;
    for(unsigned i=0;i<len;i++)h=(h^p[i])*16777619u;
    return h;
}
static int bounded(float v,float lo,float hi){return v>=lo && v<=hi;}
static int valid_checkpoint(const Checkpoint *c){
    if(c->stage<0 || c->stage>=STAGE_COUNT || c->master<0 || c->master>=10 ||
       c->n<1 || c->n>MAX_PEGS || c->balls<1 || c->balls>512 ||
       c->score<0 || c->score>1000000000 || !bounded(c->clock,0,1000) ||
       !bounded(c->angle,-1.36f,1.36f))return 0;
    const int power[]={c->guide,c->pyramid,c->flippers,c->zen,c->fire_next,c->triple,c->hat,c->catch_streak};
    for(unsigned i=0;i<sizeof power/sizeof power[0];i++)if(power[i]<0 || power[i]>512)return 0;
    int orange=0;
    for(int i=0;i<c->n;i++){
        const SavedPeg *p=&c->peg[i];
        if(p->color<0 || p->color>4 || (p->alive!=0 && p->alive!=1) ||
           (p->stopped!=0 && p->stopped!=1) || !bounded(p->at,-100000,100000) ||
           !bounded(p->offset,-100000,100000) || !bounded(p->cooldown,-1,2))return 0;
        orange+=p->alive && p->color==2;
    }
    return orange>0;
}
int checkpoint_capture(Checkpoint *c,const Game *g,int stage,uint32_t layout){
    if(g->flying || g->outcome || g->duel || g->clear_all || g->n<1 || g->n>MAX_PEGS)return 0;
    memset(c,0,sizeof *c);c->layout=layout;c->rng=g->rng;c->stage=stage;c->master=g->master;
    c->n=g->n;c->balls=g->balls;c->score=g->score;c->clock=g->clock;c->angle=g->angle;
    c->guide=g->guide;c->pyramid=g->pyramid;c->flippers=g->flippers;c->zen=g->zen;
    c->fire_next=g->fire_next;c->triple=g->triple;c->hat=g->hat;c->catch_streak=g->catch_streak;
    for(int i=0;i<g->n;i++){
        const Peg *p=&g->peg[i];SavedPeg *v=&c->peg[i];
        v->color=p->color;v->alive=p->alive;v->stopped=p->toggle_stopped;
        v->at=p->toggle_at;v->offset=p->toggle_offset;v->cooldown=clampf(p->toggle_cooldown,0,2);
    }
    return valid_checkpoint(c);
}
int checkpoint_restore(const Checkpoint *c,Game *g,int stage,uint32_t layout){
    if(!valid_checkpoint(c) || c->stage!=stage || c->layout!=layout || c->n!=g->n ||
       c->master!=g->master || g->duel || g->clear_all)return 0;
    /* Validate against the original board before applying a single field. */
    for(int i=0;i<g->n;i++){
        const Peg *p=&g->peg[i];const SavedPeg *v=&c->peg[i];
        int color=p->base_color?p->base_color:p->color;
        if((color==1 || color==4)?(v->color!=1 && v->color!=4):v->color!=color)return 0;
        if(!color && !v->alive)return 0;
        if(!p->move_toggle && (v->stopped || v->at!=0 || v->offset!=0 || v->cooldown!=0))return 0;
    }
    g->rng=c->rng;g->balls=c->balls;g->score=c->score;g->clock=c->clock;g->angle=c->angle;
    g->guide=c->guide;g->pyramid=c->pyramid;g->flippers=c->flippers;g->zen=c->zen;
    g->fire_next=c->fire_next;g->triple=c->triple;g->hat=c->hat;g->catch_streak=c->catch_streak;
    g->orange=g->remaining=0;
    for(int i=0;i<g->n;i++){
        Peg *p=&g->peg[i];const SavedPeg *v=&c->peg[i];
        p->color=v->color;p->alive=v->alive;p->hit=0;p->toggle_stopped=v->stopped;
        p->toggle_at=v->at;p->toggle_offset=v->offset;p->toggle_cooldown=v->cooldown;
        g->orange+=p->alive && p->color==2;g->remaining+=p->alive && p->color!=0;
    }
    level_motion(g,g->clock);
    if(g->devices.ready)g->bucket=g->devices.bucket_x+g->devices.bucket_radius*fcos(TAU*(g->devices.bucket_phase+g->clock/g->devices.bucket_period));
    else g->bucket=187.5f+109.0f*fsin(g->clock*1.55f);
    if(g->pyramid)g->bucket=clampf(g->bucket,LEFT+49,RIGHT-49);
    return 1;
}
int checkpoint_save(const Checkpoint *c,const char *path,const char *temp){
    if(!valid_checkpoint(c))return 0;
    FILE *f=fopen(temp,"wb");if(!f)return 0;
    const uint32_t header[]={0x31475043u,(uint32_t)sizeof *c,checkpoint_hash(c,sizeof *c)};
    int ok=fwrite(header,sizeof header,1,f)==1 && fwrite(c,sizeof *c,1,f)==1;
    return replace_file(f,ok,path,temp);
}
int checkpoint_load(Checkpoint *c,const char *path){
    memset(c,0,sizeof *c);
    FILE *f=fopen(path,"rb");if(!f)return 0;
    uint32_t header[3];uint8_t extra;
    int ok=fread(header,sizeof header,1,f)==1 && header[0]==0x31475043u && header[1]==sizeof *c &&
           fread(c,sizeof *c,1,f)==1 && fread(&extra,1,1,f)==0 &&
           checkpoint_hash(c,sizeof *c)==header[2] && valid_checkpoint(c);
    fclose(f);if(!ok)memset(c,0,sizeof *c);return ok;
}

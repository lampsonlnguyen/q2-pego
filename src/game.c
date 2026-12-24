/* SPDX-License-Identifier: GPL-3.0-only */
#include "pego.h"
#include "audio.h"
#include "music.h"
#include "progress.h"
#include "save_file.h"
#include "catalog.h"
#include "challenge.h"
#include "duel.h"
#include "wheel.h"
#include "say.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
/* Draw at up to 60 fps, like Challenger Deep and the other card games;
 * the simulation runs separately at a fixed 120 Hz. */
#define FRAME_US 16667
static Game g;
static AimSearch aim_search;
static int search_kind; /* 1 CPU, 2 Zen */
static uint64_t search_us,draw_us,draw_max,sim_us,profile_start;
static unsigned profile_frames,profile_ticks,search_slices;
static uint64_t guide_at;
static float guide_angle;
static int guide_power,guide_count;
static LevelPoint guide_points[20];
#define BRICK_CACHE_PIXELS 1024
typedef struct { int valid,l,t,w,h; uint8_t uv[BRICK_CACHE_PIXELS]; } BrickCache;
static BrickCache brick_cache[MAX_PEGS];
static BoardDevices devices;
static uint32_t bg[278*233],backdrop[VIEW_W*VIEW_H],play_bg[VIEW_W*VIEW_H];
static int play_bg_ok; /* backdrop plus the static HUD, rebuilt per stage */
static int paused,best,stage,atlas_ok,chosen_master,completed;
static const char *master_name[]={"Bjorn","Jimmy Lightning","Kat Tut","Splork","Claude","Renfield","Tula","Warren","Cinderbottom","Master Hu"};
static const int power_cue[]={CUE_POWER,CUE_MULTI,CUE_PYRAMID,CUE_BLAST,CUE_FLIPPERS,CUE_SPOOKY,CUE_FLOWER,CUE_SPIN,CUE_FIRE,CUE_ZEN};
static uint32_t spin_art_full[256*512],claw_art[11*21],fire_art[256*64];
static int spin_full_ok,claw_ok,fire_ok,space_ok,ribbon_ok,badge_ok;
static uint32_t space_art[64*128],ribbon_art[152*182],badge_art[151*151];
static float hit_fx[MAX_PEGS],power_fx,fever_fx;
static uint8_t fx_seen[MAX_PEGS];
static int fx_power;
static void reset_fx(void){search_kind=0;guide_at=0;guide_count=0;memset(brick_cache,0,sizeof brick_cache);memset(hit_fx,0,sizeof hit_fx);memset(fx_seen,0,sizeof fx_seen);power_fx=fever_fx=0;fx_power=-1;}
static int tick_fx(float dt){
    int fresh=0;
    if(power_fx>0)power_fx-=dt;
    if(fever_fx>0)fever_fx-=dt;
    for(int i=0;i<g.n;i++){
        Peg *p=&g.peg[i];if(hit_fx[i]>0)hit_fx[i]-=dt;
        if(p->color && (p->hit || !p->alive) && !fx_seen[i]){fx_seen[i]=1;hit_fx[i]=.38f;fresh++;}
    }
    return fresh;
}
static uint32_t small_font[145*220],score_font[198*28],ui_art[512*128];
static int font_ok,score_ok,ui_ok;
static uint32_t atlas[256*512],fever[256*256];
static int fever_ok,bumper_ok,portraits_ok,pole_ok;
static uint32_t pole_art[129*9],fish_art[96*23],spin_art[102*8],treat_art[112*22];
static int fish_ok,spin_ok,treat_ok;
static uint32_t bumper[150*10],portraits[500*50];
static uint64_t won_at;
static Zip *archive;
static Audio audio;
static int sound_ok,unlocked,selection,selecting,music_enabled=1;
static Wheel menu_wheel;
static int wheel_pct=50;
static int wheel_delta(int raw,int count){return wheel_rows(&menu_wheel,raw,wheel_pct,selecting,count,(uint32_t)(now_us()/1000));}
static void begin_attempt(void);
static void start_music(void) {
    begin_attempt();
    char path[32];
    snprintf(path,sizeof path,"music/%02d.pcm",stage%12+1);
    if(music_enabled) logf_("Music: %s",snd_music_start(path)?path:"unavailable");
    else snd_music_stop();
}
static int effects_volume=75,music_volume=75,audio_pick;
static uint64_t cue_at[CUE_COUNT];
static void cue(int id) {
    if(!sound_ok || !effects_volume || id<0 || id>=CUE_COUNT || !audio.storage[id])return;
    uint64_t now=now_us();
    if(cue_at[id] && now-cue_at[id]<45000)return;
    cue_at[id]=now;snd_play(&audio.cue[id],effects_volume*255/100,0,0);
}
static void save_checkpoint(void);
static void launch_chosen(float angle){
    save_checkpoint();
    game_fire_chosen(&g,angle);guide_at=0;
    if(g.flying)cue(g.fireball?CUE_FIRE_SHOOT:CUE_SHOOT);
}
static void request_shot(void){
    if(g.zen>0){aim_search_begin(&aim_search,&g,-2,0);search_kind=2;}
    else launch_chosen(g.angle);
}
static void load_audio_settings(void){
    FILE *file=fopen("audio.txt","r");
    if(file){
        int m,s,on;
        if(fscanf(file,"PEGOA1 %d %d %d",&m,&s,&on)==3 && m>=0 && m<=100 && s>=0 && s<=100 && (on==0 || on==1)){
            music_volume=m;effects_volume=s;music_enabled=on;
        }
        fclose(file);
    }
    snd_music_volume(music_volume);
}
static void save_audio_settings(void){
    FILE *file=fopen("audio.tmp","w");if(!file)return;
    int ok=fprintf(file,"PEGOA1 %d %d %d\n",music_volume,effects_volume,music_enabled)>0;
    ok=save_file_close(file,ok);
    if(!ok || rename("audio.tmp","audio.txt")!=0)unlink("audio.tmp");
}
static Catalog catalog;
static Records records;
static Checkpoint checkpoint;
static uint32_t layout_hash;
static int checkpoint_ready,adventure_active,resuming;
static void save_checkpoint(void);
static Challenges challenges;
static char challenge_done[CHALLENGE_IDS+1];
static int game_mode,mode_pick,challenge_pick,challenge_ok,more_pick;
static int challenge_step,challenge_total,challenge_next,picking;
static Duel duel;
static int duel_enabled,duel_opponent=1,duel_difficulty=0,duel_local,duel_cpu_total;
static uint64_t cpu_at;
static int duel_round(void){return game_mode==3 || (game_mode==2 && challenges.entry[challenge_pick].opponents);}
static int challenge_levels[CHALLENGE_STEPS];
static int master_limit(void){return clampi(unlocked/5,0,9);}
static int challenge_available(void){const Challenge *c=&challenges.entry[challenge_pick];return challenge_available_for(c,unlocked);}
static uint32_t menu_bg[320*240],menu_view[VIEW_W*VIEW_H];
/* The iPod menu art is 4:3 (320x240); the Q2 view is 375x320. Scale it
 * uniformly to cover the view (x4/3, the full height) and crop the 25 px
 * overflow from each side, where the glass's rounded corners sit, rather
 * than stretching it unevenly (x1.17 wide, x1.33 tall). */
static void prepare_menu_view(void){
    const int src_w=320,src_h=240,cover_w=VIEW_H*src_w/src_h,crop=(cover_w-VIEW_W)/2;
    for(int y=0;y<VIEW_H;y++)for(int x=0;x<VIEW_W;x++)
        menu_view[y*VIEW_W+x]=menu_bg[(y*src_h/VIEW_H)*src_w+(x+crop)*src_w/cover_w];
}
static int menu_ok,thumb_ok,locked_ok,master_stage_ok,feature_ok[10];
static uint32_t thumbnails[512*378],locked_art[50*50],master_stage[142*110],feature[10][130*130];
static const char *feature_name[]={"bjorn","jimi","kattut","splork","jaques","renfield","daisy","fritz","dragon","masterhu"};
static const uint32_t colors[]={0,0x2979e6,0xff8d24,0x36cc6e,0xd75ced};

static void load_best(void) {
    FILE *f=fopen("best.txt","r");
    if(f) {if(fscanf(f,"%d",&best)!=1 || best<0) best=0;fclose(f);}
}
static void save_best(void) {
    if(game_mode || g.score<=best) return;
    best=g.score;
    FILE *f=fopen("best.tmp","w");
    if(f) {
        int ok=fprintf(f,"%d\n",best)>0;
        ok=save_file_close(f,ok);
        if(ok) rename("best.tmp","best.txt");else unlink("best.tmp");
    }
}
static void persist_records(void){
    if(!records_save(&records,"levels.txt","levels.tmp"))logf_("Unable to save level records");
}
static void save_checkpoint(void){
    if(!adventure_active || game_mode || g.flying || g.outcome)return;
    Checkpoint next;
    if(checkpoint_capture(&next,&g,stage,layout_hash) && checkpoint_save(&next,"resume.dat","resume.tmp")){
        checkpoint=next;checkpoint_ready=1;
    }
}
static void clear_checkpoint(void){
    checkpoint_ready=0;adventure_active=0;if(mode_pick>4)mode_pick=0;unlink("resume.dat");
}
static void begin_attempt(void){
    if(game_mode)return;
    adventure_active=1;
    if(!resuming){record_attempt(&records,stage);persist_records();}
    resuming=0;save_checkpoint();
}
static int load_stage(int s) {
    char name[48];unsigned n=0;
    if(s<0 || s>=STAGE_COUNT || s>=catalog.count) return 0;
    snprintf(name,sizeof name,"%s.lev",catalog.level[s].stem);
    uint8_t *p=zip_read(archive,name,&n);
    uint32_t hash=p?checkpoint_hash(p,n):0;
    int ok=parse_level(&g,p,n);free(p);
    snprintf(name,sizeof name,"%s.tex",catalog.level[s].stem);n=0;
    p=zip_read(archive,name,&n);ok=ok && decode_bg(bg,p,n);free(p);
    if(!ok) return 0;
    g.devices=devices;
    int master=game_mode || catalog.level[s].chapter>=10?chosen_master:catalog.level[s].chapter;
    const Challenge *rule=game_mode==2?&challenges.entry[challenge_pick]:0;
    if(!prepare_targets(&g,master,(unsigned)(s+1)*2654435761u,rule?rule->orange:25,rule?rule->balls:12)) return 0;
    g.clear_all=rule?rule->clear:0;
    duel_enabled=duel_round();
    if(duel_enabled){
        int other=duel_opponent,difficulty=duel_difficulty,local=duel_local;
        if(rule){
            other=challenge_master(rule->opponent[challenge_step]);difficulty=rule->difficulty[challenge_step];local=0;
            if(other<0)other=(int)(((unsigned)(s+1)*2654435761u+(unsigned)challenge_step)%10);
        }
        duel_init(&duel,&g,chosen_master,other,difficulty,local,(unsigned)now_us());
        cpu_at=0;
    }
    stage=s;layout_hash=hash;adventure_active=0;reset_fx();
    for(int y=0;y<VIEW_H;y++) for(int x=0;x<VIEW_W;x++) {
        uint32_t c=0x081424;
        if(x>=LEFT && x<RIGHT && y>=TOP && y<BOTTOM)
            c=bg[(y-TOP)*233/(BOTTOM-TOP)*278+(x-LEFT)*278/(RIGHT-LEFT)];
        backdrop[y*VIEW_W+x]=c;
    }
    play_bg_ok=0;
    logf_("Loaded stage %d: %d objects, %d orange",s+1,g.n,g.orange);
    return 1;
}
static int resume_adventure(void){
    if(!checkpoint_ready || checkpoint.stage>unlocked || checkpoint.stage>=catalog.count)return 0;
    game_mode=0;chosen_master=checkpoint.master;
    if(!load_stage(checkpoint.stage) || !checkpoint_restore(&checkpoint,&g,stage,layout_hash)){
        logf_("Saved adventure rejected: incompatible board");clear_checkpoint();return 0;
    }
    selection=stage;selecting=0;paused=0;resuming=1;
    for(int i=0;i<g.n;i++)fx_seen[i]=!g.peg[i].alive;
    start_music();logf_("Resumed adventure stage %d, score %d",stage+1,g.score);return 1;
}
static int begin_challenge(int picked){
    const Challenge *c=&challenges.entry[challenge_pick];
    if(!challenge_plan(c,unlocked,picked,(unsigned)now_us(),challenge_levels))return 0;
    challenge_step=challenge_total=challenge_next=duel_cpu_total=0;selection=challenge_levels[0];
    chosen_master=clampi(chosen_master,0,master_limit());picking=0;selecting=2;wheel_reset(&menu_wheel);return 1;
}
/* Identical alpha arithmetic to platform rect, without per-pixel
 * function calls and rectangle setup. Honor the platform clip rectangle. */
static inline void blend_px(uint32_t *out,uint32_t c){
    unsigned a=(c>>24)+1;
    if(a>=256){*out=c;return;}
    uint32_t d=*out;
    *out=(((c&0xff00ffu)*a+(d&0xff00ffu)*(256-a))>>8&0xff00ffu) |
         (((c&0x00ff00u)*a+(d&0x00ff00u)*(256-a))>>8&0x00ff00u);
}
static inline void sprite_pixel(int x,int y,uint32_t c){
    if(x<clip_x0 || x>=clip_x1 || y<clip_y0 || y>=clip_y1)return;
    blend_px(fb+y*VIEW_W+x,c);
}
static inline int box_inside(int l,int t,int r,int b){
    return l>=clip_x0 && r<clip_x1 && t>=clip_y0 && b<clip_y1;
}
static void peg_sprite(int x,int y,int color,int hit) {
    static const int ys[]={0,223,234,310,299};
    static const int lit[]={0,193,204,226,215};
    int sy=hit?430:ys[color],sx=hit?lit[color]:242,size=10;
    int l=x-size/2,t=y-size/2;
    if(box_inside(l,t,l+size-1,t+size-1)){
        for(int yy=0;yy<size;yy++){
            const uint32_t *in=atlas+(sy+yy)*256+sx;uint32_t *out=fb+(t+yy)*VIEW_W+l;
            for(int xx=0;xx<size;xx++)if(in[xx]>>24)blend_px(out+xx,in[xx]);
        }
        return;
    }
    for(int yy=0;yy<size;yy++) for(int xx=0;xx<size;xx++) {
        uint32_t c=atlas[(sy+yy)*256+sx+xx];
        if(c>>24) sprite_pixel(l+xx,t+yy,c);
    }
}
/* Draw a clipped RGBA atlas cell, scaled and rotated about its center.
 * Coordinates use source pixels; no proprietary art is compiled in. */
/* The spark and Space Blast sheets store light on opaque black. Blend
 * them additively, respecting source alpha: black adds zero light.
 * Ordinary sprite artwork must retain its existing alpha blend. */
static inline void glow_pixel(int x,int y,uint32_t c){
    if(x<clip_x0 || x>=clip_x1 || y<clip_y0 || y>=clip_y1)return;
    unsigned a=c>>24;
    if(!a || !(c&0xffffffu))return;
    uint32_t *out=fb+y*VIEW_W+x,d=*out;
    unsigned r=(d>>16&255)+((c>>16&255)*(a+1)>>8);
    unsigned green=(d>>8&255)+((c>>8&255)*(a+1)>>8);
    unsigned b=(d&255)+((c&255)*(a+1)>>8);
    *out=(r>255?255:r)<<16 | (green>255?255:green)<<8 | (b>255?255:b);
}
static void draw_cell(const uint32_t *sheet,int sw,int sh,int sx,int sy,int w,int h,
                 float cx,float cy,float scale,float angle,int glow) {
    if(sx<0 || sy<0 || sx+w>sw || sy+h>sh || scale<=0) return;
    float co=fcos(angle),si=fsin(angle),inv=1.0f/scale;
    /* Tight rotated bounding box avoids scanning square regions around
     * narrow glyphs and wide original UI panels. */
    int rx=(int)((fabs_(co)*w+fabs_(si)*h)*scale*.5f)+1;
    int ry=(int)((fabs_(si)*w+fabs_(co)*h)*scale*.5f)+1;
    int left=clampi((int)cx-rx,0,VIEW_W-1),right=clampi((int)cx+rx,0,VIEW_W-1);
    int top=clampi((int)cy-ry,0,VIEW_H-1),bottom=clampi((int)cy+ry,0,VIEW_H-1);
    if(si==0){
        /* Unrotated (fsin(0) is exactly 0): u depends only on x and v only
         * on y, so map each column and row once. Same arithmetic as the
         * general path below, so the output is pixel-identical. */
        static int col[VIEW_W];
        left=left>clip_x0?left:clip_x0;right=right<clip_x1-1?right:clip_x1-1;
        top=top>clip_y0?top:clip_y0;bottom=bottom<clip_y1-1?bottom:clip_y1-1;
        if(left>right || top>bottom)return;
        for(int x=left;x<=right;x++){
            float dx=(x-cx)*inv,u=dx*co+w*0.5f;
            col[x]=u<0 || u>=w?-1:sx+(int)u;
        }
        for(int y=top;y<=bottom;y++){
            float dx0=(left-cx)*inv,dy=(y-cy)*inv,v=-dx0*si+dy*co+h*0.5f;
            if(v<0 || v>=h)continue;
            const uint32_t *in=sheet+(sy+(int)v)*sw;uint32_t *out=fb+y*VIEW_W;
            for(int x=left;x<=right;x++){
                if(col[x]<0)continue;
                uint32_t c=in[col[x]];
                if(glow)glow_pixel(x,y,c);
                else if(c>>24)blend_px(out+x,c);
            }
        }
        return;
    }
    for(int y=top;y<=bottom;y++)
        for(int x=left;x<=right;x++) {
            float dx=(x-cx)*inv,dy=(y-cy)*inv;
            float u=dx*co+dy*si+w*0.5f,v=-dx*si+dy*co+h*0.5f;
            if(u<0 || v<0 || u>=w || v>=h) continue;
            uint32_t c=sheet[(sy+(int)v)*sw+sx+(int)u];
            if(glow)glow_pixel(x,y,c);
            else if(c>>24)sprite_pixel(x,y,c);
        }
}
static void cell(const uint32_t *sheet,int sw,int sh,int sx,int sy,int w,int h,
                 float cx,float cy,float scale,float angle){
    draw_cell(sheet,sw,sh,sx,sy,w,h,cx,cy,scale,angle,0);
}
void game_effect_cell(const uint32_t *sheet,int sw,int sh,int sx,int sy,int w,int h,
                      float cx,float cy,float scale,float angle){
    draw_cell(sheet,sw,sh,sx,sy,w,h,cx,cy,scale,angle,1);
}
/* Glyph bounds measured from the original English atlas; ASCII only.
 * Keep the platform font as a fallback when original textures are absent. */
static int glyph(char ch,int *sx,int *sy,int *w) {
    static const char *chars[]={"!\"#$%&'()*+,-./01","23456789:;<=>?@","ABCDEFGHIJKLMN","OPQRSTUVWXYZ[]","_`abcdefghijklm","nopqrstuvwxyz{"};
    static const unsigned char cut[][18]={
        {4,10,18,27,37,50,61,67,74,81,89,96,103,113,119,126,136,145},
        {0,10,21,31,41,51,61,72,83,89,95,102,111,118,127,140},
        {0,10,21,30,40,49,60,70,81,87,96,106,115,126,136},
        {0,10,20,30,40,50,60,71,82,97,108,118,128,135,143},
        {0,10,17,27,37,46,56,66,75,86,97,103,112,122,131,143},
        {0,10,20,30,40,50,60,70,81,92,107,118,128,138,145}};
    if(ch==' '){*w=6;return 0;}
    for(int row=0;row<6;row++) {
        const char *p=strchr(chars[row],ch);
        if(p && *p){int i=(int)(p-chars[row]);*sx=cut[row][i];*sy=row*20;*w=cut[row][i+1]-*sx;return 1;}
    }
    *sx=118;*sy=20;*w=9;return 1;
}
/* A line in another language: 0 in English. It shrinks to the screen, or to say_room. */
static int say_room;
static int translated(const char *s,int cx,int y,int scale,uint32_t color){
    int room=2*(cx<VIEW_W-cx?cx:VIEW_W-cx)-12;
    if(say_room && say_room<room)room=say_room;
    return scale<3 && say(fb,VIEW_W,VIEW_H,s,cx,y,scale>1?20:11,room,color,0x04101f);
}
static void game_label(const char *s,int cx,int y,int scale,uint32_t color) {
    if(translated(s,cx,y,scale,color))return;
    if(!font_ok){ui_label(s,cx,y,scale,color);return;}
    float z=scale>1?.9f:.7f,total=0;
    for(const char *p=s;*p;p++){int x=0,v=0,w=0;glyph(*p,&x,&v,&w);total+=w*z;}
    if(total>VIEW_W-16){z*=((VIEW_W-16)/total);total=VIEW_W-16;}
    float pos=cx-total*.5f;
    for(const char *p=s;*p;p++){
        int x=0,v=0,w=0,ok=glyph(*p,&x,&v,&w);
        if(ok)cell(small_font,145,220,x,v,w,20,pos+w*z*.5f,y+6,z,0);
        pos+=w*z;
    }
}
static void draw_score(int value,int cx,int y) {
    char s[24];snprintf(s,sizeof s,"%d",value);
    if(!score_ok){game_label(s,cx,y,2,0xffd37c);return;}
    static const unsigned char cuts[]={0,17,32,50,66,85,103,121,141,159,177};
    float total=0;
    for(const char *p=s;*p;p++)if(*p>='0' && *p<='9')total+=(cuts[*p-'0'+1]-cuts[*p-'0'])*.52f;
    float pos=cx-total*.5f;
    for(const char *p=s;*p;p++)if(*p>='0' && *p<='9'){
        int i=*p-'0',w=cuts[i+1]-cuts[i];
        cell(score_font,198,28,cuts[i],0,w,28,pos+w*.26f,y,.52f,0);pos+=w*.52f;
    }
}
/* Map original 15x10 brick sprites to the authored centerline.
 * Width and thickness scale independently, including curved boards. */
static void brick_sprite(const Peg *p){
    static const int bx[2][5]={{0,232,240,232,233},{0,187,216,171,216}};
    static const int by[2][5]={{0,333,80,322,287},{0,419,322,419,333}};
    int c=clampi(p->color,1,4),lit=!!p->hit;
    float co=fcos(p->angle),si=fsin(p->angle),reach=p->half+p->r+1;
    float rx=reach,ry=reach;
    if(p->arc_radius<=0){rx=fabs_(co)*p->half+p->r+1;ry=fabs_(si)*p->half+p->r+1;}
    int l=clampi((int)(p->x-rx),LEFT,RIGHT-1),r=clampi((int)(p->x+rx),LEFT,RIGHT-1);
    int t=clampi((int)(p->y-ry),TOP,BOTTOM-1),b=clampi((int)(p->y+ry),TOP,BOTTOM-1);
    if(p->r<=0 || p->half<=0)return;
    BrickCache *cache=&brick_cache[p-g.peg];
    int w=r-l+1,h=b-t+1;
    int cacheable=!p->rotating && !p->mover && w*h<=BRICK_CACHE_PIXELS;
    if(cacheable && cache->valid){
        if(box_inside(cache->l,cache->t,cache->l+cache->w-1,cache->t+cache->h-1)){
            const uint32_t *src=atlas+by[lit][c]*256+bx[lit][c];
            uint32_t flat=0xff000000u|(p->hit?0xffe6a1:colors[c]);
            for(int y=0;y<cache->h;y++){
                const uint8_t *uvrow=cache->uv+y*cache->w;uint32_t *out=fb+(cache->t+y)*VIEW_W+cache->l;
                for(int x=0;x<cache->w;x++){
                    unsigned uv=uvrow[x];if(!uv)continue;uv--;
                    uint32_t pixel=src[(uv/15)*256+uv%15];
                    blend_px(out+x,pixel>>24?pixel:flat);
                }
            }
            return;
        }
        for(int y=0;y<cache->h;y++)for(int x=0;x<cache->w;x++){
            unsigned uv=cache->uv[y*cache->w+x];if(!uv)continue;uv--;
            uint32_t pixel=atlas[(by[lit][c]+uv/15)*256+bx[lit][c]+uv%15];
            sprite_pixel(cache->l+x,cache->t+y,pixel>>24?pixel:0xff000000u|(p->hit?0xffe6a1:colors[c]));
        }
        return;
    }
    if(cacheable){cache->valid=1;cache->l=l;cache->t=t;cache->w=w;cache->h=h;memset(cache->uv,0,(unsigned)(w*h));}
    /* Precompute the arc's end points. Pixels outside the curved strip
       are rejected; rounded endcaps match the engine's collision path. */
    for(int y=t;y<=b;y++)for(int x=l;x<=r;x++){
        float dx=x-p->x,dy=y-p->y,u=dx*co+dy*si,v=-dx*si+dy*co;
        float along=clampf(u,-p->half,p->half),cx=along,cy=0;
        if(p->arc_radius>0 && p->arc_sweep>0){
            float radial=u*u+(p->arc_radius-v)*(p->arc_radius-v);
            float inner=p->arc_radius-p->r,outer=p->arc_radius+p->r;
            if(radial>outer*outer || (inner>0 && radial<inner*inner))continue;
            float a=clampf(fatan2(u,p->arc_radius-v),-p->arc_sweep,p->arc_sweep);
            along=a*p->arc_radius;cx=p->arc_radius*fsin(a);cy=p->arc_radius*(1-fcos(a));
        }
        float du=u-cx,dv=v-cy;
        if(du*du+dv*dv>p->r*p->r)continue;
        int sx=clampi((int)((along+p->half+du+p->r)*15/(2*(p->half+p->r))),0,14);
        int sy=clampi((int)((dv+p->r)*10/(2*p->r)),0,9);
        if(cacheable)cache->uv[(y-t)*w+x-l]=(uint8_t)(1+sy*15+sx);
        uint32_t pixel=atlas[(by[lit][c]+sy)*256+bx[lit][c]+sx];
        if(pixel>>24)sprite_pixel(x,y,pixel);
        else sprite_pixel(x,y,0xff000000u|(p->hit?0xffe6a1:colors[c]));
    }
}
/* The IPG's board art is drawn for the iPod's 278x233 playfield. Draw
 * every playfield sprite at the playfield's own scale (289/278, about
 * 1.04), so pegs, ball, bucket, launcher, obstacles and effects keep the
 * original's proportions with each other and with the background. */
#define ART_SCALE ((float)(RIGHT-LEFT)/278.0f)
static void board_cell(int sx,int sy,int w,int h,float x,float y,float scale,float angle) {
    cell(atlas,256,512,sx,sy,w,h,x,y,scale,angle);
}
static void draw_fever(void) {
    int width=RIGHT-LEFT;
    const int vals[]={10000,50000,100000,50000,10000};
    for(int i=0;i<5;i++) {
        int l=LEFT+i*width/5,r=LEFT+(i+1)*width/5;
        int c=g.devices.ready?(int)g.devices.fever_x[i]:(l+r)/2;
        rect(l,BOTTOM-15,r-l-1,20,i==2?0xa45d12:0x264a72,240);
        if(fever_ok) cell(fever,256,256,i==2?175:i==1||i==3?215:215,i==2?56:i==1||i==3?56:76,37,16,c,BOTTOM-6,ART_SCALE,0);
        else {
            char txt[16];snprintf(txt,sizeof txt,"%d",g.devices.ready?g.devices.fever_score[i]:vals[i]);
            game_label(txt,c,BOTTOM-9,1,0xffffff);
        }
    }
    if(fever_ok) {
        unsigned phase=(unsigned)((now_us()/20000)%100);
        float t=(float)phase/100.0f;
        cell(fever,256,256,0,109,250,25,187,BOTTOM-22,1.15f,0);
        if(t<0.65f) cell(fever,256,256,0,0,173,54,187,82,1.0f,0);
    }
}
static void draw_tip(void) {
    const StageEntry *entry=&catalog.level[stage];
    memcpy(fb,backdrop,sizeof backdrop);darken(155);
    if(ui_ok)cell(ui_art,512,128,0,0,190,95,187,155,1.7f,0);
    else rect(25,60,325,200,0x142741,256);
    game_label(entry->tip_title[0]?entry->tip_title:entry->title,187,81,2,0xffd37c);
    const char *p=entry->tip;int y=109;
    while(*p && y<245) {
        char linebuf[47];unsigned n=0,last=0;
        while(p[n] && p[n]!='\n' && n<40){if(p[n]==' ')last=n;n++;}
        if(n==40 && p[n] && p[n]!='\n' && last)n=last;
        memcpy(linebuf,p,n);linebuf[n]=0;
        if(n)game_label(linebuf,187,y,1,0xffffff);
        p+=n;if(*p=='\n')p++;else while(*p==' ')p++;
        y+=17;
    }
    game_label("CENTRE: CONTINUE",187,269,1,0xffffff);present(fb);
}
static void menu_back(void) {
    if(menu_ok) {
        memcpy(fb,menu_view,sizeof menu_view);
        darken(96);
    } else fill(0x081424);
}
static void menu_header(const char *title) {
    if(ui_ok)cell(ui_art,512,128,0,0,190,33,187,25,1.65f,0);
    else rect(27,9,321,35,0x142741,256);
    game_label(title,187,19,2,0xffffff);
}
static void draw_audio(void){
    menu_back();menu_header("AUDIO SETTINGS");
    char label[96];
    for(int i=0;i<3;i++){
        int y=96+i*62;
        rect(46,y-15,283,49,i==audio_pick?0x5d4829:0x142741,240);
        if(i<2){
            int vol=i?effects_volume:music_volume;
            snprintf(label,sizeof label,i?F("EFFECTS VOLUME %d%%"):F("MUSIC VOLUME %d%%"),vol);
            game_label(label,187,y,2,0xffffff);
            rect(85,y+21,205,7,0x081424,256);rect(85,y+21,205*vol/100,7,0xffd37c,256);
        }else {snprintf(label,sizeof label,"%s",music_enabled?T("MUSIC ON"):T("MUSIC OFF"));game_label(label,187,y+5,2,0xffffff);}
    }
    game_label("WHEEL: SELECT   PREV/NEXT: ADJUST",187,273,1,0xffffff);
    game_label("CENTRE: TOGGLE / PREVIEW  RETURN: SAVE",187,294,1,0xffffff);present(fb);
}
/* The IPG's background already includes Bjorn and the Peggle logo.
 * Leave that composition intact; fit five original button silhouettes
 * beneath the logo, on the right of the unicorn. The column stays under
 * the logo's centre (source x 228) in the uniformly scaled menu view. */
#define HOME_CX 278
#define HOME_FIRST 124
#define HOME_STEP 33
static uint32_t home_button[3][150*27];
static int home_buttons_ready;
static void prepare_home_buttons(void){
    if(!ui_ok)return;
    for(int state=0;state<3;state++)for(int y=0;y<27;y++)for(int x=0;x<150;x++){
        uint32_t c=ui_art[(97+y)*512+x];
        /* The source capsule has an opaque black interior and an
         * antialiased blue rim. Recolor only its black interior;
         * keep the actual source outline and corner alpha. */
        if((c>>24)==255 && !(c&0xffffffu)){
            unsigned shine=y<12?(unsigned)(12-y):0;
            unsigned r=state==1?139+shine*5:state==2?22+shine:15+shine*2;
            unsigned g=state==1?72+shine*4:state==2?34+shine:53+shine*5;
            unsigned b=state==1?19+shine*3:state==2?48+shine:104+shine*6;
            c=0xff000000u|(r<<16)|(g<<8)|b;
        }
        home_button[state][y*150+x]=c;
    }
    home_buttons_ready=1;
}
static void error_label(const char *s,int cx,int y,int scale,uint32_t color){
    say_room=217;
    if(!translated(s,cx,scale>1?y+1:y-2,scale,color))ui_label(s,cx,y,scale,color);
    say_room=0;
}
static void original_menu_background(void){
    if(menu_ok){
        memcpy(fb,menu_view,sizeof menu_view);
    }else{
        fill(0x102a49);
        ui_label("PEGO",HOME_CX,49,3,0xffd37c);
    }
}
static void original_menu_button(const char *label,int cy,int selected,int enabled){
    int state=!enabled?2:selected?1:0;
    if(home_buttons_ready)
        cell(home_button[state],150,27,0,0,150,27,HOME_CX,cy,1.02f,0);
    else{
        /* Rounded fallback for missing optional menu artwork. */
        uint32_t edge=selected?0xffc46a:0x7db5f4;
        uint32_t inside=state==1?0xad661c:state==2?0x26354a:0x244e78;
        rect(HOME_CX-64,cy-14,128,28,edge,256);
        disc(HOME_CX-64,cy,14,edge,256);disc(HOME_CX+64,cy,14,edge,256);
        rect(HOME_CX-64,cy-12,128,24,inside,256);
        disc(HOME_CX-64,cy,12,inside,256);disc(HOME_CX+64,cy,12,inside,256);
    }
    if(selected && !enabled)disc(HOME_CX-65,cy,2,0xffbc58,256);
    say_room=136;game_label(label,HOME_CX,cy-7,2,enabled?0xffffff:0x8798ad);say_room=0;
    if(!enabled){
        rect_frame(HOME_CX+62,cy-1,6,6,0xb4c6dc,256);
        rect_frame(HOME_CX+63,cy-5,4,5,0xb4c6dc,256);
    }
}
static void original_menu_footer(const char *label){
    rect(70,284,235,19,0x07172a,208);
    say_room=229;game_label(label,187,288,1,0xffffff);say_room=0;
}
static void draw_home(void){
    original_menu_background();
    static const char *modes[]={"ADVENTURE","QUICK PLAY","CHALLENGES","DUEL","OPTIONS"};
    for(int i=0;i<5;i++)
        original_menu_button(modes[i],HOME_FIRST+i*HOME_STEP,i==mode_pick,
            !((i==2 && !challenge_ok)||(i==3 && unlocked<5)));
    original_menu_footer("CENTRE: SELECT   RETURN: EXIT");present(fb);
}
static void draw_more(void){
    original_menu_background();
    rect(HOME_CX-72,111,144,24,0x102746,224);
    say_room=136;game_label("OPTIONS",HOME_CX,117,2,0xffd37c);say_room=0;
    if(checkpoint_ready)
        original_menu_button("RESUME ADVENTURE",158,more_pick==0,1);
    original_menu_button("AUDIO SETTINGS",checkpoint_ready?191:158,more_pick==(checkpoint_ready?1:0),1);
    original_menu_footer("CENTRE: SELECT   RETURN: BACK");present(fb);
}
static void draw_challenge(void) {
    menu_back();menu_header("GRAND MASTER CHALLENGES");
    const Challenge *c=&challenges.entry[challenge_pick];const ChallengePage *p=&challenges.page[c->page];
    char label[192];
    snprintf(label,sizeof label,"%d / %d",challenge_pick+1,challenges.count);
    game_label(label,187,53,1,0xffffff);
    game_label(p->title,187,76,2,0xffffff);
    if(c->level[0]>=0 && thumb_ok)
        cell(thumbnails,512,378,c->level[0]%8*64,c->level[0]/8*54,64,54,187,135,1.75f,0);
    if(challenge_done[c->id]=='1' && ribbon_ok)cell(ribbon_art,152,182,0,0,152,182,302,135,.42f,0);
    game_label(c->title,187,199,2,0xffffff);
    if(c->opponents)snprintf(label,sizeof label,c->count>1?F("DUEL - %s SERIES"):F("DUEL - %s"),T(c->difficulty[0]==0?"NORMAL":c->difficulty[0]==1?"HARD":"MASTER"));
    else if(c->orange!=25)snprintf(label,sizeof label,F("CLEAR %d ORANGE PEGS"),c->orange);
    else if(c->balls!=12)snprintf(label,sizeof label,F("START WITH %d BALLS"),c->balls);
    else if(c->score)snprintf(label,sizeof label,c->count>1?F("SCORE %d POINTS TOTAL"):F("SCORE %d POINTS"),c->score);
    else if(c->clear)snprintf(label,sizeof label,"%s",T("CLEAR ALL PEGS"));
    else snprintf(label,sizeof label,c->count==1?F("%d LEVEL"):F("%d LEVELS"),c->count);
    game_label(label,187,226,1,0xffffff);
    game_label(challenge_done[c->id]=='1'?"COMPLETED":!challenge_supported(c)?"RULES NOT YET IMPLEMENTED":!challenge_available()?"LEVEL LOCKED":c->level[0]==-3?"CENTRE: PICK LEVEL":"CENTRE: CHOOSE MASTER",187,258,1,0xffd37c);
    game_label("WHEEL: BROWSE  RETURN: BACK",187,292,1,0xffffff);present(fb);
}
static void draw_opponent(void){
    menu_back();menu_header("DUEL OPPONENT");
    if(feature_ok[duel_opponent])cell(feature[duel_opponent],130,130,0,0,130,130,187,113,.85f,0);
    game_label(master_name[duel_opponent],187,179,2,0xffffff);
    static const char *difficulty[]={"EASY","NORMAL","HARD","MASTER","LOCAL TWO PLAYER"};
    game_label(difficulty[duel_local?4:duel_difficulty+1],187,219,2,0xffd37c);
    game_label("WHEEL: DIFFICULTY / LOCAL",187,253,1,0xffffff);
    game_label("PREV / NEXT: OPPONENT",187,273,1,0xffffff);
    game_label("CENTRE: START   RETURN: BACK",187,295,1,0xffffff);present(fb);
}
static void draw_master(void) {
    menu_back();menu_header("CHOOSE YOUR MASTER");
    /* Original character illustrations and portrait strip. Keep all ten
     * choices visible and a separate large preview of the chosen Master. */
    if(feature_ok[chosen_master])
        cell(feature[chosen_master],130,130,0,0,130,130,187,115,.86f,0);
    else if(portraits_ok)
        cell(portraits,500,50,chosen_master*50,0,50,50,187,115,1.8f,0);
    game_label(master_name[chosen_master],187,179,2,0xffffff);
    for(int i=0;i<10;i++){
        int x=25+i*36,y=231;
        if(i==chosen_master)rect(x-17,y-17,34,34,0xffd37c,256);
        else rect(x-17,y-17,34,34,0x142741,256);
        if(portraits_ok)cell(portraits,500,50,i*50,0,50,50,x,y,.62f,0);
        else {char t[8];snprintf(t,sizeof t,"%d",i+1);game_label(t,x,y,1,0xffffff);}
        if(i>master_limit()){rect(x-16,y-16,32,32,0x071221,165);if(locked_ok)cell(locked_art,50,50,0,0,50,50,x,y,.48f,0);}
    }
    game_label("WHEEL: CHOOSE  CENTRE: START",187,278,1,0xffffff);
    game_label("RETURN: BACK",187,297,1,0xffffff);
    present(fb);
}
static void draw_select(void) {
    menu_back();menu_header(picking?"CHOOSE CHALLENGE LEVEL":game_mode==3?"DUEL - SELECT LEVEL":game_mode==1?"QUICK PLAY":"PEGO - ADVENTURE");
    const StageEntry *entry=&catalog.level[selection];
    int chapter=entry->chapter,first=selection;
    while(first>0 && catalog.level[first-1].chapter==chapter)first--;
    char label[192];
    snprintf(label,sizeof label,F("STAGE %d / %d"),chapter+1,catalog.chapters);
    game_label(label,187,56,1,0xffffff);
    /* Atlas is eight columns, seven rows, 64x54 per entry. The first
     * 55 cells match the original adventure catalog; cell 55 is extra art. */
    if(chapter<10 && feature_ok[chapter])
        cell(feature[chapter],130,130,0,0,130,130,187,119,.78f,0);
    else if(chapter>=10 && master_stage_ok)
        cell(master_stage,142,110,0,0,142,110,187,119,.85f,0);
    else if(chapter<10 && portraits_ok)
        cell(portraits,500,50,chapter*50,0,50,50,187,119,1.65f,0);
    game_label(chapter<10?master_name[chapter]:"PEGGLE MASTER STAGES",187,177,2,0xffffff);
    for(int i=first;i<catalog.count && catalog.level[i].chapter==chapter && i<first+5;i++){
        int x=43+(i-first)*72,y=219,locked=i>unlocked || (game_mode==3 && i>=unlocked);
        rect(x-33,y-28,66,56,i==selection?0xffd37c:0x142741,256);
        if(thumb_ok)
            cell(thumbnails,512,378,(i%8)*64,(i/8)*54,64,54,x,y,.94f,0);
        else {
            char num[12];snprintf(num,sizeof num,"%d",i+1);game_label(num,x,y-8,2,0xffffff);
        }
        if(locked) {
            rect(x-30,y-25,60,50,0x071221,150);
            if(locked_ok)cell(locked_art,50,50,0,0,50,50,x,y,.7f,0);
            else {say_room=56;game_label("LOCK",x,y-5,1,0xffffff);say_room=0;}
        }
    }
    snprintf(label,sizeof label,"%d. %.55s",selection+1,entry->title);
    game_label(label,187,254,2,0xffffff);
    game_label((selection>unlocked || (game_mode==3 && selection>=unlocked))?"LOCKED - FINISH ADVENTURE LEVEL":completed?"ADVENTURE COMPLETE - REPLAY":"CENTRE: START    RETURN: EXIT",187,278,1,0xffffff);
    if(!game_mode && records.level[selection].attempts){
        const LevelRecord *v=&records.level[selection];
        snprintf(label,sizeof label,F("BEST %d  CLEARS %d/%d  PERFECT %d"),v->best,v->clears,v->attempts,v->perfect);
        game_label(label,187,299,1,0xffd37c);
    }else game_label(music_enabled?"PLAY: MUSIC ON":"PLAY: MUSIC OFF",187,299,1,0xffd37c);
    present(fb);
}
static void draw(void) {
    /* Static HUD layers never overlap the per-frame text drawn before them,
     * so caching them keeps the frame pixel-identical. */
    if(!play_bg_ok){
        memcpy(fb,backdrop,sizeof backdrop);
        rect(88,10,199,24,0x091628,240);
        if(ui_ok)cell(ui_art,512,128,0,97,150,27,187,301,1.45f,0);
        else rect(77,289,221,21,0x091628,240);
        rect(344,49,17,223,0x142741,256);
        memcpy(play_bg,fb,sizeof play_bg);play_bg_ok=1;
    } else memcpy(fb,play_bg,sizeof play_bg);
    char label[192];
    if(duel_enabled)snprintf(label,sizeof label,F("%s  BALLS %d / %d"),duel.active?(duel.local?"P2":"CPU"):"P1",duel.active?duel.player[0].balls:g.balls,duel.active?g.balls:duel.player[1].balls);
    else if(g.clear_all)snprintf(label,sizeof label,F("BALLS %d   PEGS %d"),g.balls,g.remaining);
    else snprintf(label,sizeof label,F("BALLS %d   ORANGE %d"),g.balls,g.orange);
    say_room=192;game_label(label,187,16,1,0xffffff);say_room=0;
    if(duel_enabled){
        int p=duel.active==0&&!duel.finished?g.score+g.shot_score:duel.player[0].score;
        int q=duel.active==1&&!duel.finished?g.score+g.shot_score:duel.player[1].score;
        snprintf(label,sizeof label,"P1 %d   %s %d",p+(game_mode==2?challenge_total:0),duel.local?"P2":"CPU",q+(game_mode==2?duel_cpu_total:0));
        game_label(label,187,295,1,0xffffff);
    }else draw_score(g.score+g.shot_score+g.style_points+(game_mode==2?challenge_total:0),187,301);
    if(game_mode==2){
        const Challenge *rule=&challenges.entry[challenge_pick];
        if(rule->count>1 || rule->score){
            snprintf(label,sizeof label,rule->score?F("%d/%d - SCORE GOAL"):"%d/%d",challenge_step+1,rule->count);
            game_label(label,187,284,1,0xffffff);
        }
    }
    /* Compact Ball-o-Tron and Fevermeter fitted to the Q2 margins. */
    for(int i=0;i<clampi(g.balls,0,12);i++) {
        if(atlas_ok)board_cell(224,347,10,10,20,48+i*17,ART_SCALE,0);
        else disc(20,48+i*17,4,0xf9fafb,256);
    }
    int total=g.start_orange>0?g.start_orange:25;
    int fill_height=(total-clampi(g.orange,0,total))*200/total;
    rect(347,269-fill_height,11,fill_height,0xff982c,256);
    snprintf(label,sizeof label,"%dX",g.orange<=3?10:g.orange<=6?5:g.orange<=10?3:g.orange<=15?2:1);
    game_label(label,352,37,1,0xffffff);
    for(int i=0;i<g.n;i++) {
        Peg *p=&g.peg[i];
        if(!p->alive || (p->kind && !p->visible)) continue;
        int x=(int)(p->x+0.5f),y=(int)(p->y+0.5f),r=(int)(p->r+0.5f);
        if(!p->color && !strcmp(p->image,"pole")) {
            if(pole_ok)cell(pole_art,129,9,0,0,129,9,p->x,p->y,p->half>0?p->half*2/129:ART_SCALE,p->angle);
        } else if(!p->color && !strcmp(p->image,"fishbumper") && fish_ok) {
            cell(fish_art,96,23,0,0,96,23,p->x,p->y,ART_SCALE,p->angle);
        } else if(!p->color && !strcmp(p->image,"spinthing") && spin_ok) {
            cell(spin_art,102,8,0,0,102,8,p->x,p->y,ART_SCALE,p->angle+PI/2);
        } else if(!p->color && !strcmp(p->image,"cobratreats") && treat_ok) {
            cell(treat_art,112,22,0,0,112,22,p->x,p->y,ART_SCALE,p->angle);
        } else if(p->kind==2 || p->kind==3 || p->kind==8) {
            /* Static obstacles are already painted into the source background.
             * Additional named moving textures are pending. */
            continue;
        } else if(p->color==0 && p->rotating==4) {
            if(pole_ok) cell(pole_art,129,9,0,0,129,9,p->x,p->y,p->half*2/129,0);
            else rect((int)(p->x-p->half),(int)(p->y-p->r),(int)(p->half*2),(int)(p->r*2),0x9f8966,256);
        } else if(p->half>0 && p->color && atlas_ok) {
            brick_sprite(p);
        } else if(p->half>0) {
            /* Same source-derived arc used for the collision path. */
            int steps=clampi((int)(2*p->half)+1,2,64);
            for(int j=0;j<=steps;j++) {
                float bx,by;peg_path(p,2.0f*j/steps-1.0f,&bx,&by);
                disc((int)(bx+0.5f),(int)(by+0.5f),r,p->hit?0xffe6a1:colors[p->color],256);
            }
        } else if(atlas_ok) peg_sprite(x,y,p->color,p->hit);
        else {
            disc(x,y,r+1,0x102031,256);
            disc(x,y,r,p->hit?0xffe6a1:colors[p->color],256);
            disc(x-1,y-1,1,0xffffff,200);
        }
    }
    for(int i=0;i<g.n;i++)if(hit_fx[i]>0 && atlas_ok){
        Peg *p=&g.peg[i];int phase=clampi((int)((.38f-hit_fx[i])*30),0,11);
        int sx=p->color==3?1:p->color==4?37:p->color==2?70:89;
        int w=p->color==3?35:p->color==4?32:18;
        int h=p->color==3?35:p->color==4?32:18;
        /* Purple strip has eleven frames; do not sample the neighboring rail. */
        if(p->color==4)phase=clampi(phase,0,10);
        int sy=p->color==1?237+phase*18:1+phase*h;
        game_effect_cell(atlas,256,512,sx,sy,w,h,p->x,p->y,ART_SCALE,0);
        if(p->color==3 && fx_power==3 && space_ok && power_fx>0)
            game_effect_cell(space_art,64,128,0,0,52,52,p->x,p->y,1.0f+(1-power_fx)*.6f,0);
    }
    int bx=(int)g.bucket;
    if(!game_goal_left(&g)) draw_fever();
    /* Match the bucket art to the catch width the engine uses, so a ball
     * that lands inside the drawn bucket is the one that counts. */
    else if(atlas_ok) board_cell(170,395,69,18,bx,BOTTOM,(g.devices.ready?g.devices.bucket_half:25.0f)*2/69,0);
    else {
        rect(bx-26,BOTTOM-3,52,4,0x111b30,256);
        rect(bx-26,BOTTOM-3,4,8,0xf8c555,256);
        rect(bx+22,BOTTOM-3,4,8,0xf8c555,256);
        rect(bx-26,BOTTOM+3,52,3,0xf8c555,256);
    }
    if(game_goal_left(&g) && g.pyramid) {
        if(bumper_ok) cell(bumper,150,10,0,0,150,10,bx,BOTTOM-7,.65f,0);
        /* Source bumper sprite is retained; draw reconstructed collision
         * edges explicitly until its exact original transformation is known. */
        for(int side=-1;side<=1;side+=2) {
            float x1,y1,x2,y2;pyramid_edge(g.bucket,side,&x1,&y1,&x2,&y2);
            line((int)x1,(int)y1,(int)x2,(int)y2,0xffd37c,256);
            line((int)x1,(int)y1+1,(int)x2,(int)y2+1,0xc68c38,256);
        }
        snprintf(label,sizeof label,F("PYRAMID %d"),g.pyramid);
        game_label(label,187,65,1,0xffd37c);
    }
    if(g.flippers && game_goal_left(&g)) {
        for(int side=-1;side<=1;side+=2) {
            float x1,y1,x2,y2;flipper_edge(&g,side,&x1,&y1,&x2,&y2);
            if(g.devices.ready) {
                int n=g.devices.flipper[side<0?0:1].count;
                for(int j=1;j<n;j++) {float ax,ay,bx,by;flipper_vertex(&g,side,j-1,&ax,&ay);flipper_vertex(&g,side,j,&bx,&by);
                    line((int)ax,(int)ay,(int)bx,(int)by,0xffa65b,256);}
            } else line((int)x1,(int)y1,(int)x2,(int)y2,0xffa65b,256);
            if(claw_ok){float len=fsqrt((x2-x1)*(x2-x1)+(y2-y1)*(y2-y1));
                cell(claw_art,11,21,0,0,11,21,(x1+x2)*.5f,(y1+y2)*.5f,len>1?len/21:ART_SCALE,fatan2(y2-y1,x2-x1)-PI/2);}
        }
    }
    if(g.zen)game_label("ZEN BALL READY",187,65,1,0xffd37c);
    if(g.fire_next && !g.flying)game_label("FIREBALL READY",187,65,1,0xffd37c);
    if(portraits_ok && g.master>=0 && g.master<10)
        cell(portraits,500,50,g.master*50,0,50,50,20,15,.55f,0);
    float dx=fsin(g.angle),dy=fcos(g.angle);
    if(atlas_ok) board_cell(40,474,25,24,SHOOT_X,SHOOT_Y,ART_SCALE,-g.angle);
    else {
        line((int)SHOOT_X,(int)SHOOT_Y,(int)(SHOOT_X+dx*18),(int)(SHOOT_Y+dy*18),0xf9db7b,256);
        disc((int)SHOOT_X,(int)SHOOT_Y,6,0x253a57,256);
    }
    if(g.flying) {
        if(g.primary_active) {
            if(g.fireball && fire_ok)cell(fire_art,256,64,clampi((int)(g.elapsed*20)%5,0,4)*17,22,17,16,g.x,g.y,ART_SCALE,fatan2(g.vy,g.vx));
            else if(atlas_ok) board_cell(224,347,10,10,g.x,g.y,ART_SCALE,0);
            else disc((int)g.x,(int)g.y,4,0xf9fafb,256);
            if(g.hat && atlas_ok)board_cell(240,36,11,9,g.x,g.y-7,ART_SCALE,0);
        }
        for(int i=0;i<2;i++) if(g.extra[i].active) {
            if(atlas_ok) board_cell(224,347,10,10,g.extra[i].x,g.extra[i].y,ART_SCALE,0);
            else disc((int)g.extra[i].x,(int)g.extra[i].y,4,0xf9fafb,256);
        }
    }
    else if(search_kind)game_label(search_kind==1?"CPU AIMING":"ZEN BALL",187,65,1,0xffd37c);
    else if(!g.outcome && (!duel_enabled || !duel.active || duel.local)) {
        uint64_t now=now_us();
        if(!guide_at || g.angle!=guide_angle || guide_power!=g.guide || now-guide_at>=100000){
            static Game sim;sim=g;game_fire_preview(&sim);guide_count=0;
            for(int t=0;t<(g.guide?110:36) && sim.flying;t++){
                game_tick(&sim,1.0f/120);
                if(t%6==0 && guide_count<20)guide_points[guide_count++]=(LevelPoint){sim.x,sim.y};
                if(sim.shot_score>0 && !g.guide)break;
            }
            guide_at=now;guide_angle=g.angle;guide_power=g.guide;
        }
        for(int i=0;i<guide_count;i++)disc((int)guide_points[i].x,(int)guide_points[i].y,1,0xffffff,185);
        if(g.guide)game_label("SUPER GUIDE",187,65,1,0x69ff96);
    }
    if(power_fx>0 && fx_power>=0 && fx_power<10 && portraits_ok)
        cell(portraits,500,50,fx_power*50,0,50,50,20,15,0.55f+power_fx*.22f,0);
    if(fever_fx>0 && fever_ok)cell(fever,256,256,0,0,173,54,187,85,1.0f+fever_fx*.14f,0);
    if(g.style_time>0 && g.style_last>=0 && !g.outcome){
        rect(94,250,187,20,0x142741,210);game_label(game_style_name(&g),187,255,1,0xffd37c);
    }
    if(g.spin_timer>0 && !g.outcome) {
        darken(128);
        if(spin_full_ok)cell(spin_art_full,256,512,0,0,139,139,187,145,1.2f,g.spin_timer*18+g.spin_result*PI/2);
        static const char *prize[]={"","EXTRA BALL","TRIPLE SCORE","MAGIC HAT","MAGIC POWER"};
        game_label("LUCKY SPIN",187,40,2,0xffd37c);
        game_label(prize[g.spin_result],187,244,2,0xffffff);
    }
    if(paused || g.outcome<0 || (g.outcome>0 && now_us()-won_at>=1800000)) {
        darken(170);rect(63,107,249,105,0x142741,256);say_room=241;
        game_label(paused?"PAUSED":duel_enabled && duel.finished?(game_mode==2?(challenge_next?"DUEL ROUND COMPLETE":g.outcome>0?"CHALLENGE COMPLETE":"CHALLENGE FAILED"):duel.winner<0?"DRAW":duel.winner==0?"PLAYER 1 WINS":duel.local?"PLAYER 2 WINS":"CPU WINS"):g.outcome>0?(game_mode==2?(challenge_next?"ROUND COMPLETE":"CHALLENGE COMPLETE"):!game_mode && stage==STAGE_COUNT-1?"ADVENTURE COMPLETE":"EXTREME FEVER!"):game_mode==2?"CHALLENGE FAILED":"OUT OF BALLS",187,119,2,0xffd37c);
        game_label(paused?"CENTRE / PLAY TO RESUME":g.outcome>0?(game_mode==2?(challenge_next?"CENTRE FOR NEXT ROUND":"CENTRE FOR CHALLENGES"):!game_mode && stage+1<STAGE_COUNT?"CENTRE FOR NEXT LEVEL":"CENTRE FOR LEVEL SELECT"):"CENTRE TO PLAY AGAIN",187,157,1,0xffffff);
        game_label(game_mode==2?"RETURN TO CHALLENGES":"RETURN TO LEVEL SELECT",187,180,1,0xffffff);
        game_label(catalog.level[stage].title,187,195,1,0xffd37c);say_room=0;
        if(!paused && g.outcome>0 && badge_ok && (game_mode==2 || completed))cell(badge_art,151,151,0,0,151,151,187,65,.47f,0);
    }
    present(fb);
}
/* The startup board is deliberately drawn from primitives and the built-in
 * platform font: neither a missing nor a damaged IPG can supply artwork.
 * Use the same blue, gold and illuminated peg colors as the game HUD. */
static void error_peg(int x,int y,uint32_t color){
    disc(x,y+2,9,0x061326,256);
    disc(x,y,8,0x102b4a,256);
    disc(x,y,7,color,256);
    disc(x-2,y-2,2,0xfff1d5,220);
    disc(x+2,y+3,2,0x102b4a,65);
}
static void ipg_error_screen(int invalid){
    clip_reset();
    for(int y=0;y<VIEW_H;y++){
        unsigned r=9+(unsigned)y*7/VIEW_H;
        unsigned green=27+(unsigned)y*15/VIEW_H;
        unsigned blue=54+(unsigned)y*24/VIEW_H;
        rect(0,y,VIEW_W,1,(r<<16)|(green<<8)|blue,256);
    }
    /* Board-like gold rails and symmetric peg banks, within rounded glass. */
    rect(40,38,295,244,0x07172e,256);
    rect_frame(40,38,295,244,0x9c692e,256);
    rect_frame(43,41,289,238,0x37618b,256);
    for(int i=0;i<7;i++){
        int y=72+i*28;
        uint32_t c=i%3==0?0xff932a:0x378df2;
        error_peg(57,y,c);error_peg(317,y,c);
    }
    /* Original, asset-independent launcher and polished ball silhouette. */
    disc(187,38,23,0x8c5422,256);
    disc(187,38,20,0xd99b42,256);
    disc(187,38,15,0x244d78,256);
    rect(181,38,13,22,0xe4ad54,256);
    rect(184,39,7,17,0x7e4d20,256);
    disc(187,69,5,0xfff2cc,256);
    ui_label("PEGO",187,82,3,0xffd37c);
    rect(73,112,229,139,0x07182c,256);
    rect_frame(73,112,229,139,0x976734,256);
    rect(75,114,225,24,invalid?0x86432a:0x244e78,256);
    error_label(invalid?"WRONG IPG":"NO IPG FOUND",187,119,2,0xffe0a0);
    if(invalid){
        error_label("THIS IS NOT A VALID PEGGLE IPG.",187,148,1,0xffffff);
        error_label("IT MAY BE WRONG OR DAMAGED.",187,161,1,0xffffff);
    }else{
        error_label("COPY YOUR ORIGINAL PEGGLE IPG",187,148,1,0xffffff);
        error_label("FROM YOUR OWN IPOD GAME.",187,161,1,0xffffff);
    }
    rect(81,178,213,30,0x1d3957,256);
    error_label("PEGGLE (V1.1).IPG",187,181,1,0xffd37c);
    error_label("SD CARD / .PEGO",187,194,1,0xffffff);
    error_label(invalid?"SEE PEGO.LOG FOR DETAILS.":"THEN START PEGO AGAIN.",187,220,1,0xffffff);
    error_label("CENTRE OR RETURN TO LEAVE",187,237,1,0xb4d7ff);
    /* Bucket and last few pegs echo the ordinary playfield. */
    rect(151,266,73,5,0x835324,256);
    rect(155,271,65,8,0xe1a74e,256);
    error_peg(123,264,0x42cb6e);error_peg(252,264,0xbe64e8);
    present(fb);present(fb);
}
static int ipg_exists(const char *path){
    FILE *f=fopen(path,"rb");if(!f)return 0;
    fclose(f);return 1;
}
static int show_ipg_error(int invalid){
    logf_("IPG startup: %s",invalid?"invalid or damaged":"missing");
    ipg_error_screen(invalid);
    while(!quit_asked()){
        int k,a,b,c;
        if(next_event(&k,&a,&b,&c) && k=='k' && a && (b==K_CENTRE || b==K_RETURN))break;
        sleep_us(20000);
    }
    return 1;
}
int game_main(void) {
    say_init();
    int exists=ipg_exists("Peggle (v1.1).ipg") || ipg_exists("Peggle.ipg");
    archive=zip_open("Peggle (v1.1).ipg");
    if(!archive) archive=zip_open("Peggle.ipg");
    if(!archive)return show_ipg_error(exists);
    unsigned n=0;
    uint8_t *bank=archive?zip_read(archive,"texturebank_en.dat",&n):0;
    atlas_ok=decode_atlas(atlas,bank,n);
    fever_ok=decode_sheet(fever,bank,n,"images/fever_en.png",256,256);
    menu_ok=decode_sheet(menu_bg,bank,n,"images/background.png",320,240);
    if(menu_ok)prepare_menu_view();
    bumper_ok=decode_sheet(bumper,bank,n,"images\\BumperA.png",150,10);
    portraits_ok=decode_sheet(portraits,bank,n,"images\\CharacterSelect.png",500,50);
    pole_ok=decode_sheet(pole_art,bank,n,"images\\pole.png",129,9);
    fish_ok=decode_sheet(fish_art,bank,n,"images\\fishbumper.png",96,23);
    spin_ok=decode_sheet(spin_art,bank,n,"images\\spinthing.png",102,8);
    treat_ok=decode_sheet(treat_art,bank,n,"images\\cobratreats.png",112,22);
    spin_full_ok=decode_sheet(spin_art_full,bank,n,"images/spin_en.png",256,512);
    claw_ok=decode_sheet(claw_art,bank,n,"images\\Claw.png",11,21);
    fire_ok=decode_sheet(fire_art,bank,n,"images/fireball.png",256,64);
    space_ok=decode_sheet(space_art,bank,n,"images/space.png",64,128);
    ribbon_ok=decode_sheet(ribbon_art,bank,n,"images\\blueribbon_en.png",152,182);
    badge_ok=decode_sheet(badge_art,bank,n,"images\\masterbadge_en.png",151,151);
    font_ok=decode_sheet(small_font,bank,n,"images/SmallFont_en.png",145,220);
    score_ok=decode_sheet(score_font,bank,n,"images\\scorefont.png",198,28);
    ui_ok=decode_sheet(ui_art,bank,n,"images/ui_en.png",512,128);
    prepare_home_buttons();
    thumb_ok=decode_sheet(thumbnails,bank,n,"images\\thumbnails_565.png",512,378);
    locked_ok=decode_sheet(locked_art,bank,n,"images\\Locked_en.png",50,50);
    master_stage_ok=decode_sheet(master_stage,bank,n,"images\\masterstage_565_en.png",142,110);
    for(int i=0;i<10;i++){
        char name[64];snprintf(name,sizeof name,"images\\feature_%s.png",feature_name[i]);
        feature_ok[i]=decode_sheet(feature[i],bank,n,name,130,130);
    }
    logf_("Original menu: thumbnails=%d lock=%d master stage=%d",thumb_ok,locked_ok,master_stage_ok);
    free(bank);
    n=0;bank=archive?zip_read(archive,"_base.lev",&n):0;
    int dev_ok=decode_devices(&devices,bank,n);free(bank);logf_("Original base devices: %s",dev_ok?"ready":"fallback");
    n=0;bank=archive?zip_read(archive,"stages_en.cfg",&n):0;
    int ok=catalog_parse(&catalog,bank,n);free(bank);
    ok=ok && catalog.count==CATALOG_MAX && load_stage(0);
    if(!ok) {
        zip_close(archive);archive=0;
        return show_ipg_error(1);
    }
    n=0;bank=zip_read(archive,"soundbank.dat",&n);
    sound_ok=audio_decode(&audio,bank,n);free(bank);
    logf_("Original effects: %s",sound_ok?"ready":"unavailable");
    n=0;bank=zip_read(archive,"trophy_en.cfg",&n);
    challenge_ok=challenge_parse(&challenges,&catalog,bank,n) && challenges.count==CHALLENGE_MAX;free(bank);
    challenge_load(challenge_done,"challenges.txt");
    logf_("Original challenges: %d",challenge_ok?challenges.count:0);
    load_audio_settings();load_best();unlocked=progress_load("progress.txt");completed=unlocked==STAGE_COUNT;
    records_load(&records,"levels.txt");checkpoint_ready=checkpoint_load(&checkpoint,"resume.dat") && checkpoint.stage<=unlocked;
    FILE *wheel_file=fopen("/mnt/data/config.ini","r");
    wheel_pct=wheel_config(wheel_file);if(wheel_file)fclose(wheel_file);
    logf_("Q2 Pod wheel sensitivity: %d%%",wheel_pct);
    game_mode=mode_pick=0;selection=clampi(unlocked,0,STAGE_COUNT-1);selecting=4;
    uint64_t last=now_us(),acc=0,frame=0;profile_start=last;
    int dirty=1,exit=0;
    while(!quit_asked() && !exit) {
        int k,a,b,c;
        while(next_event(&k,&a,&b,&c)) {
            if(k=='k' && a)wheel_reset(&menu_wheel);
            if(selecting==8){
                int limit=checkpoint_ready?1:0;
                if(k=='k' && a && b==K_RETURN){selecting=4;wheel_reset(&menu_wheel);dirty=1;continue;}
                if(k=='k' && a && b==K_PREV)more_pick=clampi(more_pick-1,0,limit);
                if(k=='k' && a && b==K_NEXT)more_pick=clampi(more_pick+1,0,limit);
                if(k=='w'){
                    more_pick=clampi(more_pick+wheel_delta(a,limit+1),0,limit);
                }
                if(k=='k' && a && b==K_CENTRE){
                    if(checkpoint_ready && more_pick==0){
                        if(resume_adventure())acc=0;
                        else more_pick=0;
                    }else{selecting=7;audio_pick=0;wheel_reset(&menu_wheel);}
                }
                dirty=1;continue;
            }
            if(selecting==7){
                if(k=='k' && a && b==K_RETURN){save_audio_settings();selecting=8;wheel_reset(&menu_wheel);dirty=1;continue;}
                if(k=='w'){
                    audio_pick=clampi(audio_pick+wheel_delta(a,3),0,2);
                }
                if(k=='k' && a && (b==K_PREV || b==K_NEXT)){
                    int step=b==K_PREV?-10:10;
                    if(audio_pick==0){music_volume=clampi(music_volume+step,0,100);snd_music_volume(music_volume);}
                    else if(audio_pick==1){effects_volume=clampi(effects_volume+step,0,100);cue(CUE_HIT);}
                    else music_enabled=!music_enabled;
                }
                if(k=='k' && a && b==K_CENTRE){if(audio_pick==2)music_enabled=!music_enabled;else if(audio_pick==1)cue(CUE_HIT);else {music_enabled=!music_enabled;}}
                dirty=1;continue;
            }
            if(selecting==6){
                if(k=='k' && a && b==K_RETURN){selecting=2;dirty=1;continue;}
                if(k=='k' && a && b==K_PREV)duel_opponent=(duel_opponent+9)%10;
                if(k=='k' && a && b==K_NEXT)duel_opponent=(duel_opponent+1)%10;
                if(k=='w'){
                    int opt=duel_local?4:duel_difficulty+1;
                    opt=clampi(opt+wheel_delta(a,5),0,4);
                    duel_local=opt==4;duel_difficulty=duel_local?0:opt-1;
                }
                if(k=='k' && a && b==K_CENTRE && load_stage(selection)){selecting=0;paused=0;start_music();acc=0;}
                dirty=1;continue;
            }
            if(selecting==4 || selecting==5) {
                int home=selecting==4,limit=home?4:challenges.count-1;
                int *pick=home?&mode_pick:&challenge_pick;
                if(k=='k' && a && b==K_RETURN){if(home){exit=1;break;}selecting=4;dirty=1;continue;}
                if(k=='k' && a && b==K_PREV)*pick=clampi(*pick-1,0,limit);
                if(k=='k' && a && b==K_NEXT)*pick=clampi(*pick+1,0,limit);
                if(k=='w'){
                    *pick=clampi(*pick+wheel_delta(a,limit+1),0,limit);
                }
                if(k=='k' && a && b==K_CENTRE){
                    if(home && mode_pick==4){selecting=8;more_pick=0;wheel_reset(&menu_wheel);dirty=1;continue;}
                    if(home && (mode_pick!=2 || challenge_ok) && (mode_pick!=3 || unlocked>=5)){
                        game_mode=mode_pick;selecting=game_mode==2?5:1;wheel_reset(&menu_wheel);
                        if(game_mode==3)selection=clampi(selection,0,unlocked-1);
                    }else if(!home && challenge_available()){
                        if(challenges.entry[challenge_pick].level[0]==-3){picking=1;selecting=1;selection=clampi(unlocked,0,STAGE_COUNT-1);wheel_reset(&menu_wheel);}
                        else begin_challenge(-1);
                    }
                }
                dirty=1;continue;
            }
            if(selecting==3) {
                if(k=='k' && a && b==K_RETURN){selecting=1;selection=stage;}
                if(k=='k' && a && b==K_CENTRE){selecting=0;paused=0;start_music();acc=0;}
                dirty=1;continue;
            }
            if(selecting==2) {
                if(k=='k' && a && b==K_RETURN){selecting=game_mode==2?5:1;dirty=1;continue;}
                if(k=='k' && a && b==K_PREV)chosen_master=(chosen_master+master_limit())%(master_limit()+1);
                if(k=='k' && a && b==K_NEXT)chosen_master=(chosen_master+1)%(master_limit()+1);
                if(k=='t' && a=='d' && c>=212 && c<=250 && b>=7 && b<=367)
                    chosen_master=clampi((b-7)/36,0,master_limit());
                if(k=='w') {
                    chosen_master=((chosen_master+wheel_delta(a,master_limit()+1))%(master_limit()+1)+master_limit()+1)%(master_limit()+1);
                }
                if(k=='k' && a && b==K_CENTRE) {
                    if(game_mode==3){selecting=6;wheel_reset(&menu_wheel);dirty=1;continue;}
                    if(load_stage(selection)){selecting=!game_mode && catalog.level[stage].tip[0]?3:0;paused=0;if(!selecting)start_music();acc=0;}
                    else {logf_("Unable to load stage %d",selection+1);selecting=game_mode==2?5:1;}
                }
                dirty=1;continue;
            }
            if(selecting) {
                if(k=='k' && a && b==K_RETURN) {selecting=picking?5:4;picking=0;dirty=1;continue;}
                if(k=='w') {
                    selection=clampi(selection+wheel_delta(a,catalog.count),0,catalog.count-1);
                }
                if(k=='k' && a && b==K_PREV) selection=clampi(selection-1,0,catalog.count-1);
                if(k=='k' && a && b==K_NEXT) selection=clampi(selection+1,0,catalog.count-1);
                if(k=='t' && a=='d' && c>=190 && c<=248 && b>=10 && b<=365) {
                    int first=selection;
                    while(first>0 && catalog.level[first-1].chapter==catalog.level[selection].chapter)first--;
                    int pick=first+clampi((b-7)/72,0,4);
                    if(pick<catalog.count && catalog.level[pick].chapter==catalog.level[selection].chapter)selection=pick;
                }
                if(k=='k' && a && b==K_PLAY) music_enabled=!music_enabled;
                if(k=='k' && a && b==K_CENTRE && selection<=unlocked && selection<STAGE_COUNT && (game_mode!=3 || selection<unlocked)) {
                    if(picking){begin_challenge(selection);dirty=1;continue;}
                    if(game_mode || catalog.level[selection].chapter>=10){chosen_master=clampi(chosen_master,0,master_limit());selecting=2;wheel_reset(&menu_wheel);dirty=1;continue;}
                    if(!load_stage(selection)) {logf_("Unable to load stage %d",selection+1);dirty=1;continue;}
                    selecting=catalog.level[stage].tip[0]?3:0;paused=0;if(!selecting)start_music();acc=0;
                }
                dirty=1;continue;
            }
            if(k=='k' && a && b==K_RETURN) {search_kind=0;save_checkpoint();adventure_active=0;save_best();snd_music_stop();selecting=game_mode==2?5:1;selection=stage;dirty=1;break;}
            if(k=='k' && a && b==K_PLAY && !g.outcome) {paused=!paused;game_flip(&g,0);if(paused)save_checkpoint();snd_music_pause(paused||!game_goal_left(&g));dirty=1;continue;}
            if(k=='k' && !a && b==K_CENTRE)game_flip(&g,0);
            if(k=='k' && a && b==K_CENTRE) {
                if(paused) {paused=0;game_flip(&g,0);snd_music_pause(!game_goal_left(&g));}
                else if(g.outcome>0 && now_us()-won_at<1800000) {continue;}
                else if(g.outcome) {
                    if(game_mode==2){
                        if(g.outcome>0 && challenge_next){
                            challenge_total+=duel_enabled?duel.player[0].score:g.score;
                            if(duel_enabled)duel_cpu_total+=duel.player[1].score;
                            challenge_step++;challenge_next=0;
                            if(load_stage(challenge_levels[challenge_step])){start_music();acc=0;}
                            else {selecting=5;snd_music_stop();}
                        }else if(g.outcome>0){selecting=5;snd_music_stop();}
                        else {
                            challenge_step=challenge_total=challenge_next=duel_cpu_total=0;
                            if(load_stage(challenge_levels[0])){start_music();acc=0;}
                            else {selecting=5;snd_music_stop();}
                        }
                    }else if(g.outcome>0 && !game_mode && stage+1<STAGE_COUNT) {
                        if(catalog.level[stage+1].chapter>=10){selection=stage+1;selecting=2;snd_music_stop();dirty=1;continue;}
                        if(!load_stage(stage+1)) {message("PEGO","Next level unsupported. Check pego.log.");sleep_us(2000000);exit=1;}
                        else if(catalog.level[stage].tip[0]){selecting=3;snd_music_stop();}
                        else start_music();
                    } else if(g.outcome>0){selecting=game_mode==2?5:1;selection=stage;snd_music_stop();}
                    else if(duel_enabled){if(load_stage(stage))start_music();else selecting=1;}
                    else {game_reset(&g);reset_fx();begin_attempt();snd_music_pause(0);}
                }
                else if(search_kind || (duel_enabled && duel.active && !duel.local)){continue;}
                else if(g.spin_timer>0)g.spin_timer=0;
                else if(g.flying){if(g.flippers && !g.flip_down)cue(CUE_FLIP);game_flip(&g,1);}
                else request_shot();
                dirty=1;
            }
            if(!paused && !search_kind && !g.flying && !g.outcome && (!duel_enabled || !duel.active || duel.local)) {
                if(k=='w') g.angle=clampf(g.angle+wheel_aim(a,wheel_pct),-1.36f,1.36f);
                if(k=='k' && a && b==K_PREV) g.angle=clampf(g.angle-0.035f,-1.36f,1.36f);
                if(k=='k' && a && b==K_NEXT) g.angle=clampf(g.angle+0.035f,-1.36f,1.36f);
                if(k=='t' && (a=='d'||a=='m') && c>60 && b>=LEFT && b<RIGHT && c<BOTTOM)
                    g.angle=clampf(fatan2(b-SHOOT_X,c-SHOOT_Y),-1.36f,1.36f);
            }
        }
        uint64_t now=now_us(),delta=now-last;last=now;
        if(delta>100000) delta=100000;
        if(!selecting && !paused && !g.outcome) {
            if(duel_enabled && duel.active && !duel.local){
                if(!search_kind && !g.flying && now>=cpu_at){
                    aim_search_begin(&aim_search,&g,duel.difficulty,duel.seed++);search_kind=1;dirty=1;
                }
                if(g.flying && g.flippers)game_flip(&g,((int)(g.elapsed*5)&1)==0);
            }
            if(search_kind){
                /* Freeze the source board so a candidate is evaluated at
                 * exactly the pose used by the eventual shot. */
                uint64_t begin=now_us();
                int done=aim_search_step(&aim_search,&g,32);
                search_us+=now_us()-begin;search_slices++;
                if(done){
                    int kind=search_kind;float chosen=aim_search.best;search_kind=0;
                    if(kind==1){g.angle=chosen;request_shot();logf_("Duel CPU shot");}
                    else launch_chosen(chosen);
                    dirty=1;
                }
                acc=0;
            }else acc+=delta;
            uint64_t sim_begin=now_us();
            while(acc>=8333) {
                int orange=g.orange,goal=game_goal_left(&g),balls=g.balls,flying=g.flying,power=g.power_hits;
                int rim=g.rim_hit,hot=g.hot_hit,spooky=g.spooky,oldscore=g.score;unsigned style_mask=g.style_mask;
                game_tick(&g,1.0f/120);acc-=8333;profile_ticks++;
                int fresh=tick_fx(1.0f/120);
                if(g.orange<orange)cue(CUE_ORANGE);
                if(goal && !game_goal_left(&g)){snd_music_pause(1);cue(CUE_ODE);fever_fx=1.3f;}
                else if(fresh)cue(goal?CUE_HIT:CUE_FEVER_HIT);
                if(!rim && g.rim_hit)cue(CUE_RIM);
                if(!hot && g.hot_hit)cue(CUE_FIRE_BOUNCE);
                if(spooky>g.spooky && g.flying)cue(CUE_SPOOKY_RETURN);
                if(g.style_mask&~style_mask)cue(CUE_STYLE);
                if(flying && !g.flying){if(!g.remaining && !g.duel){cue(CUE_ULTRA);cue(CUE_FIREWORKS);}if(g.duel && g.score<oldscore)cue(CUE_PENALTY);}
                if(g.power_hits>power){power_fx=.8f;fx_power=g.last_power;if(g.master==7)cue(CUE_SPIN);if(g.last_power>=0 && g.last_power<10 && g.last_power!=7)cue(power_cue[g.last_power]);}
                if(g.balls>balls) cue(CUE_FREE);
                if(flying && !g.flying && duel_enabled){
                    int finished=duel_after_shot(&duel,&g);
                    cpu_at=now+650000;dirty=1;logf_("Duel turn: %d, finished=%d",duel.active,finished);
                    if(!finished)continue;
                    if(game_mode==2){
                        const Challenge *c=&challenges.entry[challenge_pick];
                        int result=duel_series_result(challenge_step,c->count,!c->score_reset,challenge_total,duel_cpu_total,duel.player[0].score,duel.player[1].score);
                        challenge_next=result==1;g.outcome=result>0?1:-1;
                    }
                }
                if(flying && !g.flying && !game_mode){
                    if(g.outcome){if(g.outcome>0){record_clear(&records,stage,g.score,!g.remaining);persist_records();}clear_checkpoint();}
                    else save_checkpoint();
                }
                if(flying && !g.flying && g.outcome) {
                    if(game_mode==2 && !duel_enabled){
                        int result=challenge_result(&challenges.entry[challenge_pick],challenge_step,challenge_total,g.score,g.outcome);
                        challenge_next=result==1;g.outcome=result>0?1:-1;
                    }
                    if(g.outcome>0) {
                        won_at=now_us();
                        if(game_mode==2 && !challenge_next){
                            challenge_done[challenges.entry[challenge_pick].id]='1';
                            if(!challenge_save(challenge_done,"challenges.txt","challenges.tmp"))logf_("Unable to save challenge");
                        }
                        if(!game_mode && stage+1>unlocked) {
                            unlocked=stage+1;completed=unlocked==STAGE_COUNT;
                            if(!progress_save("progress.txt","progress.tmp",unlocked)) logf_("Unable to save progress");
                        }
                    }
                    cue(g.outcome>0?CUE_WIN:CUE_LOSE);
                }
            }
            sim_us+=now_us()-sim_begin;
            if(g.outcome) {save_best();dirty=1;}
        } else acc=0;
        if(selecting) {if(dirty) {if(selecting==8)draw_more();else if(selecting==7)draw_audio();else if(selecting==6)draw_opponent();else if(selecting==5)draw_challenge();else if(selecting==4)draw_home();else if(selecting==3)draw_tip();else if(selecting==2)draw_master();else draw_select();dirty=0;}}
        else if(dirty || (!paused && (!g.outcome || (g.outcome>0 && now-frame>=FRAME_US && frame<won_at+1850000)) && now-frame>=FRAME_US)) {
            uint64_t begin=now_us();draw();uint64_t took=now_us()-begin;draw_us+=took;if(took>draw_max)draw_max=took;profile_frames++;
            /* Keep a steady cadence; resynchronise only after a long stall. */
            frame=now-frame<2*FRAME_US?frame+FRAME_US:now;dirty=0;
        }
        if((paused || g.outcome) && !selecting)sleep_us(12000);
        else if(selecting)sleep_us(4000);
        else {
            /* Wake for the next frame rather than overshooting it by up to 4 ms. */
            uint64_t due=frame+FRAME_US,t=now_us();
            sleep_us(due>t+4000?4000:due>t+500?(unsigned)(due-t):500);
        }
    }
    logf_("Profile: elapsed_ms=%u frames=%u draw_avg_us=%u draw_max_us=%u ticks=%u sim_avg_us=%u search_slices=%u search_ms=%u game_bytes=%u brick_cache_bytes=%u",
          (unsigned)((now_us()-profile_start)/1000),profile_frames,(unsigned)(draw_us/(profile_frames?profile_frames:1)),(unsigned)draw_max,
          profile_ticks,(unsigned)(sim_us/(profile_ticks?profile_ticks:1)),search_slices,(unsigned)(search_us/1000),(unsigned)sizeof g,(unsigned)sizeof brick_cache);
    save_checkpoint();save_audio_settings();save_best();snd_music_stop();snd_stop_all();snd_shutdown();audio_free(&audio);zip_close(archive);return 0;
}

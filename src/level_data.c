/* SPDX-License-Identifier: GPL-3.0-only
 * Versioned level serialization informed by PeggleEdit, copyright Ted John
 * 2010-2011 and contributors, GPL-3.0-or-later. See docs/LEVEL_FORMAT.md.
 * This implementation is independent C code for the iPod archive wrapper. */
#include "level_data.h"
#include <string.h>

typedef struct { const uint8_t *p,*end; LevelData *l; int error; } Reader;
static unsigned take(Reader *r,unsigned n) {
    if(r->error || n>(unsigned)(r->end-r->p) || n>4) {r->error=1;return 0;}
    unsigned v=0;for(unsigned i=0;i<n;i++)v|=(unsigned)*r->p++<<(8*i);return v;
}
static int signed16(Reader *r) {unsigned v=take(r,2);return (int)v-(v>=32768?65536:0);}
static float number(Reader *r) {uint32_t v=take(r,4);float f;memcpy(&f,&v,4);return f;}
static LevelPoint point(Reader *r) {LevelPoint p;p.x=number(r);p.y=number(r);return p;}
static int bit(unsigned f,unsigned n) {return (f>>n)&1u;}
static void string(Reader *r,char *out,unsigned cap) {
    unsigned n=take(r,2);
    if(r->error || n>(unsigned)(r->end-r->p) || n>=cap) {r->error=1;return;}
    memcpy(out,r->p,n);out[n]=0;r->p+=n;
}
int level_mover_index(const LevelData *l,int id) {
    for(int i=0;i<l->movers;i++)if(l->mover[i].id==id)return i;
    return -1;
}
int level_object_index(const LevelData *l,int id) {
    for(int i=0;i<l->objects;i++)if(l->object[i].id==id)return i;
    return -1;
}
static int mover(Reader *r,int depth) {
    unsigned code=take(r,4);
    if(r->error || depth>=8) {r->error=1;return 0;}
    if(code==0) {r->l->next_id++;return 0;}
    if(code!=1) {if(code>1024)r->error=1;return (int)code;}
    if(r->l->movers>=LEVEL_MOVERS) {r->error=1;return 0;}
    LevelMover *m=&r->l->mover[r->l->movers++];m->id=r->l->next_id++;
    unsigned mode=take(r,1);m->mode=(int)mode-(mode>=128?256:0);
    m->anchor=point(r);m->period=signed16(r);unsigned f=m->flags=take(r,2);
    if(bit(f,0))m->offset=signed16(r);
    if(bit(f,1))m->radius=signed16(r);
    if(bit(f,2))m->phase=number(r);
    if(bit(f,3))m->path_angle=number(r);
    if(bit(f,4))m->radius2=signed16(r);
    if(bit(f,5))m->pause1=signed16(r);
    if(bit(f,6))m->pause2=signed16(r);
    if(bit(f,7))m->phase1=(int)take(r,1);
    if(bit(f,8))m->phase2=(int)take(r,1);
    if(bit(f,9))m->post_delay=number(r);
    if(bit(f,10))m->max_angle=number(r);
    if(bit(f,11))m->current_angle=number(r);
    if(bit(f,14))m->rotation=number(r);
    if(bit(f,12)) {m->parent_last=point(r);m->parent=mover(r,depth+1);}
    if(bit(f,13))m->current=point(r);
    return m->id;
}
static int entry(Reader *r,int top,int depth) {
    unsigned code=take(r,4);
    if(r->error || depth>=8) {r->error=1;return 0;}
    if(code!=1) {if(code>1024)r->error=1;else r->l->refs++;return (int)code;}
    if(r->l->objects>=LEVEL_OBJECTS) {r->error=1;return 0;}
    LevelObject *o=&r->l->object[r->l->objects++];o->id=r->l->next_id++;o->top=top;
    o->kind=(int)take(r,4);unsigned f=o->flags=take(r,r->l->version<15?3:4);
    if(bit(f,0))o->rolly=number(r);
    if(bit(f,1))o->bouncy=number(r);
    if(bit(f,4))take(r,4);
    if(bit(f,8))take(r,4);
    if(bit(f,9))take(r,4);
    if(bit(f,10))string(r,o->image,sizeof o->image);
    if(bit(f,11))number(r);
    if(bit(f,12))number(r);
    if(bit(f,13))number(r);
    if(bit(f,16))take(r,4);
    if(bit(f,17))string(r,o->name,sizeof o->name);
    if(bit(f,18))take(r,4);
    if(bit(f,19))take(r,1);
    if(bit(f,21))string(r,o->logic,sizeof o->logic);
    if(bit(f,23))number(r);
    if(bit(f,26))o->subid=(int)take(r,4);
    if(bit(f,27))o->flipper=(int)take(r,1);
    if(bit(f,2)) {
        o->peg=(int)take(r,1);unsigned pf=take(r,1);o->pegflags=(int)pf;
        if(bit(pf,2))take(r,4);
        if(bit(pf,4))take(r,4);
        if(bit(pf,5))take(r,1);
        if(bit(pf,7))take(r,1);
    }
    if(bit(f,3))o->mover=mover(r,0);
    unsigned a=o->poly_flags=take(r,1);
    switch(o->kind) {
    case 2:
        o->count=2;o->points[0]=point(r);o->points[1]=point(r);
        if(bit(a,0))o->velocity.x=number(r);
        if(bit(a,1))o->velocity.y=number(r);
        break;
    case 5:
        if(r->l->version>=0x52)take(r,1);
        if(bit(a,1)) {o->has_pos=1;o->pos=point(r);}
        o->radius=number(r);break;
    case 3:case 6: {
        unsigned b=o->poly_flags_b=r->l->version>=0x23?take(r,1):0;
        if(bit(a,2))o->poly_rotation=number(r);
        if(bit(a,3))number(r);
        if(bit(a,5))number(r);
        if(bit(a,1))take(r,1);
        if(bit(a,4)) {o->has_pos=1;o->pos=point(r);}
        if(o->kind==3) {
            unsigned n=take(r,4);if(n>LEVEL_POINTS) {r->error=1;return 0;}
            o->count=(int)n;for(unsigned i=0;i<n;i++)o->points[i]=point(r);
        }
        if(bit(b,0))take(r,1);
        if(bit(b,1))take(r,4);
        if(bit(b,2))take(r,2);
        if(o->kind==6) {
            unsigned c=o->shape_flags=take(r,2);o->thickness=20;
            if(bit(c,8))o->pivot_x=number(r);
            if(bit(c,9))o->pivot_y=number(r);
            if(bit(c,2))o->shape=(int)take(r,1);
            if(bit(c,3))o->curvepoints=(int)take(r,1)+2;
            if(bit(c,5))o->left_angle=number(r);
            if(bit(c,6)) {o->right_angle=number(r);o->right_angle2=number(r);}
            if(bit(c,4))o->sweep=number(r);
            if(bit(c,7))o->thickness=number(r);
            o->radius=number(r);o->rotation=number(r);o->indices=take(r,4);
        }
        break; }
    case 8:
        o->w=(int)take(r,4);o->h=(int)take(r,4);
        if(bit(a,1))take(r,2);
        if(bit(a,3))o->portal_score=(int)take(r,4);
        if(bit(a,5))o->out_delay=(int)take(r,4);
        if(bit(a,4))o->dest=entry(r,0,depth+1);
        if(bit(a,2)) {o->has_pos=1;o->pos=point(r);}
        if(bit(a,6))o->velocity=point(r);
        break;
    default:r->error=1;
    }
    return o->id;
}
int level_decode(LevelData *out,const uint8_t *data,unsigned len) {
    if(!out || !data || len<27 || len>65536)return 0;
    memset(out,0,sizeof *out);Reader r={data+18,data+len,out,0};
    out->version=take(&r,4);take(&r,1);unsigned n=take(&r,4);
    if(!out->version || out->version>0x52 || !n || n>LEVEL_OBJECTS)return 0;
    out->declared=(int)n;out->next_id=3;
    for(unsigned i=0;i<n && !r.error;i++)entry(&r,1,0);
    if(r.error || r.p!=r.end)return 0;
    for(int i=0;i<out->objects;i++) {
        LevelObject *o=&out->object[i];
        if(o->peg<0 || o->peg>4 || (o->mover && level_mover_index(out,o->mover)<0) || (o->dest && level_object_index(out,o->dest)<0)) return 0;
    }
    for(int i=0;i<out->movers;i++) {
        LevelMover *m=&out->mover[i];if(m->parent && level_mover_index(out,m->parent)<0)return 0;
    }
    return 1;
}

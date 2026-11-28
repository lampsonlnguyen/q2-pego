/* SPDX-License-Identifier: GPL-3.0-only */
#include "audio.h"
#include <stdlib.h>
#include <string.h>
static const char *names[CUE_COUNT]={"audio/cannonshot.wav","audio/peghit.wav","audio/pegpop.wav","audio/freeball2.wav","audio/powerup_guide.wav","audio/extremefever2.wav","audio/aah.wav","audio/powerup_multiball.wav","audio/powerup_pyramid.wav","audio/powerup_spaceblast.wav","audio/powerup_flippers_4.wav","audio/powerup_spooky1.wav","audio/powerup_flowerp2.wav","audio/powerup_luckyspin.wav","audio/powerup_fireball3.wav","audio/powerup_zen3.wav","audio/flipperup.wav","audio/ode2joy.wav","audio/gapbonus1.wav","audio/xbump_mod2.wav","audio/fireballshoot.wav","audio/fireballbounce.wav","audio/powerup_spooky2.wav","audio/feverhit.wav","audio/ultra2.wav","audio/penalty.wav","audio/fireworks2.wav"};
static unsigned le32a(const uint8_t *p) {
    return (unsigned)p[0]|(unsigned)p[1]<<8|(unsigned)p[2]<<16|(unsigned)p[3]<<24;
}
void audio_free(Audio *a) {
    for(int i=0;i<CUE_COUNT;i++) free(a->storage[i]);
    memset(a,0,sizeof *a);
}
/* 64 records of 113 bytes; raw signed LE16 PCM follows in directory order.
 * Convert only selected effects to the upstream mixer's unsigned mono format. */
int audio_decode(Audio *a,const uint8_t *data,unsigned len) {
    memset(a,0,sizeof *a);
    if(!data || len<7232) return 0;
    unsigned off=7232;
    for(unsigned i=0;i<64;i++) {
        const uint8_t *p=data+i*113;
        unsigned n=le32a(p+90);
        if(!p[0]) {if(n) goto fail;continue;}
        if(!n || n>len-off || !memchr(p,0,90)) goto fail;
        unsigned channels=p[108],rate=le32a(p+109);
        if(p[107]!=16 || channels<1 || channels>2 || rate<8000 || rate>48000 || n%(2*channels)) goto fail;
        for(int k=0;k<CUE_COUNT;k++) if(!strcmp((const char *)p,names[k])) {
            if(a->storage[k]) goto fail;
            unsigned frames=n/(2*channels);
            uint8_t *out=malloc(frames);
            if(!out) goto fail;
            a->storage[k]=out;
            for(unsigned j=0;j<frames;j++) {
                int v=0;
                for(unsigned c=0;c<channels;c++) {
                    const uint8_t *s=data+off+(j*channels+c)*2;
                    unsigned u=s[0]|(unsigned)s[1]<<8;
                    v+=(int)u-(u>=32768?65536:0);
                }
                out[j]=(uint8_t)((v/(int)channels+32768)/256);
            }
            a->cue[k]=(Sound){out,frames,rate};
        }
        off+=n;
    }
    if(off!=len) goto fail;
    for(int k=0;k<=CUE_ODE;k++) if(!a->storage[k]) goto fail;
    return 1;
fail:
    audio_free(a);return 0;
}

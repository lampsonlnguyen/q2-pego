"""Adapt the pinned open-source Zuma Q2 platform, preserving upstream notices."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
out=Path(sys.argv[2])
out.mkdir(parents=True,exist_ok=True)
for name in ("ps.h","gfx.c","zip.c","q2.c","sound.c"):
    s=(root/"src"/name).read_text()
    if name=="q2.c":
        s=s.replace(".zuma",".pego").replace("q2-zuma","q2-pego").replace("zuma.log","pego.log").replace('printf("zuma %s:', 'printf("pego %s:').replace('#define VERSION "1.1"','#define VERSION "1.1.0"').replace("#define MIN_AVAIL_MB 24","#define MIN_AVAIL_MB 8")
        # Keep upstream ALSA start and shutdown; game effects use static PCM storage.
        s=s.replace('if (!input_open()) fprintf(stderr, "No input socket at %s (errno %d)\\n", INPUT_SOCK, errno);','if (!input_open()) { cleanup(); return 1; }')
    if name=="sound.c":
        s=s.replace('#include "ps.h"', '#include "ps.h"\n#include "music.h"')
        s=s.replace('static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;', '''static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static MusicStream music;
static int music_paused, music_volume=75;
void snd_music_volume(int percent) {
    pthread_mutex_lock(&lock);
    music_volume=percent<0?0:percent>100?100:percent;
    pthread_mutex_unlock(&lock);
}
int snd_music_start(const char *path) {
    if (!snd.running) return 0;
    pthread_mutex_lock(&lock);
    int ok=music_open(&music,path);
    music_paused=0;
    pthread_mutex_unlock(&lock);
    return ok;
}
void snd_music_pause(int pause) {
    pthread_mutex_lock(&lock);
    music_paused=pause;
    pthread_mutex_unlock(&lock);
}
void snd_music_stop(void) {
    pthread_mutex_lock(&lock);
    music_close(&music);
    pthread_mutex_unlock(&lock);
}''')
        s=s.replace('    memset(acc, 0, sizeof acc);', '''    memset(acc, 0, sizeof acc);
    if (!music_paused && music.file) {
        /* RATE is 44100; each 22050 Hz input sample spans two stereo frames. */
        for (unsigned f=0; f<frames; f+=2) {
            int sample=music_sample(&music)*128*music_volume/100;
            acc[2*f]=acc[2*f+1]=sample;
            if (f+1<frames) acc[2*f+2]=acc[2*f+3]=sample;
        }
    }''')
    if name=="zip.c":
        s=s.replace("    long tail = size < 65557 ? size : 65557;","    if (size < 22) { fclose(f); return 0; }\n    long tail = size < 65557 ? size : 65557;")
        s=s.replace("    if ((long)doff + (long)dsize > size) goto out;","    if (dsize > 1024 * 1024 || doff > (unsigned long)size || dsize > (unsigned long)size - doff) goto out;")
        s=s.replace("    z->e = calloc(count ? count : 1, sizeof *z->e);","    if (!z) { free(d); goto out; }\n    z->e = calloc(count ? count : 1, sizeof *z->e);\n    if (!z->e) { free(z); z = 0; free(d); goto out; }")
        s=s.replace("    uint8_t h[30];","    if (e->csize > 8u * 1024 * 1024 || e->usize > 8u * 1024 * 1024 || (e->method == 0 && e->csize != e->usize)) return 0;\n    uint8_t h[30];")
    (out/name).write_text(s)
# Saves are flushed to the card (src/save_file.h), so the libc stub needs two more functions.
s=(root/"sysroot/stubs/gen.py").read_text()
assert s.count("ftell fwrite\n")==1
(out/"stubs.py").write_text(s.replace("ftell fwrite\n","ftell fwrite fileno fsync strspn\n"))

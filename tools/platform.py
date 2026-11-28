"""Adapt the pinned open-source Zuma Q2 platform, preserving upstream notices."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
out=Path(sys.argv[2])
out.mkdir(parents=True,exist_ok=True)
for name in ("ps.h","gfx.c","zip.c","q2.c"):
    s=(root/"src"/name).read_text()
    if name=="q2.c":
        s=s.replace(".zuma",".pego").replace("q2-zuma","q2-pego").replace("zuma.log","pego.log").replace('printf("zuma %s:', 'printf("pego %s:').replace('#define VERSION "1.1"','#define VERSION "0.2.0-alpha"').replace("#define MIN_AVAIL_MB 24","#define MIN_AVAIL_MB 8")
        s=s.replace("    snd_shutdown();","").replace("    snd_start(argc > 1 ? argv[1] : 0, argc > 2 ? argv[2] : 0);","")
        s=s.replace('if (!input_open()) fprintf(stderr, "No input socket at %s (errno %d)\\n", INPUT_SOCK, errno);','if (!input_open()) { cleanup(); return 1; }')
    if name=="zip.c":
        s=s.replace("    long tail = size < 65557 ? size : 65557;","    if (size < 22) { fclose(f); return 0; }\n    long tail = size < 65557 ? size : 65557;")
        s=s.replace("    if ((long)doff + (long)dsize > size) goto out;","    if (dsize > 1024 * 1024 || doff > (unsigned long)size || dsize > (unsigned long)size - doff) goto out;")
        s=s.replace("    z->e = calloc(count ? count : 1, sizeof *z->e);","    if (!z) { free(d); goto out; }\n    z->e = calloc(count ? count : 1, sizeof *z->e);\n    if (!z->e) { free(z); z = 0; free(d); goto out; }")
        s=s.replace("    uint8_t h[30];","    if (e->csize > 8u * 1024 * 1024 || e->usize > 8u * 1024 * 1024 || (e->method == 0 && e->csize != e->usize)) return 0;\n    uint8_t h[30];")
    (out/name).write_text(s)

/* SPDX-License-Identifier: GPL-2.0-or-later
 * See say.h. */
#include "say.h"

#include <stdlib.h>

void say_init(void) {
    const char *data = getenv("Q2_LANG_DATA");   /* for tests */
    q2l_init(data && *data ? data : "/mnt/data", "lang");
}

typedef struct { uint32_t *fb; int w, h, by; uint32_t rgb; } Ink;

static void put(void *context, int x, int y, unsigned alpha) {
    const Ink *ink = context;
    x += ink->by, y += ink->by;
    if (x < 0 || y < 0 || x >= ink->w || y >= ink->h) return;
    uint32_t *p = ink->fb + y * ink->w + x, under = *p, out = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        unsigned a = under >> shift & 255, b = ink->rgb >> shift & 255;
        out |= (a * (255 - alpha) + b * alpha + 127) / 255 << shift;
    }
    *p = (under & 0xff000000u) | out;
}

int say(uint32_t *fb, int w, int h, const char *s, int cx, int y, int slot, int width, uint32_t rgb, uint32_t shadow) {
    if (!q2l_on() || !fb || !s) return 0;
    s = q2l_text(s);
    int size = q2l_fit(s, slot, width), wide = q2l_width(s, size);
    int left = cx - wide / 2, right = cx + (width + 1) / 2;
    if (left < cx - width / 2) left = cx - width / 2;   /* too long at the smallest: its start is what shows */
    Ink ink = {fb, w, h, 1, shadow};
    if (shadow != 0xffffffffu) q2l_draw(s, size, slot, left, y, right, put, &ink);
    ink.by = 0, ink.rgb = rgb;
    q2l_draw(s, size, slot, left, y, right, put, &ink);
    return wide ? wide : 1;
}

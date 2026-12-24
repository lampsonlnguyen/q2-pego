/* SPDX-License-Identifier: GPL-2.0-or-later
 * say.h: a line of the game's text in the language Q2 Pod is set to (q2_lang.h).
 * In English say() draws nothing and returns 0: the game then draws its own letters, as always. */
#ifndef SAY_H
#define SAY_H
#include <stdint.h>
#include "q2_lang.h"

#define T(text) q2l_text(text)
#define F(format) q2l_format(format)

/* Read once, before the first picture: a new language restarts the Q2. The folder is the app's. */
void say_init(void);
/* s or its translation, centred on cx, capitals from y down, shrunk to fit width. slot: the size
 * the line would like (lang/pack.json). shadow: 0xffffffff for none. Returns the width drawn. */
int say(uint32_t *fb, int w, int h, const char *s, int cx, int y, int slot, int width, uint32_t rgb, uint32_t shadow);
#endif

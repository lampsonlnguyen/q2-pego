/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PEGO_PROGRESS_H
#define PEGO_PROGRESS_H
#define STAGE_COUNT 13 /* first three Kat Tut boards; catalog lists all 55 */
int progress_load(const char *path);
int progress_save(const char *path,const char *temp,int unlocked);
#endif

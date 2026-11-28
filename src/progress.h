/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PEGO_PROGRESS_H
#define PEGO_PROGRESS_H
#define STAGE_COUNT 55 /* all original adventure layouts, alpha mechanics */
int progress_load(const char *path);
int progress_save(const char *path,const char *temp,int unlocked);
#endif

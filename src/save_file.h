/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef SAVE_FILE_H
#define SAVE_FILE_H
#include <stdio.h>
/* Not declared by strict C11 or by the Q2 sysroot's headers. */
int fileno(FILE *);
int fsync(int);
/* Close a temporary save, written out to the card. Only then may it replace the old one:
 * after a power cut the renamed file could otherwise be empty. 1 if all of it was written. */
static inline int save_file_close(FILE *f,int ok){
    if(fflush(f)!=0 || fsync(fileno(f))!=0)ok=0;
    if(fclose(f)!=0)ok=0;
    return ok;
}
#endif

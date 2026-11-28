/* SPDX-License-Identifier: GPL-3.0-only */
#include "catalog.h"
#include <string.h>

static int blank(char c) {return c==' ' || c=='\t' || c=='\r' || c=='\n';}
static char *trim(char *s) {
    while(blank(*s)) s++;
    unsigned n=(unsigned)strlen(s);
    while(n && blank(s[n-1])) s[--n]=0;
    return s;
}
static int valid_stem(const char *s) {
    if(!*s) return 0;
    for(;*s;s++) if(!((*s>='a' && *s<='z') || (*s>='A' && *s<='Z') || (*s>='0' && *s<='9') || *s=='_')) return 0;
    return 1;
}
/* Decode a quoted original string, preserving escaped line breaks.
 * Color commands are presentation metadata, not visible text. */
static char *quoted_text(char *s,char *out,unsigned cap) {
    while(blank(*s))s++;
    if(*s++!='"')return 0;
    unsigned n=0;
    while(*s && *s!='"') {
        char c=*s++;
        if(c=='^') {
            char *end=strchr(s,'^');
            if(end){s=end+1;continue;}
        }
        if(c=='\\' && *s){c=*s++;if(c=='n')c='\n';}
        if(n+1>=cap)return 0;
        out[n++]=c;
    }
    if(*s!='"')return 0;
    out[n]=0;return s+1;
}
/* Original text format, including commented-out alternative Level entries.
 * Some levels have no display title: retain the original resource stem. */
int catalog_parse(Catalog *out,const uint8_t *data,unsigned len) {
    memset(out,0,sizeof *out);
    if(!data || !len || len>65536) return 0;
    char line[2048];unsigned used=0;int block=0,quoted=0,escape=0,chapter=-1,inside=0,first=0;
    for(unsigned i=0;i<=len;i++) {
        char c=i<len?(char)data[i]:'\n',next=i+1<len?(char)data[i+1]:0;
        if(block) {if(c=='*' && next=='/') {block=0;i++;}continue;}
        if(!quoted && c=='/' && next=='*') {block=1;i++;continue;}
        if(!quoted && c=='/' && next=='/') {while(i<len && data[i]!='\n') i++;c='\n';}
        if(c=='\n') {
            line[used]=0;char *s=trim(line);
            if(!strcmp(s,"Stage")) {if(inside) return 0;chapter++;inside=1;first=out->count;}
            else if(!strcmp(s,"}")) inside=0;
            else if(inside && !strncmp(s,"Level:",6)) {
                if(out->count>=CATALOG_MAX || chapter<0) return 0;
                char *stem=trim(s+6),*title=strchr(stem,',');
                if(title) {*title++=0;title=trim(title);} else title=stem;
                stem=trim(stem);
                unsigned n=(unsigned)strlen(title);
                if(n>=2 && title[0]=='"' && title[n-1]=='"') {title[n-1]=0;title++;}
                if(!valid_stem(stem) || !*title || strlen(stem)>=sizeof out->level[0].stem || strlen(title)>=sizeof out->level[0].title) return 0;
                StageEntry *entry=&out->level[out->count++];
                strcpy(entry->stem,stem);strcpy(entry->title,title);entry->chapter=chapter;
            }
            else if(inside && !strncmp(s,"Dialog:",7)) {
                char *q=trim(s+7);int local=0;
                while(*q>='0' && *q<='9' && local<100)local=local*10+*q++-'0';
                q=trim(q);
                if(local>=1 && first+local-1<out->count && *q==',') {
                    StageEntry *entry=&out->level[first+local-1];
                    q=quoted_text(q+1,entry->tip,sizeof entry->tip);
                    if(!q)return 0;
                    q=trim(q);
                    if(*q==',' && !quoted_text(q+1,entry->tip_title,sizeof entry->tip_title))return 0;
                }
            }
            used=0;quoted=escape=0;continue;
        }
        if(!c || used>=sizeof line-1) return 0;
        line[used++]=c;
        if(c=='"' && !escape) quoted=!quoted;
        if(c=='\\' && !escape) escape=1;else escape=0;
    }
    out->chapters=chapter+1;
    return !block && !inside && out->count>0;
}

// SPDX-License-Identifier: MIT
#pragma once
#include <errno.h>
#include <sys/types.h>
#include <stdint.h>
#include <string.h>

static ssize_t fail(int e) { errno=e; return -1; }

// Split only CRLF-terminated lines, without looking beyond the received bytes.
static char *line(char **cursor,char *end) {
    char *start=*cursor;
    char *p=memchr(start,'\n',end-start);
    if (!p || p==start || p[-1]!='\r' || memchr(start,0,p-start)) return NULL;
    p[-1]=0;
    *cursor=p+1;
    return start;
}

static int number(const char *s,unsigned base,size_t *value) {
    size_t n=0;
    const char *start=s;
    for (;;s++) {
        unsigned c=(unsigned char)*s;
        if (c>='0' && c<='9') c-='0';
        else if (base==16 && (c|32)>='a' && (c|32)<='f') c=(c|32)-'a'+10;
        else break;
        if (n>(SIZE_MAX-c)/base) return 0;
        n=n*base+c;
    }
    if (s==start || (*s && !(base==16 && *s==';'))) return 0;
    *value=n;
    return 1;
}

static ssize_t chunks(char *dst,char *p,char *end) {
    size_t used=0;
    for (;;) {
        size_t n;
        char *header=line(&p,end);
        if (!header || !number(header,16,&n)) return fail(EPROTO);
        if (!n) {
            do { header=line(&p,end); } while (header && *header);
            return header && p==end ? (ssize_t)used : fail(EPROTO);
        }
        if (end-p<2 || n>(size_t)(end-p-2) || memcmp(p+n,"\r\n",2)) return fail(EPROTO);
        memmove(dst+used,p,n);
        used+=n;
        p+=n+2;
    }
}


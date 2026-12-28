// SPDX-License-Identifier: GPL-2.0-only
#include "edos_tls.h"
#include "os_api.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

static ssize_t fail(int e) { errno=e; return -1; }

ssize_t edos_tls_exchange(const char *host,uint16_t port,const void *request,
                          size_t length,void *response,size_t capacity) {
    OsTlsRequest r={0};
    if (!host || !request || !response || !length || !capacity || !port ||
        strnlen(host,sizeof r.host)==sizeof r.host) return fail(EINVAL);
    strcpy(r.host,host);
    r.port=port;
    r.request=(uintptr_t)request;
    r.length=length;
    r.response=(uintptr_t)response;
    r.capacity=capacity;
    intptr_t n=efi64dos_syscall(SYS_TLS_EXCHANGE,(uintptr_t)&r,0,0);
    return n<0 ? fail(efi64dos_syscall(SYS_ERROR,0,0,0)) : n;
}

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

static int redirect(char *url,size_t cap,const char *authority,const char *path,const char *to) {
    int n;
    if (!to || !*to) return 0;
    if (!strncasecmp(to,"https://",8)) n=snprintf(url,cap,"%s",to);
    else if (!strncmp(to,"//",2)) n=snprintf(url,cap,"https:%s",to);
    else if (*to=='/') n=snprintf(url,cap,"https://%s%s",authority,to);
    else {
        if (strcspn(to,":/?#")<strlen(to) && to[strcspn(to,":/?#")]==':') return 0;
        size_t len=strcspn(path,"?");
        if (*to!='?') while (len && path[len-1]!='/') len--;
        n=snprintf(url,cap,"https://%s%.*s%s",authority,(int)len,path,to);
    }
    return n>0 && (size_t)n<cap;
}

ssize_t edos_https_get(const char *url,void *response,size_t capacity,int *status) {
    char current[2048],path[2048],request[2048],authority[262],host[262];
    if (status) *status=0;
    if (!url || strlen(url)>=sizeof current) return fail(EINVAL);
    strcpy(current,url);
    for (int tries=0;tries<6;tries++) {
        if (strncasecmp(current,"https://",8)) return fail(EPROTONOSUPPORT);
        current[strcspn(current,"#")]=0;
        for (const unsigned char *c=(void *)current;*c;c++)
            if (*c<=32 || *c==127 || *c=='\\') return fail(EINVAL);
        const char *start=current+8;
        size_t len=strcspn(start,"/?");
        if (!len || len>=sizeof authority) return fail(EINVAL);
        memcpy(authority,start,len);
        authority[len]=0;
        strcpy(host,authority);
        size_t port=443;
        char *colon=strchr(host,':');
        if (colon) {
            *colon++=0;
            if (!number(colon,10,&port) || !port || port>65535) return fail(EINVAL);
        }
        snprintf(path,sizeof path,"%s%s",start[len]=='/'?"":"/",start+len);
        int n=snprintf(request,sizeof request,
            "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: EFI64-DOS\r\n"
            "Accept-Encoding: identity\r\nConnection: close\r\n\r\n",path,authority);
        if (n<=0 || n>=(int)sizeof request) return fail(EMSGSIZE);
        if (status) *status=0;
        ssize_t got=edos_tls_exchange(host,port,request,n,response,capacity);
        if (got<0) return -1;
        char *p=response,*end=p+got,*h=line(&p,end);
        if (!h || (strncmp(h,"HTTP/1.1 ",9) && strncmp(h,"HTTP/1.0 ",9)) ||
            strspn(h+9,"0123456789")!=3 || (h[12] && h[12]!=' ')) return fail(EPROTO);
        int code=(h[9]-'0')*100+(h[10]-'0')*10+h[11]-'0';
        if (status) *status=code;
        char *location=NULL;
        size_t content=0;
        int chunked=0,known=0;
        while ((h=line(&p,end)) && *h) {
            char *value=strchr(h,':');
            if (!value) return fail(EPROTO);
            *value++=0;
            value+=strspn(value," \t");
            char *last=value+strlen(value);
            while (last>value && (last[-1]==' ' || last[-1]=='\t')) *--last=0;
            if (!strcasecmp(h,"Location")) location=value;
            if (!strcasecmp(h,"Content-Length")) {
                if (known++ || !number(value,10,&content)) return fail(EPROTO);
            }
            if (!strcasecmp(h,"Transfer-Encoding")) {
                if (chunked++ || strcasecmp(value,"chunked")) return fail(EPROTO);
            }
        }
        if (!h || (known && chunked)) return fail(EPROTO);
        if (code==301 || code==302 || code==303 || code==307 || code==308) {
            if (!redirect(current,sizeof current,authority,path,location)) return fail(EPROTO);
            continue;
        }
        if (code!=200 && code!=204) return fail(EPROTO);
        if (chunked) return chunks(response,p,end);
        if (known && content!=(size_t)(end-p)) return fail(EPROTO);
        memmove(response,p,end-p);
        return end-p;
    }
    return fail(ELOOP);
}

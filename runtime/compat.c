// SPDX-License-Identifier: GPL-2.0-only
#include "stdio_impl.h"
#include "libc.h"
#include <errno.h>
#include <string.h>
#include <signal.h>
#include <time.h>
#include <stdint.h>
#include <locale.h>
#include <langinfo.h>

struct __libc __libc = { .page_size=4096 };
static int error;
int *__errno_location(void) { return &error; }
char **environ;
void __lock(volatile int *p) {
    while (__atomic_exchange_n(p,1,__ATOMIC_ACQUIRE)) __asm__ volatile("pause");
}
void __unlock(volatile int *p) { __atomic_store_n(p,0,__ATOMIC_RELEASE); }
int __lockfile(FILE *f) { __lock(&f->lock); return 1; }
void __unlockfile(FILE *f) { __unlock(&f->lock); }
int __stdio_close(FILE *f) { return close(f->fd); }
void __stdio_exit_needed(void) { /* exit always flushes open streams */ }
ssize_t readv(int fd,const struct iovec *v,int count) {
    for(int i=0;i<count;i++) if(v[i].iov_len) return read(fd,v[i].iov_base,v[i].iov_len);
    return 0;
}
ssize_t writev(int fd,const struct iovec *v,int count) {
    ssize_t total=0;
    for(int i=0;i<count;i++) {
        if(!v[i].iov_len) continue;
        ssize_t n=write(fd,v[i].iov_base,v[i].iov_len);
        if(n<0) return total?total:n;
        total+=n;
        if((size_t)n<v[i].iov_len) break;
    }
    return total;
}
void *calloc(size_t n,size_t size) {
    if(size && n>SIZE_MAX/size) {errno=ENOMEM;return NULL;}
    void *p=malloc(n*size);
    return p?memset(p,0,n*size):NULL;
}
static void (*handlers[64])(void);
static int used;
int atexit(void (*fn)(void)) {
    if(used==64) return -1;
    handlers[used++]=fn;
    return 0;
}
_Noreturn void exit(int status) {
    while(used) handlers[--used]();
    fflush(NULL);
    _exit(status);
}
_Noreturn void _Exit(int status) { _exit(status); }
_Noreturn void abort(void) { raise(SIGABRT); _exit(134); }
clock_t clock(void) {
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t)) return -1;
    return t.tv_sec*CLOCKS_PER_SEC+t.tv_nsec/(1000000000/CLOCKS_PER_SEC);
}
struct tm *localtime_r(const time_t *t,struct tm *tm) {return gmtime_r(t,tm);}
struct tm *localtime(const time_t *t) {return gmtime(t);}
char *setlocale(int category,const char *name) {
    if(category<0 || category>LC_ALL) return NULL;
    return !name || !*name || !strcmp(name,"C") || !strcmp(name,"POSIX") || !strcmp(name,"C.UTF-8") ? "C.UTF-8":NULL;
}
size_t __ctype_get_mb_cur_max(void) {return 4;}
const char __utc[]="UTC";
const char *__tm_to_tzname(const struct tm *t) {return __utc;}
time_t mktime(struct tm *t) {return timegm(t);}
int remove(const char *p) {int rc=unlink(p);return rc && errno==EISDIR?rmdir(p):rc;}
int sigismember(const sigset_t *s,int n) {
    if(n<1 || n>=NSIG) {errno=EINVAL;return -1;}
    return !!(*s & (1u<<n));
}
#include <sys/wait.h>
int system(const char *cmd) {
    if(!cmd) return 1;
    pid_t pid=fork();
    if(pid<0) return -1;
    if(!pid) {
        char *args[]={"sh","-c",(char *)cmd,NULL};
        execv("/bin/sh.exe",args);
        _exit(127);
    }
    int status;
    while(waitpid(pid,&status,0)<0) if(errno!=EINTR) return -1;
    return status;
}

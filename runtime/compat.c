// SPDX-License-Identifier: MIT
#include "stdio_impl.h"
#include "libc.h"
#include "os_api.h"
#include "desktop_preferences.h"
#include <errno.h>
#include <string.h>
#include <signal.h>
#include <time.h>
#include <stdint.h>
#include <locale.h>
#include <langinfo.h>

struct __libc __libc = { .page_size=4096 };
static int error;
void (*__edos_fork_hook)(int);
int *(*__edos_thread_errno)(void);
int *__errno_location(void) {
    return __edos_thread_errno ? __edos_thread_errno() : &error;
}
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
static int localOffset(void) {
    intptr_t z=efi64dos_syscall(SYS_TIME_ZONE,0,0,0);
    return z>=0 && z<=PREF_ZONE_MAX-PREF_ZONE_MIN ? (z+PREF_ZONE_MIN)*60 : 0;
}
static char zoneName[10];
static void setZone(struct tm *tm,int offset) {
    if (!offset) return;
    int m=abs(offset)/60;
    snprintf(zoneName,sizeof zoneName,"UTC%c%02d:%02d",offset<0?'-':'+',m/60,m%60);
    tm->__tm_gmtoff=offset;
    tm->__tm_zone=zoneName;
}
struct tm *localtime_r(const time_t *t,struct tm *tm) {
    int offset=localOffset();
    time_t local;
    if (__builtin_add_overflow(*t,(time_t)offset,&local)) {errno=EOVERFLOW;return NULL;}
    if (!gmtime_r(&local,tm)) return NULL;
    setZone(tm,offset);
    return tm;
}
struct tm *localtime(const time_t *t) {
    static struct tm tm;
    return localtime_r(t,&tm);
}
char *setlocale(int category,const char *name) {
    if(category<0 || category>LC_ALL) return NULL;
    return !name || !*name || !strcmp(name,"C") || !strcmp(name,"POSIX") || !strcmp(name,"C.UTF-8") ? "C.UTF-8":NULL;
}
size_t __ctype_get_mb_cur_max(void) {return 4;}
const char __utc[]="UTC";
const char *__tm_to_tzname(const struct tm *t) {return t->__tm_zone==zoneName ? zoneName : __utc;}
time_t mktime(struct tm *t) {
    int offset=localOffset();
    int saved=errno;
    errno=0;
    time_t value=timegm(t);
    if (value==-1 && errno) return -1;
    errno=saved;
    setZone(t,offset);
    return value-offset;
}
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

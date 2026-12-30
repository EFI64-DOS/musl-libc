// SPDX-License-Identifier: MIT
#pragma once
#include <sys/types.h>
#include <stddef.h>
#define CLONE_VM 0x100
#define CLONE_FS 0x200
#define CLONE_FILES 0x400
#define CLONE_SIGHAND 0x800
#define CLONE_VFORK 0x4000
#define CLONE_PARENT 0x8000
#define CLONE_THREAD 0x10000
#define CLONE_SYSVSEM 0x40000
#define CLONE_SETTLS 0x80000
#define CLONE_PARENT_SETTID 0x100000
#define CLONE_CHILD_CLEARTID 0x200000
#define CLONE_DETACHED 0x400000
#define CLONE_CHILD_SETTID 0x1000000
#ifdef __cplusplus
extern "C" {
#endif
int clone(int (*)(void *),void *,int,void *,...);
int gettid(void);
int set_tid_address(int *);
#ifdef __cplusplus
}
#endif

struct sched_param { int sched_priority; };
#define SCHED_OTHER 0
#define SCHED_FIFO 1
#define SCHED_RR 2
#ifdef __cplusplus
extern "C"
#endif
int sched_yield(void);

#ifdef _GNU_SOURCE
#define CPU_SETSIZE 64
typedef struct cpu_set_t { unsigned long long bits; } cpu_set_t;
#ifdef __cplusplus
extern "C" {
#endif
int sched_getaffinity(pid_t,size_t,cpu_set_t *);
int sched_setaffinity(pid_t,size_t,const cpu_set_t *);
#ifdef __cplusplus
}
#endif
static inline int __edos_cpu_count(unsigned long long mask) {
    int n=0;
    while(mask) {mask&=mask-1; n++;}
    return n;
}
#define CPU_COUNT(s) __edos_cpu_count((s)->bits)
#define CPU_ZERO(s) ((s)->bits=0)
#define CPU_SET(i,s) ((s)->bits|=1ull<<(i))
#define CPU_CLR(i,s) ((s)->bits&=~(1ull<<(i)))
#define CPU_ISSET(i,s) (!!((s)->bits&(1ull<<(i))))
#endif

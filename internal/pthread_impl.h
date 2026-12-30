// SPDX-License-Identifier: MIT
#pragma once
#include <pthread.h>
#include <limits.h>
#include <errno.h>
#include <stdint.h>
// The target uses LLP64. The upstream attr layout assumes long can hold
// a pointer. Reserve the first six words for three pointer-sized fields.
#define _a_stacksize __u.__s[0]
#define _a_guardsize __u.__s[1]
#define _a_stackaddr __u.__s[2]
#define _a_detach __u.__i[6]
#define _a_sched __u.__i[7]
#define _a_policy __u.__i[8]
#define _a_prio __u.__i[9]
#define load(p) __atomic_load_n((p),__ATOMIC_ACQUIRE)
#define store(p,x) __atomic_store_n((p),(x),__ATOMIC_RELEASE)
#define swap(p,x) __atomic_exchange_n((p),(x),__ATOMIC_ACQ_REL)
#define add(p,x) __atomic_fetch_add((p),(x),__ATOMIC_ACQ_REL)
static inline int change(volatile int *p,int old,int value) {
    return __atomic_compare_exchange_n(p,&old,value,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
}
int __edos_wait(volatile int *,int,const struct timespec *,int,int);
void __edos_wake(volatile int *,int);
int __edos_cancel_pending(void);
pthread_mutex_t **__edos_robust_head(void);
void __edos_abandon(pthread_mutex_t *);

// SPDX-License-Identifier: MIT
#include "pthread_impl.h"
#include <linux/futex.h>
#include <unistd.h>

int sched_yield(void) { return usleep(1); }

// Futex WAIT_BITSET takes an absolute deadline. Bound cancelable waits to
// let the waiter run its cancellation cleanup without an asynchronous signal.
int __edos_wait(volatile int *p,int value,const struct timespec *end,int clock,int cancel) {
    int saved=errno,op=FUTEX_WAIT,ret=0,shortened=0;
    struct timespec ts;
    if(end && (unsigned long)end->tv_nsec>=1000000000) return EINVAL;
    if(end && end->tv_sec<0) return ETIMEDOUT;
    if(cancel) {
        clock_gettime(clock,&ts);
        ts.tv_nsec+=20000000;
        if(ts.tv_nsec>=1000000000) {ts.tv_sec++;ts.tv_nsec-=1000000000;}
        if(!end || ts.tv_sec<end->tv_sec || (ts.tv_sec==end->tv_sec && ts.tv_nsec<end->tv_nsec)) {
            shortened=1;
            end=&ts;
        }
    }
    if(end) op=FUTEX_WAIT_BITSET|(clock==CLOCK_REALTIME?FUTEX_CLOCK_REALTIME:0);
    if(futex(p,op,value,end,NULL,-1)<0 && errno!=EAGAIN && errno!=EINTR)
        ret=errno==ETIMEDOUT && shortened?0:errno;
    errno=saved;
    return ret;
}
void __edos_wake(volatile int *p,int count) {
    int saved=errno;
    futex(p,FUTEX_WAKE,count,NULL,NULL,0);
    errno=saved;
}

#define word(obj,n) ((obj)->__u.__vi[n])
int pthread_mutexattr_setprotocol(pthread_mutexattr_t *a,int protocol) {
    if(protocol!=PTHREAD_PRIO_NONE) return (unsigned)protocol>2?EINVAL:ENOTSUP;
    a->__attr&=~8u;
    return 0;
}
int pthread_mutexattr_setrobust(pthread_mutexattr_t *a,int robust) {
    if((unsigned)robust>1) return EINVAL;
    a->__attr=(a->__attr&~4u)|(robust<<2);
    return 0;
}
int pthread_mutex_init(pthread_mutex_t *m,const pthread_mutexattr_t *a) {
    if(a && (a->__attr&132)==132) return ENOTSUP;
    *m=(pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
    word(m,0)=a?a->__attr:0;
    return 0;
}
int pthread_mutex_destroy(pthread_mutex_t *m) {return load(&word(m,1))?EBUSY:0;}
// Private robust mutexes use two spare pointer slots for the ownership list.
#define next(m) ((pthread_mutex_t *)(m)->__u.__p[2])
#define prev(m) ((pthread_mutex_t *)(m)->__u.__p[3])
void __edos_abandon(pthread_mutex_t *m) {
    while(m) {
        pthread_mutex_t *n=next(m);
        word(m,2)=0;
        word(m,3)=EOWNERDEAD;
        store(&word(m,1),0);
        __edos_wake(&word(m,1),INT_MAX);
        m=n;
    }
}
int pthread_mutex_consistent(pthread_mutex_t *m) {
    if(!(word(m,0)&4) || word(m,3)!=EOWNERDEAD) return EINVAL;
    if(load(&word(m,1))!=gettid()) return EPERM;
    word(m,3)=0;
    return 0;
}
static int take(pthread_mutex_t *m,const struct timespec *end,int try) {
    int tid=gettid();
    for(;;) {
        int owner=load(&word(m,1));
        if(!owner) {
            if(change(&word(m,1),0,tid)) {
                if(!(word(m,0)&4)) return 0;
                if(word(m,3)==ENOTRECOVERABLE) {
                    store(&word(m,1),0);
                    __edos_wake(&word(m,1),INT_MAX);
                    return ENOTRECOVERABLE;
                }
                pthread_mutex_t **head=__edos_robust_head();
                m->__u.__p[2]=*head;
                m->__u.__p[3]=NULL;
                if(*head) (*head)->__u.__p[3]=m;
                *head=m;
                return word(m,3);
            }
            continue;
        }
        if(owner==tid && (word(m,0)&3)==PTHREAD_MUTEX_RECURSIVE) {
            if(word(m,2)==INT_MAX) return EAGAIN;
            word(m,2)++;
            return 0;
        }
        if(try) return EBUSY;
        if(owner==tid && (word(m,0)&3)==PTHREAD_MUTEX_ERRORCHECK) return EDEADLK;
        int rc=__edos_wait(&word(m,1),owner,end,CLOCK_REALTIME,0);
        if(rc) return rc;
    }
}
int pthread_mutex_lock(pthread_mutex_t *m) {return take(m,NULL,0);}
int pthread_mutex_trylock(pthread_mutex_t *m) {return take(m,NULL,1);}
int pthread_mutex_timedlock(pthread_mutex_t *m,const struct timespec *t) {return take(m,t,0);}
int pthread_mutex_unlock(pthread_mutex_t *m) {
    if(load(&word(m,1))!=gettid()) return EPERM;
    if(word(m,2)) {--word(m,2);return 0;}
    if(word(m,0)&4) {
        if(word(m,3)==EOWNERDEAD) word(m,3)=ENOTRECOVERABLE;
        if(prev(m)) prev(m)->__u.__p[2]=next(m);
        else *__edos_robust_head()=next(m);
        if(next(m)) next(m)->__u.__p[3]=prev(m);
    }
    store(&word(m,1),0);
    __edos_wake(&word(m,1),1);
    return 0;
}
int pthread_condattr_init(pthread_condattr_t *a) {a->__attr=CLOCK_REALTIME;return 0;}
int pthread_condattr_setclock(pthread_condattr_t *a,clockid_t c) {
    if(c!=CLOCK_REALTIME && c!=CLOCK_MONOTONIC) return EINVAL;
    a->__attr=(a->__attr&0x80000000u)|c;
    return 0;
}
int pthread_cond_init(pthread_cond_t *c,const pthread_condattr_t *a) {
    *c=(pthread_cond_t)PTHREAD_COND_INITIALIZER;
    word(c,1)=a?a->__attr&INT_MAX:CLOCK_REALTIME;
    return 0;
}
int pthread_cond_destroy(pthread_cond_t *c) {return load(&word(c,2))?EBUSY:0;}
int pthread_cond_timedwait(pthread_cond_t *c,pthread_mutex_t *m,const struct timespec *end) {
    int seq=load(&word(c,0)),clock=word(c,1)?word(c,1):CLOCK_REALTIME;
    add(&word(c,2),1);
    int err=pthread_mutex_unlock(m);
    if(!err) {
        while(load(&word(c,0))==seq && !__edos_cancel_pending()) {
            err=__edos_wait(&word(c,0),seq,end,clock,1);
            if(err) break;
        }
        int lock=pthread_mutex_lock(m);
        if(lock) err=lock;
    }
    add(&word(c,2),-1);
    pthread_testcancel();
    return err;
}
int pthread_cond_wait(pthread_cond_t *c,pthread_mutex_t *m) {return pthread_cond_timedwait(c,m,NULL);}
static int notify(pthread_cond_t *c,int n) {
    add(&word(c,0),1);
    __edos_wake(&word(c,0),n);
    return 0;
}
int pthread_cond_signal(pthread_cond_t *c) {return notify(c,1);}
int pthread_cond_broadcast(pthread_cond_t *c) {return notify(c,INT_MAX);}

static void reset_once(void *p) {
    store((int *)p,0);
    __edos_wake(p,INT_MAX);
}
int pthread_once(pthread_once_t *once,void (*fn)(void)) {
    while(load(once)!=2) {
        if(change(once,0,1)) {
            pthread_cleanup_push(reset_once,once);
            fn();
            pthread_cleanup_pop(0);
            store(once,2);
            __edos_wake(once,INT_MAX);
            break;
        }
        __edos_wait(once,1,NULL,0,0);
    }
    return 0;
}

int pthread_rwlock_init(pthread_rwlock_t *rw,const pthread_rwlockattr_t *a) {
    *rw=(pthread_rwlock_t)PTHREAD_RWLOCK_INITIALIZER;
    return 0;
}
int pthread_rwlock_destroy(pthread_rwlock_t *rw) {return load(&word(rw,0))?EBUSY:0;}
static int rw_acquire(pthread_rwlock_t *rw,int writer,int try,const struct timespec *end) {
    for(;;) {
        int n=load(&word(rw,0));
        if(writer?n==0:n>=0) {
            if(n==INT_MAX) return EAGAIN;
            if(change(&word(rw,0),n,writer?-1:n+1)) return 0;
            continue;
        }
        if(try) return EBUSY;
        int rc=__edos_wait(&word(rw,0),n,end,CLOCK_REALTIME,0);
        if(rc) return rc;
    }
}
int pthread_rwlock_rdlock(pthread_rwlock_t *r) {return rw_acquire(r,0,0,NULL);}
int pthread_rwlock_tryrdlock(pthread_rwlock_t *r) {return rw_acquire(r,0,1,NULL);}
int pthread_rwlock_timedrdlock(pthread_rwlock_t *r,const struct timespec *t) {return rw_acquire(r,0,0,t);}
int pthread_rwlock_wrlock(pthread_rwlock_t *r) {return rw_acquire(r,1,0,NULL);}
int pthread_rwlock_trywrlock(pthread_rwlock_t *r) {return rw_acquire(r,1,1,NULL);}
int pthread_rwlock_timedwrlock(pthread_rwlock_t *r,const struct timespec *t) {return rw_acquire(r,1,0,t);}
int pthread_rwlock_unlock(pthread_rwlock_t *r) {
    int n;
    do {
        n=load(&word(r,0));
        if(!n) return EPERM;
    } while(!change(&word(r,0),n,n==-1?0:n-1));
    if(n<=1) __edos_wake(&word(r,0),INT_MAX);
    return 0;
}
int pthread_barrier_init(pthread_barrier_t *b,const pthread_barrierattr_t *a,unsigned n) {
    if(!n || n>INT_MAX) return EINVAL;
    *b=(pthread_barrier_t){0};
    word(b,0)=n;
    return 0;
}
int pthread_barrier_destroy(pthread_barrier_t *b) {return load(&word(b,1))?EBUSY:0;}
int pthread_barrier_wait(pthread_barrier_t *b) {
    int gen=load(&word(b,2));
    if(add(&word(b,1),1)+1==word(b,0)) {
        store(&word(b,1),0);
        add(&word(b,2),1);
        __edos_wake(&word(b,2),INT_MAX);
        return PTHREAD_BARRIER_SERIAL_THREAD;
    }
    while(load(&word(b,2))==gen) __edos_wait(&word(b,2),gen,NULL,0,0);
    return 0;
}
int pthread_spin_init(pthread_spinlock_t *s,int shared) {
    if((unsigned)shared>1) return EINVAL;
    store(s,0);return 0;
}
int pthread_spin_destroy(pthread_spinlock_t *s) {return load(s)?EBUSY:0;}
int pthread_spin_trylock(pthread_spinlock_t *s) {return change(s,0,1)?0:EBUSY;}
int pthread_spin_lock(pthread_spinlock_t *s) {
    while(!change(s,0,1)) while(load(s)) __asm__ volatile("pause");
    return 0;
}
int pthread_spin_unlock(pthread_spinlock_t *s) {store(s,0);return 0;}

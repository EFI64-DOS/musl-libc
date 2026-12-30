// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "pthread_impl.h"
#include <asm/prctl.h>
#include <linux/futex.h>
#include <os_api.h>
#include <sys/mman.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct local {
    struct local *next;
    void *descriptor, *address;
};
struct __pthread {
    pthread_t self, next;
    int tid, state, error, cancel, disabled;
    struct __ptcb *cleanup;
    void *(*start)(void *);
    void *arg, *result, *mapping;
    size_t length;
    pthread_attr_t attr;
    struct local *locals;
    pthread_mutex_t *robust;
    char name[16];
    struct { unsigned generation; void *value; } values[PTHREAD_KEYS_MAX];
};
static struct __pthread initial;
static pthread_t detached;
static pthread_mutex_t registry;
extern void (*__edos_fork_hook)(int);
static void fork_handlers(int);
static size_t default_stack=1024*1024,default_guard=4096;
static struct { unsigned generation; void (*destroy)(void *); } keys[PTHREAD_KEYS_MAX];
extern int *(*__edos_thread_errno)(void);
static int *initial_errno;
static int *thread_errno(void) {
    pthread_t t;
    __asm__("movq %%fs:0,%0":"=r"(t));
    return t==&initial ? initial_errno : &t->error;
}

pthread_t pthread_self(void) {
    if (!initial.self) {
        initial.tid=gettid();
        initial_errno=&errno;
        initial.self=&initial;
        if (arch_prctl(ARCH_SET_FS,(uintptr_t)&initial)<0) abort();
        __edos_thread_errno=thread_errno;
        __edos_fork_hook=fork_handlers;
    }
    pthread_t t;
    __asm__("movq %%fs:0,%0":"=r"(t));
    return t;
}
int (pthread_equal)(pthread_t a,pthread_t b) { return a==b; }

// Clang's emulated TLS ABI uses one descriptor per static TLS variable.
// Keep storage in the thread, including for variables with initializers.
void *__emutls_get_address(void *descriptor) {
    struct descriptor { size_t size,align,index; void *image; } *d=descriptor;
    pthread_t t=pthread_self();
    for(struct local *l=t->locals;l;l=l->next)
        if(l->descriptor==descriptor) return l->address;
    if(!d->align || d->align>SIZE_MAX-sizeof(struct local) ||
       d->size>SIZE_MAX-sizeof(struct local)-d->align) abort();
    struct local *l=calloc(1,sizeof(*l)+d->size+d->align);
    if(!l) abort();
    l->address=(void *)(((uintptr_t)(l+1)+d->align-1)&-d->align);
    if(d->image) memcpy(l->address,d->image,d->size);
    l->descriptor=d;
    l->next=t->locals;
    t->locals=l;
    return l->address;
}

int pthread_key_create(pthread_key_t *key,void (*destroy)(void *)) {
    pthread_mutex_lock(&registry);
    for(unsigned i=0;i<PTHREAD_KEYS_MAX;i++) if(!(keys[i].generation&1)) {
        keys[i].destroy=destroy;
        ++keys[i].generation;
        *key=i;
        pthread_mutex_unlock(&registry);
        return 0;
    }
    pthread_mutex_unlock(&registry);
    return EAGAIN;
}
int pthread_key_delete(pthread_key_t k) {
    if(k>=PTHREAD_KEYS_MAX) return EINVAL;
    pthread_mutex_lock(&registry);
    int live=keys[k].generation&1;
    if(live) { ++keys[k].generation; keys[k].destroy=NULL; }
    pthread_mutex_unlock(&registry);
    return live?0:EINVAL;
}
int pthread_setspecific(pthread_key_t k,const void *v) {
    if(k>=PTHREAD_KEYS_MAX) return EINVAL;
    unsigned generation=load(&keys[k].generation);
    if(!(generation&1)) return EINVAL;
    pthread_t t=pthread_self();
    t->values[k].generation=generation;
    t->values[k].value=(void *)v;
    return 0;
}
void *pthread_getspecific(pthread_key_t k) {
    if(k>=PTHREAD_KEYS_MAX) return NULL;
    pthread_t t=pthread_self();
    return t->values[k].generation==load(&keys[k].generation)?t->values[k].value:NULL;
}

static void release(pthread_t t) {
    if(t==&initial) return;
    if(t->mapping) munmap(t->mapping,t->length);
    free(t);
}
// Only a cleared TID proves the kernel has left this user stack.
static void reap(void) {
    pthread_mutex_lock(&registry);
    pthread_t *link=&detached;
    while(*link) {
        pthread_t t=*link;
        if(load(&t->tid)) link=&t->next;
        else { *link=t->next; release(t); }
    }
    pthread_mutex_unlock(&registry);
}
void pthread_exit(void *value) {
    pthread_t t=pthread_self();
    t->disabled=1;
    while(t->cleanup) _pthread_cleanup_pop(t->cleanup,1);
    for(int pass=0;pass<PTHREAD_DESTRUCTOR_ITERATIONS;pass++) {
        int more=0;
        for(unsigned i=0;i<PTHREAD_KEYS_MAX;i++) {
            if(!t->values[i].value) continue;
            pthread_mutex_lock(&registry);
            void (*fn)(void *)=keys[i].destroy;
            void *v=pthread_getspecific(i);
            t->values[i].value=NULL;
            pthread_mutex_unlock(&registry);
            if(v && fn) { fn(v); more=1; }
        }
        if(!more) break;
    }
    __edos_abandon(t->robust);
    while(t->locals) {
        struct local *l=t->locals;
        t->locals=l->next;
        free(l);
    }
    t->result=value;
    if(t==&initial) set_tid_address(&t->tid);
    efi64dos_syscall(SYS_EXIT,0,0,0);
    __builtin_unreachable();
}
static int start_thread(void *arg) {
    pthread_t t=arg;
    pthread_exit(t->start(t->arg));
}

int pthread_attr_init(pthread_attr_t *a) {
    *a=(pthread_attr_t){0};
    pthread_mutex_lock(&registry);
    a->_a_stacksize=default_stack;
    a->_a_guardsize=default_guard;
    pthread_mutex_unlock(&registry);
    return 0;
}
int pthread_create(pthread_t *out,const pthread_attr_t *attr,void *(*fn)(void *),void *arg) {
    if (!pthread_self()) return EAGAIN;
    reap();
    pthread_t t=calloc(1,sizeof *t);
    if(!t) return EAGAIN;
    t->self=t; t->start=fn; t->arg=arg;
    if(attr) t->attr=*attr; else pthread_attr_init(&t->attr);
    if(t->attr._a_sched && (t->attr._a_policy || t->attr._a_prio)) { free(t); return ENOTSUP; }
    size_t size=t->attr._a_stacksize, guard=t->attr._a_guardsize;
    if(size<PTHREAD_STACK_MIN || guard>SIZE_MAX/4 || size>SIZE_MAX/4) {free(t);return EINVAL;}
    if(!t->attr._a_stackaddr) {
        guard=(guard+4095)&~(size_t)4095;
        t->length=guard+((size+4095)&~(size_t)4095);
        t->mapping=mmap(NULL,t->length,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        if(t->mapping==MAP_FAILED) {free(t); return EAGAIN;}
        if(guard && mprotect(t->mapping,guard,PROT_NONE)) {release(t);return EAGAIN;}
        t->attr._a_stackaddr=(uintptr_t)t->mapping+t->length;
    }
    int flags=CLONE_VM|CLONE_FS|CLONE_FILES|CLONE_SIGHAND|CLONE_THREAD|
        CLONE_SETTLS|CLONE_PARENT_SETTID|CLONE_CHILD_CLEARTID;
    int tid=clone(start_thread,(void *)t->attr._a_stackaddr,flags,t,&t->tid,t,&t->tid);
    if(tid<0) { int err=errno; release(t); return err; }
    *out=t;
    if(t->attr._a_detach) return pthread_detach(t);
    return 0;
}
int pthread_detach(pthread_t t) {
    if(!change(&t->state,0,1)) return EINVAL;
    pthread_mutex_lock(&registry);
    t->next=detached;
    detached=t;
    pthread_mutex_unlock(&registry);
    reap();
    return 0;
}
static void unclaim(void *arg) { pthread_t t=arg; store(&t->state,0); }
static int join(pthread_t t,void **value,const struct timespec *until,int try) {
    if(t==pthread_self()) return EDEADLK;
    if(!change(&t->state,0,2)) return EINVAL;
    int ret=0,tid;
    pthread_cleanup_push(unclaim,t);
    while((tid=load(&t->tid))) {
        if(try) {ret=EBUSY;break;}
        pthread_testcancel();
        ret=__edos_wait(&t->tid,tid,until,CLOCK_REALTIME,1);
        if(ret) break;
    }
    pthread_cleanup_pop(ret!=0);
    if(ret) return ret;
    if(value) *value=t->result;
    release(t);
    return 0;
}
int pthread_join(pthread_t t,void **v) {return join(t,v,NULL,0);}
int pthread_tryjoin_np(pthread_t t,void **v) {return join(t,v,NULL,1);}
int pthread_timedjoin_np(pthread_t t,void **v,const struct timespec *ts) {return join(t,v,ts,0);}
int pthread_getattr_np(pthread_t t,pthread_attr_t *a) {
    if(t==&initial) {
        uintptr_t bounds[2];
        if(arch_prctl(ARCH_EDOS_STACK,(uintptr_t)bounds)<0) return errno;
        *a=(pthread_attr_t){0};
        a->_a_stacksize=bounds[1];
        a->_a_stackaddr=bounds[0]+bounds[1];
        a->_a_guardsize=4096;
        a->_a_detach=load(&t->state)==1;
        return 0;
    }
    *a=t->attr;
    a->_a_detach=load(&t->state)==1;
    return 0;
}
void _pthread_cleanup_push(struct __ptcb *cb,void (*fn)(void *),void *arg) {
    pthread_t t=pthread_self();
    *cb=(struct __ptcb){fn,arg,t->cleanup};
    t->cleanup=cb;
}
void _pthread_cleanup_pop(struct __ptcb *cb,int run) {
    pthread_self()->cleanup=cb->__next;
    if(run) cb->__f(cb->__x);
}
int pthread_cancel(pthread_t t) {
    if(!load(&t->tid)) return ESRCH;
    store(&t->cancel,1);
    return 0;
}
int __edos_cancel_pending(void) {
    pthread_t t=pthread_self();
    return !t->disabled && load(&t->cancel);
}
void pthread_testcancel(void) {
    if(__edos_cancel_pending()) pthread_exit(PTHREAD_CANCELED);
}
int pthread_setcancelstate(int value,int *old) {
    if((unsigned)value>1) return EINVAL;
    pthread_t t=pthread_self();
    if(old) *old=t->disabled;
    t->disabled=value;
    return 0;
}
int pthread_setcanceltype(int type,int *old) {
    if(type!=PTHREAD_CANCEL_DEFERRED) return type==PTHREAD_CANCEL_ASYNCHRONOUS?ENOTSUP:EINVAL;
    if(old) *old=PTHREAD_CANCEL_DEFERRED;
    return 0;
}
int pthread_sigmask(int how,const sigset_t *set,sigset_t *old) {
    return sigprocmask(how,set,old)<0?errno:0;
}
int pthread_kill(pthread_t t,int sig) {
    int tid=load(&t->tid);
    return !tid?ESRCH:kill(tid,sig)<0?errno:0;
}

pthread_mutex_t **__edos_robust_head(void) { return &pthread_self()->robust; }

int pthread_getattr_default_np(pthread_attr_t *a) {return pthread_attr_init(a);}
int pthread_setattr_default_np(const pthread_attr_t *a) {
    if(a->_a_stackaddr || a->_a_detach || a->_a_sched || a->_a_prio ||
       a->_a_policy || a->_a_stacksize<PTHREAD_STACK_MIN) return EINVAL;
    pthread_mutex_lock(&registry);
    default_stack=a->_a_stacksize;
    default_guard=a->_a_guardsize;
    pthread_mutex_unlock(&registry);
    return 0;
}
static int concurrency;
int pthread_getconcurrency(void) {return load(&concurrency);}
int pthread_setconcurrency(int n) {
    if(n<0) return EINVAL;
    store(&concurrency,n);
    return 0;
}
int pthread_setname_np(pthread_t t,const char *name) {
    if(strlen(name)>=sizeof t->name) return ERANGE;
    pthread_mutex_lock(&registry);
    strcpy(t->name,name);
    pthread_mutex_unlock(&registry);
    return 0;
}
int pthread_getname_np(pthread_t t,char *name,size_t size) {
    pthread_mutex_lock(&registry);
    int err=strlen(t->name)>=size?ERANGE:0;
    if(!err) strcpy(name,t->name);
    pthread_mutex_unlock(&registry);
    return err;
}
int pthread_getschedparam(pthread_t t,int *policy,struct sched_param *param) {
    if(!load(&t->tid)) return ESRCH;
    *policy=SCHED_OTHER;
    param->sched_priority=0;
    return 0;
}
int pthread_setschedparam(pthread_t t,int policy,const struct sched_param *param) {
    if(!load(&t->tid)) return ESRCH;
    if((unsigned)policy>SCHED_RR) return EINVAL;
    if(policy!=SCHED_OTHER) return ENOTSUP;
    return param->sched_priority?EINVAL:0;
}
int pthread_setschedprio(pthread_t t,int priority) {
    struct sched_param p={priority};
    return pthread_setschedparam(t,SCHED_OTHER,&p);
}

// Publish immutable callbacks newest first. Registration by a callback
// affects subsequent forks. A child inherits only the calling thread.
struct handler {
    void (*prepare)(void),(*parent)(void),(*child)(void);
    struct handler *older,*newer;
};
static struct handler *head;
static pthread_mutex_t fork_lock;
static struct handler *snapshot;
int pthread_atfork(void (*prepare)(void),void (*parent)(void),void (*child)(void)) {
    if(!pthread_self()) return EAGAIN;
    struct handler *h=malloc(sizeof *h);
    if(!h) return ENOMEM;
    pthread_mutex_lock(&registry);
    *h=(struct handler){prepare,parent,child,head,NULL};
    if(head) head->newer=h;
    head=h;
    pthread_mutex_unlock(&registry);
    return 0;
}
static void fork_handlers(int stage) {
    if(stage<0) {
        pthread_mutex_lock(&fork_lock);
        pthread_mutex_lock(&registry);
        snapshot=head;
        pthread_mutex_unlock(&registry);
        for(struct handler *h=snapshot;h;h=h->older) if(h->prepare) h->prepare();
        pthread_mutex_lock(&registry);
        return;
    }
    if(!stage) {
        pthread_t t=pthread_self();
        t->tid=gettid();
        t->cancel=0;
        detached=NULL;
        registry=(pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
        fork_lock=(pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
    } else pthread_mutex_unlock(&registry);
    struct handler *last=snapshot,*h=last;
    if(stage) pthread_mutex_unlock(&fork_lock);
    if(!h) return;
    while(h->older) h=h->older;
    for(;;h=h->newer) {
        void (*fn)(void)=stage?h->parent:h->child;
        if(fn) fn();
        if(h==last) break;
    }
}

int pthread_getcpuclockid(pthread_t t,clockid_t *clock) {
    int tid=load(&t->tid);
    if(!tid) return ESRCH;
    *clock=~tid;
    return 0;
}
int pthread_getaffinity_np(pthread_t t,size_t len,cpu_set_t *set) {
    int tid=load(&t->tid);
    if(!tid) return ESRCH;
    return sched_getaffinity(tid,len,set)<0?errno:0;
}
int pthread_setaffinity_np(pthread_t t,size_t len,const cpu_set_t *set) {
    int tid=load(&t->tid);
    if(!tid) return ESRCH;
    return sched_setaffinity(tid,len,set)<0?errno:0;
}

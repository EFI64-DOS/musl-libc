// SPDX-License-Identifier: GPL-2.0-only
#include <unistd.h>
#include <stdlib.h>
#include <time.h>
#include "syscall.h"

int errno;
static intptr_t raw(uintptr_t n,uintptr_t a,uintptr_t b,uintptr_t c) {
    register uintptr_t first __asm__("r10")=a;
    register uintptr_t third __asm__("r8")=c;
    __asm__ volatile("syscall":"+a"(n),"+r"(first),"+d"(b),"+r"(third)
                     ::"rcx","r9","r11","memory","cc");
    return n;
}
intptr_t edos_call(uintptr_t n,uintptr_t a,uintptr_t b,uintptr_t c) {
    intptr_t rc=raw(n,a,b,c);
    return rc<0 ? -raw(SYS_ERROR,0,0,0) : rc;
}
pid_t fork(void) { return syscall(SYS_FORK); }
int nanosleep(const struct timespec *req,struct timespec *rem) {
    return syscall(SYS_SLEEP,req,rem);
}
_Noreturn void _Exit(int status) {
    raw(SYS_EXIT_GROUP,status,0,0);
    __builtin_trap();
}

extern int main(int,char **,char **);
_Noreturn void _start(int argc,char **argv,void *api) {
    char **env=(void *)raw(SYS_ENVIRON,0,0,0);
    _Exit(main(argc,argv,env));
}

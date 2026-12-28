// SPDX-License-Identifier: MIT
#pragma once
#include "edos_syscall.h"
// EDOS negative results use SYS_ERROR. This profile only returns integers,
// never pointers through musl's 32-bit long on the COFF target.
long __syscall_ret(unsigned long);
intptr_t edos_call(uintptr_t,uintptr_t,uintptr_t,uintptr_t);
#define SYS_write SYS_WRITE
#define SYS_read SYS_READ
#define SYS_execve SYS_EXECVE
#define SYS_getpid SYS_GETPID
#define SYS_getuid SYS_GETUID
#define SYS_chdir SYS_CHDIR
#define SYS_kill SYS_KILL
#define SYS_setpgid SYS_SETPGID
#define call0(n) edos_call(n,0,0,0)
#define call1(n,a) edos_call(n,(uintptr_t)(a),0,0)
#define call2(n,a,b) edos_call(n,(uintptr_t)(a),(uintptr_t)(b),0)
#define call3(n,a,b,c) edos_call(n,(uintptr_t)(a),(uintptr_t)(b),(uintptr_t)(c))
#define dispatch(_0,_1,_2,_3,fn,...) fn
#define __syscall(...) dispatch(__VA_ARGS__,call3,call2,call1,call0)(__VA_ARGS__)
#define syscall(...) __syscall_ret(__syscall(__VA_ARGS__))
#define syscall_cp syscall
#define sys_wait4_cp(pid,status,options,usage) syscall(SYS_WAITPID,pid,status,options)

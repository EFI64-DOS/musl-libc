// SPDX-License-Identifier: MIT
#pragma once
#include <sys/types.h>
pid_t getpid(void);
uid_t getuid(void);
pid_t fork(void);
int execve(const char *,char *const [],char *const []);
int chdir(const char *);
int setpgid(pid_t,pid_t);
ssize_t write(int,const void *,size_t);
ssize_t read(int,void *,size_t);
unsigned sleep(unsigned);
_Noreturn void _exit(int);

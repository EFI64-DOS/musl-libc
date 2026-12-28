// SPDX-License-Identifier: MIT
#pragma once
#include <unistd.h>
#include <fcntl.h>
#include <sys/uio.h>
#define sys_open open
#define SYS_close close
#define SYS_read read
#define SYS_readv readv
#define SYS_writev writev
#define SYS_fcntl fcntl
#define SYS_ioctl(fd,op,data) (isatty(fd)?0:-1)
#define __syscall(fn,...) fn(__VA_ARGS__)
#define syscall(fn,...) fn(__VA_ARGS__)

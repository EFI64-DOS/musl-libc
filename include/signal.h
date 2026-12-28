// SPDX-License-Identifier: MIT
#pragma once
#include <sys/types.h>
#define SIGTERM 15
#define SIGKILL 9
int kill(pid_t,int);

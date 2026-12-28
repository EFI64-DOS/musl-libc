// SPDX-License-Identifier: MIT
#pragma once
#include <sys/types.h>
#define WNOHANG 1
pid_t waitpid(pid_t,int *,int);

// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
struct timespec { int64_t tv_sec; int32_t tv_nsec,pad; };
int nanosleep(const struct timespec *,struct timespec *);

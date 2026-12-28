// SPDX-License-Identifier: MIT
#include "stdio_impl.h"
#define do_putc(c,f) putc_unlocked(c,f)

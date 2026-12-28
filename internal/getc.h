// SPDX-License-Identifier: MIT
#include "stdio_impl.h"
#define do_getc(f) getc_unlocked(f)

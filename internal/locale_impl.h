// SPDX-License-Identifier: MIT
#pragma once
#include <locale.h>
#include "libc.h"
#define CURRENT_LOCALE (&libc.global_locale)
#define CURRENT_UTF8 1
#define LCTRANS_CUR(msg) (msg)
#define LCTRANS(msg,lc,loc) (msg)
#undef MB_CUR_MAX
#define MB_CUR_MAX 4
#define __lctrans_cur(s) (s)
#define C_LOCALE CURRENT_LOCALE
char *__nl_langinfo_l(int,locale_t);
struct __locale_map { const void *map; size_t map_size; char name[24]; };
size_t __strftime_l(char *,size_t,const char *,const struct tm *,locale_t);

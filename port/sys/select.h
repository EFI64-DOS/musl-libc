// SPDX-License-Identifier: MIT
#pragma once
#define __NEED_suseconds_t
#define __NEED_time_t
#define __NEED_struct_timeval
#define __NEED_sigset_t
#include <bits/alltypes.h>
#define FD_SETSIZE 64
typedef struct { unsigned bits[2]; } fd_set;
#define FD_SET(n,s) ((s)->bits[(n)/32]|=1u<<((n)%32))
#define FD_CLR(n,s) ((s)->bits[(n)/32]&=~(1u<<((n)%32)))
#define FD_ISSET(n,s) (!!((s)->bits[(n)/32]&(1u<<((n)%32))))
#define FD_ZERO(s) do { fd_set *_s=(s); _s->bits[0]=_s->bits[1]=0; } while (0)
int select(int,fd_set *,fd_set *,fd_set *,struct timeval *);

// SPDX-License-Identifier: MIT
#pragma once
#define a_ctz_64(x) __builtin_ctzll(x)
#define a_and_64(p,v) __atomic_fetch_and(p,v,__ATOMIC_SEQ_CST)
#define a_or_64(p,v) __atomic_fetch_or(p,v,__ATOMIC_SEQ_CST)
#define a_crash() __builtin_trap()
#define a_clz_64(x) __builtin_clzll(x)
#define a_ctz_l(x) __builtin_ctzll(x)

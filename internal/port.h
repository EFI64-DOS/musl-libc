// SPDX-License-Identifier: MIT
#pragma once
#define hidden
#define weak
#define weak_alias(old,name) extern __typeof__(old) name __attribute__((alias(#old)))
#define __DEFINED_struct__IO_FILE
#define __lseek lseek
#include <features.h>
#include <stddef.h>
#include <time.h>
#define __environ environ
#define __clock_gettime clock_gettime
char *__strchrnul(const char *,int);
char *__stpcpy(char *,const char *);
char *__stpncpy(char *,const char *,size_t);
void *__memrchr(const void *,int,size_t);
int __putenv(char *, size_t, char *);
void __qsort_r(void *,size_t,size_t,int (*)(const void *,const void *,void *),void *);
struct tm *__gmtime_r(const time_t *,struct tm *);
char *__asctime_r(const struct tm *,char *);
#include <stdint.h>

// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
size_t strlen(const char *);
int strcmp(const char *,const char *);
int strncmp(const char *,const char *,size_t);
void *memset(void *,int,size_t);
void *memcpy(void *restrict,const void *restrict,size_t);

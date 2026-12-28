// SPDX-License-Identifier: GPL-2.0-only
#include "os_api.h"
#include <errno.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

char *getcwd(char *buf,size_t size) {
    char path[256];
    if (efi64dos_syscall(SYS_GETCWD,0,(uintptr_t)path,sizeof path)<0) {
        errno=efi64dos_syscall(SYS_ERROR,0,0,0);
        return NULL;
    }
    const char *name=!strncmp(path,"C:",2)?path+2:path;
    size_t len=strlen(name)+1;
    if (!buf && !size) size=len;
    if (len>size) {errno=size?ERANGE:EINVAL;return NULL;}
    if (!buf) buf=malloc(size);
    return buf?memcpy(buf,name,len):NULL;
}

int chdir(const char *path) {
    if (efi64dos_syscall(SYS_CHDIR,(uintptr_t)path,0,0)>=0) return 0;
    errno=efi64dos_syscall(SYS_ERROR,0,0,0);
    return -1;
}

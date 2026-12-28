// SPDX-License-Identifier: MIT
#include <errno.h>
#include <sys/utsname.h>

int uname(struct utsname *u) {
    if (!u) { errno = EFAULT; return -1; }
    *u = (struct utsname){
        .sysname = "EFI64-DOS", .nodename = "efi64-dos",
        .release = "0.1", .version = "EDOS-1", .machine = "x86_64"
    };
    return 0;
}

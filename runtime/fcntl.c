// SPDX-License-Identifier: GPL-2.0-only
#include "os_api.h"
#include <fcntl.h>
#include <stdarg.h>
extern int edos_fcntl(int,int,int);

int fcntl(int fd, int cmd, ...) {
    int value = 0;
    if (cmd == F_SETFD || cmd == F_SETFL || cmd == F_DUPFD || cmd == F_DUPFD_CLOEXEC) {
        va_list args;
        va_start(args, cmd);
        value = va_arg(args, int);
        va_end(args);
    }
    return edos_fcntl(fd,cmd,value);
}


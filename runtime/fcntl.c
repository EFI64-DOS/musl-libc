// SPDX-License-Identifier: MIT
#include "os_api.h"
#include <fcntl.h>
#include <errno.h>
#include <stdarg.h>
extern int edos_fcntl(int,int,int);

int fcntl(int fd, int cmd, ...) {
    if (cmd==F_GETLK || cmd==F_SETLK || cmd==F_SETLKW) {
        va_list args;
        va_start(args,cmd);
        struct flock *l=va_arg(args,struct flock *);
        va_end(args);
        if (!l) { errno=EFAULT; return -1; }
        OsRecordLock req={l->l_start,l->l_len,l->l_type,l->l_whence,0,0};
        unsigned op=cmd==F_GETLK?OS_QUERY_LOCK:cmd==F_SETLK?OS_TRY_LOCK:OS_WAIT_LOCK;
        if (efi64dos_syscall(SYS_RECORD_LOCK,fd,op,(uintptr_t)&req)<0) {
            errno=efi64dos_syscall(SYS_ERROR,0,0,0);
            return -1;
        }
        if (op==OS_QUERY_LOCK) {
            l->l_type=req.type;
            if (req.type!=OS_UNLOCK) {
                l->l_pid=req.pid;
                l->l_whence=req.whence;
                l->l_start=req.start;
                l->l_len=req.length;
            }
        }
        return 0;
    }
    int value = 0;
    if (cmd == F_SETFD || cmd == F_SETFL || cmd == F_DUPFD || cmd == F_DUPFD_CLOEXEC) {
        va_list args;
        va_start(args, cmd);
        value = va_arg(args, int);
        va_end(args);
    }
    return edos_fcntl(fd,cmd,value);
}


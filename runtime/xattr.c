// SPDX-License-Identifier: MIT
#include <os_api.h>
#include <sys/xattr.h>
#include <errno.h>

static ssize_t attr(unsigned op,const char *path,int fd,const char *name,
                    const void *value,size_t size,unsigned flags,int by_fd) {
    OsXattr arg={(uintptr_t)path,(uintptr_t)name,(uintptr_t)value,size,fd,op,flags,by_fd};
    intptr_t r=efi64dos_syscall(SYS_XATTR,(uintptr_t)&arg,0,0);
    if (r<0) errno=efi64dos_syscall(SYS_ERROR,0,0,0);
    return r;
}

// FUSE mounts do not yet expose symbolic links.
#define ATTR_API(prefix,type,path,fd,by_fd) \
int prefix##setxattr(type p,const char *name,const void *v,size_t n,int flags) { \
    return attr(OS_XSET,path,fd,name,v,n,flags,by_fd); \
} \
ssize_t prefix##getxattr(type p,const char *name,void *v,size_t n) { \
    return attr(OS_XGET,path,fd,name,v,n,0,by_fd); \
} \
ssize_t prefix##listxattr(type p,char *v,size_t n) { \
    return attr(OS_XLIST,path,fd,NULL,v,n,0,by_fd); \
} \
int prefix##removexattr(type p,const char *name) { \
    return attr(OS_XREMOVE,path,fd,name,NULL,0,0,by_fd); \
}
ATTR_API(,const char *,p,-1,0)
ATTR_API(l,const char *,p,-1,0)
ATTR_API(f,int,NULL,p,1)

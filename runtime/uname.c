// SPDX-License-Identifier: MIT
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/utsname.h>
#include <unistd.h>

static int valid_host(const char *name,size_t n) {
    if (!name || !n || n>63 || name[0]=='-' || name[n-1]=='-') return 0;
    for (size_t i=0;i<n;i++)
        if (!name[i] || !strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-",name[i]))
            return 0;
    return 1;
}

int gethostname(char *buf,size_t len) {
    char name[66]="efi64-dos";
    int saved=errno;
    int fd=open("C:/etc/hostname",O_RDONLY);
    if (fd>=0) {
        ssize_t n=read(fd,name,sizeof name-1);
        close(fd);
        if (n<0) return -1;
        name[n]=0;
        name[strcspn(name,"\r\n")]=0;
        if (!valid_host(name,strlen(name))) {errno=EINVAL;return -1;}
    } else if (errno!=ENOENT) return -1;
    if (strlen(name)>=len) {errno=ENAMETOOLONG;return -1;}
    strcpy(buf,name);
    errno=saved;
    return 0;
}

int sethostname(const char *name,size_t len) {
    if (geteuid()) {errno=EPERM;return -1;}
    if (!valid_host(name,len)) {errno=EINVAL;return -1;}
    const char *tmp="C:/etc/hostname.new";
    int fd=open(tmp,O_CREAT|O_EXCL|O_WRONLY,0644);
    if (fd<0) return -1;
    char line[64];
    memcpy(line,name,len);
    line[len]='\n';
    ssize_t n=write(fd,line,len+1);
    int rc=close(fd);
    if (n==(ssize_t)len+1 && !rc && !rename(tmp,"C:/etc/hostname")) return 0;
    int err=n>=0 && n!=(ssize_t)len+1 ? EIO : errno;
    unlink(tmp);
    errno=err;
    return -1;
}

int uname(struct utsname *u) {
    if (!u) { errno = EFAULT; return -1; }
    *u = (struct utsname){
        .sysname = "EFI64-DOS", .nodename = "efi64-dos",
        .release = "0.1", .version = "EDOS-1", .machine = "x86_64"
    };
    return gethostname(u->nodename,sizeof u->nodename);
}

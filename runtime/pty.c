// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include <pty.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int posix_openpt(int flags) { return open("/dev/ptmx",flags); }

// The kernel assigns slave ownership when creating the master.
int grantpt(int fd) {
    unsigned id;
    return ioctl(fd,TIOCGPTN,&id);
}
int unlockpt(int fd) {
    int locked=0;
    return ioctl(fd,TIOCSPTLCK,&locked);
}
int ptsname_r(int fd,char *path,size_t size) {
    unsigned id;
    if (ioctl(fd,TIOCGPTN,&id)<0) return errno;
    int len=snprintf(path,size,"/dev/pts/%u",id);
    return len<0 || (size_t)len>=size ? ERANGE:0;
}
char *ptsname(int fd) {
    static char path[32];
    int rc=ptsname_r(fd,path,sizeof path);
    if (rc) { errno=rc; return NULL; }
    return path;
}
int tcgetwinsize(int fd,struct winsize *w) { return ioctl(fd,TIOCGWINSZ,w); }
int tcsetwinsize(int fd,const struct winsize *w) { return ioctl(fd,TIOCSWINSZ,w); }

int openpty(int *master,int *slave,char *name,const struct termios *mode,const struct winsize *size) {
    int m=posix_openpt(O_RDWR|O_NOCTTY);
    if (m<0) return -1;
    char path[32];
    int t=-1,err;
    if (grantpt(m)<0 || unlockpt(m)<0) goto failed;
    if ((err=ptsname_r(m,path,sizeof path))) { errno=err; goto failed; }
    t=open(path,O_RDWR|O_NOCTTY);
    if (t<0 || (mode && tcsetattr(t,TCSANOW,mode)) || (size && tcsetwinsize(t,size))) goto failed;
    if (name) strcpy(name,path);
    *master=m; *slave=t;
    return 0;
failed:
    err=errno;
    if (t>=0) close(t);
    close(m);
    errno=err;
    return -1;
}
int forkpty(int *master,char *name,const struct termios *mode,const struct winsize *size) {
    int m,t;
    if (openpty(&m,&t,name,mode,size)) return -1;
    int pid=fork();
    if (!pid) {
        close(m);
        if (setpgid(0,0)<0 || ioctl(t,TIOCSCTTY,0)<0) _exit(126);
        for (int fd=0;fd<3;fd++) if (dup2(t,fd)<0) _exit(126);
        if (t>2) close(t);
    } else {
        int saved=errno;
        close(t);
        if (pid<0) { close(m); errno=saved; }
        else *master=m;
    }
    return pid;
}

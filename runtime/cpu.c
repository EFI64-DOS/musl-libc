// SPDX-License-Identifier: MIT
#include <asm/prctl.h>
#include <errno.h>
#include <os_api.h>
#include <sched.h>
#include <string.h>
#include <sys/sysinfo.h>
#include <time.h>
#include <unistd.h>

static int cpu_count(int index) {
    unsigned counts[2];
    if(arch_prctl(ARCH_EDOS_CPU_COUNTS,(uintptr_t)counts)<0) return -1;
    return counts[index];
}
int get_nprocs(void) { return cpu_count(0); }
int get_nprocs_conf(void) { return cpu_count(1); }
long sysconf(int key) {
    switch(key) {
    case _SC_ARG_MAX: return 65536; /* kernel user.c ARG_SPACE, including environment */
    case _SC_NPROCESSORS_ONLN: return get_nprocs();
    case _SC_NPROCESSORS_CONF: return get_nprocs_conf();
    case _SC_CLK_TCK: return CLOCKS_PER_SEC;
    case _SC_PAGESIZE: return 4096;
    case _SC_OPEN_MAX: return OS_FD_LIMIT;
    case _SC_NGROUPS_MAX: return 1;
    case _SC_GETPW_R_SIZE_MAX: return 1024;
    default: errno=EINVAL; return -1;
    }
}

int sched_getaffinity(pid_t tid,size_t len,cpu_set_t *set) {
    unsigned arg[2]={tid,0};
    if(!len) {errno=EINVAL;return -1;}
    if(!set) {errno=EFAULT;return -1;}
    if(arch_prctl(ARCH_EDOS_GET_AFFINITY,(uintptr_t)arg)<0) return -1;
    if(len<sizeof(unsigned) && (arg[1]>>(8*len))) {errno=EINVAL;return -1;}
    memset(set,0,len);
    memcpy(set,arg+1,len<sizeof(unsigned)?len:sizeof(unsigned));
    return 0;
}
int sched_setaffinity(pid_t tid,size_t len,const cpu_set_t *set) {
    unsigned arg[2]={tid,0};
    if(!len) {errno=EINVAL;return -1;}
    if(!set) {errno=EFAULT;return -1;}
    memcpy(arg+1,set,len<sizeof(unsigned)?len:sizeof(unsigned));
    return arch_prctl(ARCH_EDOS_SET_AFFINITY,(uintptr_t)arg);
}

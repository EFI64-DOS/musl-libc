// SPDX-License-Identifier: MIT
// EDOS SYS_STAT wire layout
struct stat {
    short st_dev;
    unsigned short st_ino;
    mode_t st_mode;
    unsigned short st_nlink, st_uid, st_gid;
    short st_rdev;
    long st_size;
    struct timespec st_atim,st_mtim,st_ctim;
    long st_blksize,st_blocks,st_spare4[2];
};

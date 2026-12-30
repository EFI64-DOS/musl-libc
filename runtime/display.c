// SPDX-License-Identifier: MIT
#include <edos_display.h>
#include <string.h>

static int clamp(int n,int max) { return n<0?0:n<max?n:max-1; }

int edos_display_open(EdosDisplay *d,int width,int height) {
    if (d->active || width<=0 || height<=0 || width>4096 || height>4096) return 0;
    OsWindowEvent e;
    int gui=efi64dos_syscall(SYS_WINDOW_TTY,WT_POLL,0,(uintptr_t)&e)>=0;
    if (!gui) {
        if (!fb_width() || !fb_height() || efi64dos_syscall(SYS_FB_DAMAGE,0,1,0)<0) return 0;
        fb_clear(0);
        OsDamage all={0,0,fb_width(),fb_height()};
        efi64dos_syscall(SYS_FB_DAMAGE,(uintptr_t)&all,0,0);
    }
    *d=(EdosDisplay){1,gui,width,height,width/2,height/2,0};
    return 1;
}
int edos_display_present(EdosDisplay *d,const char *title,const void *pixels,int pitch) {
    if (!d->active || !pixels || pitch<d->width*4 || pitch>16384 || (pitch&3)) return 0;
    if (d->windowed) {
        OsPixelSurface s={(uintptr_t)pixels,d->width,d->height,pitch,{0}};
        if (title) strncpy(s.title,title,sizeof s.title-1);
        return !efi64dos_syscall(SYS_WINDOW_TTY,WT_SURFACE,0,(uintptr_t)&s);
    }
    int w=d->width,h=d->height;
    if (w>(int)fb_width()) w=fb_width();
    if (h>(int)fb_height()) h=fb_height();
    OsDamage rect={(fb_width()-w)/2,(fb_height()-h)/2,w,h};
    if (pitch==w*4) fb_blit(rect.x,rect.y,w,h,pixels);
    else for (int i=0;i<h;i++) fb_blit(rect.x,rect.y+i,w,1,(const uint32_t *)pixels+i*(pitch/4));
    return !efi64dos_syscall(SYS_FB_DAMAGE,(uintptr_t)&rect,0,0);
}
int edos_display_poll(EdosDisplay *d,OsWindowEvent *event) {
    if (!d->active) return 0;
    if (d->windowed) return efi64dos_syscall(SYS_WINDOW_TTY,WT_POLL,0,(uintptr_t)event)==1;
    KbdEvent key;
    if (kbd_poll_event(&key)==1) {
        *event=(OsWindowEvent){OS_KEY,key.key,key.pressed};
        return 1;
    }
    OsMouse m;
    if (efi64dos_syscall(SYS_MOUSE,(uintptr_t)&m,0,0)!=1 ||
        (!m.dx && !m.dy && m.buttons==d->buttons)) return 0;
    *event=(OsWindowEvent){OS_POINTER,clamp(d->x+m.dx,d->width) |
        (clamp(d->y+m.dy,d->height)<<16),m.buttons};
    return 1;
}
void edos_display_close(EdosDisplay *d) {
    if (!d->active) return;
    if (d->windowed) efi64dos_syscall(SYS_WINDOW_TTY,WT_PUBLISH,0,0);
    else {
        fb_clear(0);
        OsDamage all={0,0,fb_width(),fb_height()};
        efi64dos_syscall(SYS_FB_DAMAGE,(uintptr_t)&all,0,0);
        efi64dos_syscall(SYS_FB_DAMAGE,0,0,0);
        edos_tty_raw(0);
    }
    d->active=0;
}

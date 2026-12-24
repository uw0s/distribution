// SPDX-License-Identifier: GPL-2.0
// SM-T295 (gtolte): ft5x06 touchscreen -> absolute virtual mouse for SDL2/ES
// on KMSDRM. SDL2's evdev touchscreen path passes window=NULL to
// SDL_SendTouch(), so it never synthesizes mouse events for ES. Expose the
// touchscreen as an absolute mouse instead; ES rotates the coordinates itself
// via ScreenRotate.
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#define SCR_W 800
#define SCR_H 1280

static int find_touch(char *path, size_t n)
{
    DIR *d = opendir("/sys/class/input");
    if (!d) return -1;
    struct dirent *de;
    while ((de = readdir(d))) {
        if (strncmp(de->d_name, "event", 5) != 0) continue;
        char namef[300], name[256] = {0};
        snprintf(namef, sizeof(namef), "/sys/class/input/%s/device/name", de->d_name);
        FILE *f = fopen(namef, "r");
        if (!f) continue;
        if (fgets(name, sizeof(name), f) &&
            (strstr(name, "ft5x06") || strstr(name, "ft8201") || strstr(name, "ft5"))) {
            fclose(f);
            snprintf(path, n, "/dev/input/%s", de->d_name);
            closedir(d);
            return 0;
        }
        fclose(f);
    }
    closedir(d);
    return -1;
}

static int make_uinput(void)
{
    int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0) { perror("open /dev/uinput"); return -1; }
    if (ioctl(fd, UI_SET_EVBIT, EV_KEY) < 0 ||
        ioctl(fd, UI_SET_KEYBIT, BTN_LEFT) < 0 ||
        ioctl(fd, UI_SET_EVBIT, EV_ABS) < 0 ||
        ioctl(fd, UI_SET_ABSBIT, ABS_X) < 0 ||
        ioctl(fd, UI_SET_ABSBIT, ABS_Y) < 0) {
        perror("uinput capability setup");
        close(fd);
        return -1;
    }
    struct uinput_abs_setup ax, ay;
    memset(&ax, 0, sizeof(ax));
    ax.code = ABS_X;
    ax.absinfo.minimum = 0;
    ax.absinfo.maximum = SCR_W - 1;
    ax.absinfo.fuzz = 0;
    ax.absinfo.flat = 0;
    ax.absinfo.resolution = 0;
    ay = ax;
    ay.code = ABS_Y;
    ay.absinfo.maximum = SCR_H - 1;
    if (ioctl(fd, UI_ABS_SETUP, &ax) < 0 || ioctl(fd, UI_ABS_SETUP, &ay) < 0) {
        perror("UI_ABS_SETUP");
        close(fd);
        return -1;
    }
    struct uinput_setup us;
    memset(&us, 0, sizeof(us));
    us.id.bustype = BUS_USB;
    us.id.vendor = 0x1209;
    us.id.product = 0x0001;
    us.id.version = 1;
    snprintf(us.name, sizeof(us.name), "gtolte-touchmouse");
    if (ioctl(fd, UI_DEV_SETUP, &us) < 0) { perror("UI_DEV_SETUP"); close(fd); return -1; }
    if (ioctl(fd, UI_DEV_CREATE) < 0) { perror("UI_DEV_CREATE"); close(fd); return -1; }
    return fd;
}

static void emit(int fd, int type, int code, int val)
{
    struct input_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = type; ev.code = code; ev.value = val;
    write(fd, &ev, sizeof(ev));
}

static void syn(int fd) { emit(fd, EV_SYN, SYN_REPORT, 0); }

int main(void)
{
    char tpath[300];
    if (find_touch(tpath, sizeof(tpath)) < 0) {
        fprintf(stderr, "touchscreen not found\n");
        return 1;
    }
    int tfd = open(tpath, O_RDONLY | O_NONBLOCK);
    if (tfd < 0) { perror("open touch"); return 1; }
    int ufd = make_uinput();
    if (ufd < 0) return 1;
    usleep(200000);

    int cur_x = 0, cur_y = 0;
    int touching = 0, down = 0, moved = 0, pending_down = 0, pending_up = 0;
    printf("gtolte-touchmouse: %s -> absolute uinput %dx%d\n", tpath, SCR_W, SCR_H);
    fflush(stdout);

    for (;;) {
        struct input_event evs[32];
        ssize_t len = read(tfd, evs, sizeof(evs));
        if (len < 0) {
            if (errno == EINTR || errno == EAGAIN) { usleep(5000); continue; }
            perror("read touch"); break;
        }
        int n = len / (ssize_t)sizeof(struct input_event);
        for (int i = 0; i < n; i++) {
            struct input_event *e = &evs[i];
            if (e->type == EV_ABS) {
                if (e->code == ABS_X || e->code == ABS_MT_POSITION_X) {
                    cur_x = e->value; if (cur_x < 0) cur_x = 0; if (cur_x >= SCR_W) cur_x = SCR_W - 1;
                    moved = 1;
                } else if (e->code == ABS_Y || e->code == ABS_MT_POSITION_Y) {
                    cur_y = e->value; if (cur_y < 0) cur_y = 0; if (cur_y >= SCR_H) cur_y = SCR_H - 1;
                    moved = 1;
                }
            } else if (e->type == EV_KEY && e->code == BTN_TOUCH) {
                if (e->value) { touching = 1; pending_down = 1; }
                else { touching = 0; pending_up = 1; }
            } else if (e->type == EV_SYN && e->code == SYN_REPORT) {
                if (pending_down) {
                    pending_down = 0;
                    emit(ufd, EV_ABS, ABS_X, cur_x);
                    emit(ufd, EV_ABS, ABS_Y, cur_y);
                    syn(ufd);
                    if (!down) { emit(ufd, EV_KEY, BTN_LEFT, 1); syn(ufd); down = 1; }
                    moved = 0;
                } else if (down && moved) {
                    emit(ufd, EV_ABS, ABS_X, cur_x);
                    emit(ufd, EV_ABS, ABS_Y, cur_y);
                    syn(ufd);
                    moved = 0;
                }
                if (pending_up) {
                    pending_up = 0;
                    if (down) { emit(ufd, EV_KEY, BTN_LEFT, 0); syn(ufd); down = 0; }
                }
            }
        }
    }
    ioctl(ufd, UI_DEV_DESTROY);
    close(ufd); close(tfd);
    return 0;
}

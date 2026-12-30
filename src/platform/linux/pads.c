/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 xesf */
/* Gamepads of the Linux backend, read from the kernel's evdev nodes
 * (/dev/input/event*) with no library. The system's udev rules give the
 * user at the seat the right to read a pad's node.
 *
 * A device with absolute axes and the lower face button is a pad. All of
 * them are read: on the Steam Deck the one that carries the input is Steam
 * Input's virtual X-Box 360 pad (a "Gamepad" controller layout), next to
 * others that stay silent. The nodes are looked for again every 2 s, for
 * pads plugged in later. Based on the pads of the Silver engine (same
 * author). */
#include "pads.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "core/xf_log.h"

#define MAX_PADS 8
#define RESCAN_MS 2000
#define VENDOR_MICROSOFT 0x045E
#define VENDOR_VALVE 0x28DE

#define LONG_BITS (8 * (int)sizeof(long))
#define BIT_WORDS(n) (((n) + LONG_BITS - 1) / LONG_BITS)
#define TEST_BIT(bits, n) (((bits)[(n) / LONG_BITS] >> ((n) % LONG_BITS)) & 1)

static const int g_axes[] = { ABS_X, ABS_Y, ABS_RX, ABS_RY, ABS_HAT0X, ABS_HAT0Y };
#define AXES ((int)XF_COUNT(g_axes))
#define AXIS_HAT_X 4
#define AXIS_HAT_Y 5

typedef struct {
    int open, fd;
    char path[300];
    int xbox; /* BTN_X (0x133) is the left face button */
    struct input_absinfo info[AXES];
    int value[AXES];
    u32 keys; /* PAD_* bits held, without the hat */
} pad;

static pad g_pads[MAX_PADS];
static u32 g_scan_at;
static int g_scanned;
static u32 g_sent;  /* what the game knows to be down */
static u32 g_stale; /* held since before the window had the focus */
static int g_focused = 1;

static int button_of(const pad *p, int code)
{
    switch (code) {
    case BTN_SOUTH: return PAD_A;
    case BTN_EAST: return PAD_B;
    /* 0x133 is both BTN_NORTH and BTN_X, 0x134 BTN_WEST and BTN_Y. The
     * X-Box driver, and Steam's virtual pad after it, send BTN_X for the
     * left button; drivers that follow the kernel's gamepad document send
     * BTN_NORTH for the upper one. */
    case BTN_NORTH: return p->xbox ? PAD_X : PAD_Y;
    case BTN_WEST: return p->xbox ? PAD_Y : PAD_X;
    case BTN_TL: return PAD_L1;
    case BTN_TR: return PAD_R1;
    case BTN_SELECT: return PAD_SELECT;
    case BTN_START: return PAD_START;
    case BTN_DPAD_LEFT: return PAD_LEFT;
    case BTN_DPAD_RIGHT: return PAD_RIGHT;
    case BTN_DPAD_UP: return PAD_UP;
    case BTN_DPAD_DOWN: return PAD_DOWN;
    default: return -1; /* BTN_MODE, the Steam button, is the system's */
    }
}

static u32 held(void)
{
    u32 bits = 0;
    int i;
    for (i = 0; i < MAX_PADS; i++) {
        const pad *p = &g_pads[i];
        if (!p->open)
            continue;
        bits |= p->keys;
        bits |= p->value[AXIS_HAT_X] < 0 ? 1u << PAD_LEFT : p->value[AXIS_HAT_X] > 0 ? 1u << PAD_RIGHT : 0;
        bits |= p->value[AXIS_HAT_Y] < 0 ? 1u << PAD_UP : p->value[AXIS_HAT_Y] > 0 ? 1u << PAD_DOWN : 0;
    }
    return bits;
}

/* Tells the game what changed. */
static void send(void (*button)(int which, int down))
{
    u32 now = held(), changed;
    int b;
    g_stale &= now;
    now = g_focused ? now & ~g_stale : 0;
    changed = now ^ g_sent;
    g_sent = now;
    for (b = 0; changed; b++, changed >>= 1)
        if (changed & 1)
            button(b, (now >> b) & 1);
}

/* Reads every button and axis again: on opening, and when the kernel's
 * queue ran over. */
static void sync_pad(pad *p)
{
    unsigned long keys[BIT_WORDS(KEY_MAX + 1)];
    int i, code;
    memset(keys, 0, sizeof(keys));
    ioctl(p->fd, EVIOCGKEY(sizeof(keys)), keys);
    p->keys = 0;
    for (code = BTN_MISC; code < KEY_MAX; code++) {
        int b = TEST_BIT(keys, code) ? button_of(p, code) : -1;
        if (b >= 0)
            p->keys |= 1u << b;
    }
    for (i = 0; i < AXES; i++) {
        struct input_absinfo info;
        if (ioctl(p->fd, EVIOCGABS(g_axes[i]), &info) == 0)
            p->value[i] = info.value;
    }
}

static void try_pad(const char *path)
{
    unsigned long ev[BIT_WORDS(EV_MAX + 1)], keys[BIT_WORDS(KEY_MAX + 1)], axes[BIT_WORDS(ABS_MAX + 1)];
    struct input_id id;
    char name[128];
    pad *p = NULL;
    int fd, i;
    for (i = 0; i < MAX_PADS; i++) {
        if (g_pads[i].open && strcmp(g_pads[i].path, path) == 0)
            return;
        if (!p && !g_pads[i].open)
            p = &g_pads[i];
    }
    if (!p || (fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC)) < 0)
        return;
    memset(ev, 0, sizeof(ev));
    memset(keys, 0, sizeof(keys));
    memset(axes, 0, sizeof(axes));
    if (ioctl(fd, EVIOCGBIT(0, sizeof(ev)), ev) < 0 || !TEST_BIT(ev, EV_ABS) || !TEST_BIT(ev, EV_KEY) ||
        ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) < 0 || !TEST_BIT(keys, BTN_SOUTH) ||
        ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(axes)), axes) < 0) {
        close(fd);
        return;
    }
    memset(p, 0, sizeof(*p));
    p->open = 1;
    p->fd = fd;
    snprintf(p->path, sizeof(p->path), "%s", path);
    memset(name, 0, sizeof(name));
    memset(&id, 0, sizeof(id));
    ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name);
    ioctl(fd, EVIOCGID, &id);
    p->xbox = id.vendor == VENDOR_MICROSOFT || id.vendor == VENDOR_VALVE || strstr(name, "X-Box") ||
              strstr(name, "Xbox");
    for (i = 0; i < AXES; i++)
        if (TEST_BIT(axes, g_axes[i]))
            ioctl(fd, EVIOCGABS(g_axes[i]), &p->info[i]);
    sync_pad(p);
    xf_info("gamepad: %s (%s, %04x:%04x)", name, path, id.vendor, id.product);
}

static void scan(void)
{
    DIR *d = opendir("/dev/input");
    struct dirent *de;
    if (!d)
        return;
    while ((de = readdir(d)) != NULL) {
        char path[300];
        if (strncmp(de->d_name, "event", 5) != 0)
            continue;
        snprintf(path, sizeof(path), "/dev/input/%s", de->d_name);
        try_pad(path);
    }
    closedir(d);
}

static void close_pad(pad *p)
{
    close(p->fd);
    xf_info("gamepad gone: %s", p->path);
    memset(p, 0, sizeof(*p));
}

static void read_pad(pad *p, void (*button)(int which, int down))
{
    struct input_event ev[64];
    for (;;) {
        ssize_t n = read(p->fd, ev, sizeof(ev));
        int i, k, count;
        if (n <= 0) {
            if (n == 0 || (errno != EAGAIN && errno != EINTR)) {
                close_pad(p); /* ENODEV: unplugged */
                send(button);
            }
            return;
        }
        count = (int)(n / (ssize_t)sizeof(ev[0]));
        for (i = 0; i < count; i++) {
            if (ev[i].type == EV_KEY) {
                int b = button_of(p, ev[i].code);
                if (b < 0)
                    continue;
                if (ev[i].value)
                    p->keys |= 1u << b;
                else
                    p->keys &= ~(1u << b);
                send(button);
            } else if (ev[i].type == EV_ABS) {
                for (k = 0; k < AXES; k++)
                    if (g_axes[k] == ev[i].code)
                        p->value[k] = ev[i].value;
                if (ev[i].code == ABS_HAT0X || ev[i].code == ABS_HAT0Y)
                    send(button);
            } else if (ev[i].type == EV_SYN && ev[i].code == SYN_DROPPED) {
                sync_pad(p);
                send(button);
            }
        }
    }
}

void pads_update(u32 now_ms, int focused, void (*button)(int which, int down))
{
    int i;
    if (!g_scanned || now_ms - g_scan_at >= RESCAN_MS) {
        scan();
        if (!g_scanned)
            g_stale = held(); /* the button that started the game */
        g_scanned = 1;
        g_scan_at = now_ms;
    }
    for (i = 0; i < MAX_PADS; i++)
        if (g_pads[i].open)
            read_pad(&g_pads[i], button);
    if (focused != g_focused) {
        g_focused = focused;
        g_stale = held();
        send(button);
    }
}

void pads_sticks(float out[4])
{
    int i, k;
    for (k = 0; k < 4; k++)
        out[k] = 0.0f;
    if (!g_focused)
        return;
    for (i = 0; i < MAX_PADS; i++)
        for (k = 0; k < 4 && g_pads[i].open; k++) {
            const struct input_absinfo *a = &g_pads[i].info[k];
            float half = ((float)a->maximum - (float)a->minimum) / 2.0f, v;
            if (half <= 0.0f)
                continue;
            v = ((float)g_pads[i].value[k] - (float)a->minimum) / half - 1.0f;
            if (v * v > out[k] * out[k])
                out[k] = v < -1.0f ? -1.0f : v > 1.0f ? 1.0f : v;
        }
}

void pads_close(void)
{
    int i;
    for (i = 0; i < MAX_PADS; i++)
        if (g_pads[i].open)
            close(g_pads[i].fd);
    memset(g_pads, 0, sizeof(g_pads));
    g_scanned = 0;
    g_sent = g_stale = 0;
}

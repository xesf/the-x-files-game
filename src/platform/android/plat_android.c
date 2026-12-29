/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 xesf */
/* Android backend (NDK): a NativeActivity through android_native_app_glue.
 * Its Java (platforms/android/java) is XFilesActivity, the NativeActivity
 * with a view for the on-screen keyboard to type into, and
 * LauncherActivity, the first page, which finds and copies the games.
 *
 *   Video     The frame is copied 1:1 into a window buffer of the frame's
 *             height (or width) with the screen's proportions, the rest
 *             black; the system's compositor scales that buffer to the
 *             screen with filtering. Posting waits for the display.
 *   Input     The touch screen moves the pointer and a short tap clicks,
 *             as on the Vita. Either stick moves the pointer, A clicks, B
 *             right-clicks, Start and Back are Escape, Select is F1, the
 *             d-pad moves between the things that take a click, X clicks
 *             too, Y shows the inventory, L1 and R1 step to the previous
 *             and next one. A mouse and a keyboard work as on a PC. A text
 *             field opens the on-screen keyboard when there is no
 *             physical one.
 *   Sound     One stereo AAudio stream at the engine's rate, pulled on
 *             AAudio's own thread.
 *
 * android_main calls main.c's main (built as xf_main) on the glue's
 * thread, so the engine's loop runs unchanged; plat_poll drains the
 * looper. In the background the app has no window: presenting waits for
 * it to come back, with the sound paused and the game's clock stopped.
 *
 * LauncherActivity gives the game's folder in the intent's "path": one the
 * player chose, or a copy in the app's folder on the internal storage or an
 * SD card. The saves go in the app's folder on the internal storage,
 * Android/data/<package>/files/saves/, wherever the game is. Based on the
 * Android backend of the Alone in the Dark engine (same author). */
#include <aaudio/AAudio.h>
#include <android/configuration.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>
#include <jni.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "platform/plat.h"

#define LOG_TAG "xfiles"
#define EVENT_QUEUE_SIZE 256

int xf_main(int argc, char **argv);

static struct android_app *g_app;
static char g_root[512];               /* the app's folder on shared storage */
static char g_game[1024];              /* the game's folder */

/* the last frame, the window buffer around it, and the window */
static int g_fw = 640, g_fh = 480;
static int g_bw, g_bh, g_ox, g_oy;
static int g_ww, g_wh;

static plat_event g_events[EVENT_QUEUE_SIZE];
static int g_ev_head, g_ev_tail;
static float g_px, g_py;               /* pointer, in frame pixels */
static float g_stick[4];               /* left x, y, right x, y */
static int g_hat_x, g_hat_y;
static u32 g_last_pump;
static int g_touching;
static u32 g_touch_start;
static float g_touch_x, g_touch_y;
static int32_t g_mouse_buttons;
static int g_soft_keyboard;

/* --- Time: the game's clock stops while the app is in the background --- */

static u32 g_paused_ms, g_pause_start;

static u32 raw_ms(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (u32)((u64)now.tv_sec * 1000u + (u64)now.tv_nsec / 1000000u);
}

u32 plat_ticks_ms(void)
{
    u32 now = raw_ms();
    return now - g_paused_ms - (g_pause_start ? now - g_pause_start : 0);
}

void plat_sleep_ms(u32 ms) { usleep(ms * 1000); }

/* --- Events -------------------------------------------------------------- */

static void push_event(int type, int button, int key, int mods)
{
    int next = (g_ev_head + 1) % EVENT_QUEUE_SIZE;
    plat_event *ev = &g_events[g_ev_head];
    if (next == g_ev_tail)
        return;
    memset(ev, 0, sizeof(*ev));
    ev->type = type;
    ev->button = button;
    ev->key = key;
    ev->mods = mods;
    ev->x = (int)g_px;
    ev->y = (int)g_py;
    g_ev_head = next;
}

static void push_key(int down, int key, int mods)
{
    push_event(down ? PLAT_EV_KEY_DOWN : PLAT_EV_KEY_UP, 0, key, mods);
}

static void clamp_pointer(void)
{
    if (g_px < 0) g_px = 0;
    if (g_py < 0) g_py = 0;
    if (g_px > g_fw - 1) g_px = (float)(g_fw - 1);
    if (g_py > g_fh - 1) g_py = (float)(g_fh - 1);
}

/* A point of the window, in frame pixels. */
static void window_to_frame(float x, float y)
{
    if (g_ww <= 0 || g_wh <= 0 || g_bw <= 0)
        return;
    g_px = x * g_bw / g_ww - g_ox;
    g_py = y * g_bh / g_wh - g_oy;
    clamp_pointer();
}

void plat_set_pointer(int x, int y)
{
    g_px = (float)x;
    g_py = (float)y;
}

/* --- Input --------------------------------------------------------------- */

/* The character a key gives with these modifiers (KeyCharacterMap), or 0. */
static int key_char(int32_t device, int32_t code, int32_t meta)
{
    static jclass kcm;
    static jmethodID load, get;
    JavaVM *vm = g_app->activity->vm;
    JNIEnv *env;
    jobject map;
    int c;
    if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK &&
        (*vm)->AttachCurrentThread(vm, &env, NULL) != JNI_OK)
        return 0;
    if (!kcm) {
        jclass local = (*env)->FindClass(env, "android/view/KeyCharacterMap");
        if (!local) {
            (*env)->ExceptionClear(env);
            return 0;
        }
        kcm = (*env)->NewGlobalRef(env, local);
        load = (*env)->GetStaticMethodID(env, kcm, "load", "(I)Landroid/view/KeyCharacterMap;");
        get = (*env)->GetMethodID(env, kcm, "get", "(II)I");
    }
    map = (*env)->CallStaticObjectMethod(env, kcm, load, device);
    if ((*env)->ExceptionCheck(env)) { /* the device is gone: the virtual keyboard's map */
        (*env)->ExceptionClear(env);
        map = (*env)->CallStaticObjectMethod(env, kcm, load, -1);
    }
    if (!map || (*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        return 0;
    }
    c = (*env)->CallIntMethod(env, map, get, code, meta);
    (*env)->DeleteLocalRef(env, map);
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        return 0;
    }
    return c;
}

/* Shows or hides the on-screen keyboard: XFilesActivity.showKeyboard
 * (platforms/android/java), whose view turns what is typed into key
 * presses. */
static void soft_keyboard(int show)
{
    JavaVM *vm = g_app->activity->vm;
    jobject act = g_app->activity->clazz;
    JNIEnv *env;
    jmethodID m;
    if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK &&
        (*vm)->AttachCurrentThread(vm, &env, NULL) != JNI_OK)
        return;
    m = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, act), "showKeyboard", "(Z)V");
    if (m)
        (*env)->CallVoidMethod(env, act, m, (jboolean)(show != 0));
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionClear(env);
}

static void hide_soft_keyboard(void)
{
    if (g_soft_keyboard)
        soft_keyboard(0);
    g_soft_keyboard = 0;
}

/* Gamepad buttons. Returns 1 when the key was one. `arrows` are the
 * modifiers of the d-pad's arrows: Ctrl for a gamepad's, so they step
 * the pointer between the things that take a click and never take an
 * exit by themselves; none for a keyboard's. */
static int pad_key(int32_t code, int down, int arrows)
{
    switch (code) {
    case AKEYCODE_BUTTON_A:
    case AKEYCODE_DPAD_CENTER:
        push_event(down ? PLAT_EV_MOUSE_DOWN : PLAT_EV_MOUSE_UP, PLAT_MOUSE_LEFT, 0, 0);
        return 1;
    case AKEYCODE_BUTTON_B:
        push_event(down ? PLAT_EV_MOUSE_DOWN : PLAT_EV_MOUSE_UP, PLAT_MOUSE_RIGHT, 0, 0);
        return 1;
    case AKEYCODE_BUTTON_X: push_key(down, PLAT_KEY_RETURN, 0); return 1;
    case AKEYCODE_BUTTON_Y: push_key(down, 'i', 0); return 1;
    case AKEYCODE_BUTTON_L1: push_key(down, 9, PLAT_MOD_SHIFT); return 1; /* Shift+Tab: the previous one */
    case AKEYCODE_BUTTON_R1: push_key(down, 9, 0); return 1;
    case AKEYCODE_BUTTON_START:
    case AKEYCODE_BACK:
        if (down)
            hide_soft_keyboard();
        push_key(down, PLAT_KEY_ESCAPE, 0);
        return 1;
    case AKEYCODE_BUTTON_SELECT: push_key(down, PLAT_KEY_F1, 0); return 1;
    case AKEYCODE_DPAD_LEFT: push_key(down, PLAT_KEY_LEFT, arrows); return 1;
    case AKEYCODE_DPAD_RIGHT: push_key(down, PLAT_KEY_RIGHT, arrows); return 1;
    case AKEYCODE_DPAD_UP: push_key(down, PLAT_KEY_UP, arrows); return 1;
    case AKEYCODE_DPAD_DOWN: push_key(down, PLAT_KEY_DOWN, arrows); return 1;
    default: return 0;
    }
}

/* A keyboard's keys: printable keys as their ASCII code (letters in lower
 * case, with Shift for capitals), and the keys the engine names. */
static int keyboard_key(AInputEvent *e, int down)
{
    int32_t code = AKeyEvent_getKeyCode(e), meta = AKeyEvent_getMetaState(e);
    int mods = (meta & AMETA_SHIFT_ON ? PLAT_MOD_SHIFT : 0) | (meta & AMETA_CTRL_ON ? PLAT_MOD_CTRL : 0) |
               (meta & AMETA_ALT_ON ? PLAT_MOD_ALT : 0) | (meta & AMETA_META_ON ? PLAT_MOD_CMD : 0);
    int key = 0;
    switch (code) {
    case AKEYCODE_ENTER:
    case AKEYCODE_NUMPAD_ENTER:
        key = PLAT_KEY_RETURN;
        if (down)
            hide_soft_keyboard();
        break;
    case AKEYCODE_ESCAPE: key = PLAT_KEY_ESCAPE; break;
    case AKEYCODE_DEL: key = 8; break;
    case AKEYCODE_FORWARD_DEL: key = 127; break;
    case AKEYCODE_TAB: key = 9; break;
    case AKEYCODE_F1: key = PLAT_KEY_F1; break;
    default:
        if (code >= AKEYCODE_A && code <= AKEYCODE_Z)
            key = 'a' + (code - AKEYCODE_A); /* Shift stays in mods */
        else {
            /* the character without Ctrl and Alt, so Alt+X is 'x' */
            int c = key_char(AInputEvent_getDeviceId(e), code, meta & (AMETA_SHIFT_ON | AMETA_SHIFT_LEFT_ON | AMETA_SHIFT_RIGHT_ON | AMETA_CAPS_LOCK_ON));
            if (c >= 32 && c < 127) {
                key = c;
                if (!(c >= 'a' && c <= 'z'))
                    mods &= ~PLAT_MOD_SHIFT; /* '(' is '(' */
            }
        }
        break;
    }
    if (!key)
        return 0;
    push_key(down, key, mods);
    return 1;
}

/* The touch screen: the finger is the pointer; a short tap that hardly
 * moved clicks where it lifted. */
static void touch(AInputEvent *e)
{
    int32_t action = AMotionEvent_getAction(e) & AMOTION_EVENT_ACTION_MASK;
    u32 now = plat_ticks_ms();
    window_to_frame(AMotionEvent_getX(e, 0), AMotionEvent_getY(e, 0));
    push_event(PLAT_EV_MOUSE_MOVE, 0, 0, 0);
    if (action == AMOTION_EVENT_ACTION_DOWN) {
        g_touching = 1;
        g_touch_start = now;
        g_touch_x = g_px;
        g_touch_y = g_py;
    } else if (action == AMOTION_EVENT_ACTION_UP && g_touching) {
        g_touching = 0;
        if (now - g_touch_start < 300 && fabsf(g_px - g_touch_x) < 12 && fabsf(g_py - g_touch_y) < 12) {
            push_event(PLAT_EV_MOUSE_DOWN, PLAT_MOUSE_LEFT, 0, 0);
            push_event(PLAT_EV_MOUSE_UP, PLAT_MOUSE_LEFT, 0, 0);
        }
    } else if (action == AMOTION_EVENT_ACTION_CANCEL)
        g_touching = 0;
}

/* A mouse: it moves the pointer, its buttons are the buttons. */
static void mouse(AInputEvent *e)
{
    int32_t buttons = AMotionEvent_getButtonState(e), changed = buttons ^ g_mouse_buttons;
    window_to_frame(AMotionEvent_getX(e, 0), AMotionEvent_getY(e, 0));
    push_event(PLAT_EV_MOUSE_MOVE, 0, 0, 0);
    if (changed & AMOTION_EVENT_BUTTON_PRIMARY)
        push_event(buttons & AMOTION_EVENT_BUTTON_PRIMARY ? PLAT_EV_MOUSE_DOWN : PLAT_EV_MOUSE_UP, PLAT_MOUSE_LEFT,
                   0, 0);
    if (changed & AMOTION_EVENT_BUTTON_SECONDARY)
        push_event(buttons & AMOTION_EVENT_BUTTON_SECONDARY ? PLAT_EV_MOUSE_DOWN : PLAT_EV_MOUSE_UP,
                   PLAT_MOUSE_RIGHT, 0, 0);
    g_mouse_buttons = buttons;
}

/* The hat (a d-pad that reports as axes): arrow keys on each change. */
static void hat(float hx, float hy)
{
    int x = hx < -0.5f ? -1 : hx > 0.5f ? 1 : 0, y = hy < -0.5f ? -1 : hy > 0.5f ? 1 : 0;
    if (x != g_hat_x) {
        if (g_hat_x)
            push_key(0, g_hat_x < 0 ? PLAT_KEY_LEFT : PLAT_KEY_RIGHT, PLAT_MOD_CTRL);
        if (x)
            push_key(1, x < 0 ? PLAT_KEY_LEFT : PLAT_KEY_RIGHT, PLAT_MOD_CTRL);
        g_hat_x = x;
    }
    if (y != g_hat_y) {
        if (g_hat_y)
            push_key(0, g_hat_y < 0 ? PLAT_KEY_UP : PLAT_KEY_DOWN, PLAT_MOD_CTRL);
        if (y)
            push_key(1, y < 0 ? PLAT_KEY_UP : PLAT_KEY_DOWN, PLAT_MOD_CTRL);
        g_hat_y = y;
    }
}

static int32_t on_input(struct android_app *app, AInputEvent *e)
{
    int32_t source = AInputEvent_getSource(e);
    (void)app;
    if (AInputEvent_getType(e) == AINPUT_EVENT_TYPE_KEY) {
        int32_t action = AKeyEvent_getAction(e), code = AKeyEvent_getKeyCode(e);
        int down = action == AKEY_EVENT_ACTION_DOWN, pad;
        if (code == AKEYCODE_VOLUME_UP || code == AKEYCODE_VOLUME_DOWN || code == AKEYCODE_VOLUME_MUTE)
            return 0; /* the system's */
        if (action != AKEY_EVENT_ACTION_DOWN && action != AKEY_EVENT_ACTION_UP)
            return 1;
        /* a gamepad's buttons do not repeat; a keyboard's keys do */
        pad = (source & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD ||
              (source & AINPUT_SOURCE_DPAD) == AINPUT_SOURCE_DPAD || code == AKEYCODE_BACK ||
              (code >= AKEYCODE_BUTTON_A && code <= AKEYCODE_BUTTON_MODE) || code == AKEYCODE_DPAD_CENTER;
        if (pad && down && AKeyEvent_getRepeatCount(e) > 0)
            return 1;
        if (code >= AKEYCODE_DPAD_UP && code <= AKEYCODE_DPAD_RIGHT)
            return pad_key(code, down, pad ? PLAT_MOD_CTRL : 0); /* a keyboard's arrows too */
        if (pad && pad_key(code, down, PLAT_MOD_CTRL))
            return 1;
        return keyboard_key(e, down) || pad_key(code, down, 0);
    }
    if (AInputEvent_getType(e) != AINPUT_EVENT_TYPE_MOTION)
        return 0;
    if ((source & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK) {
        g_stick[0] = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_X, 0);
        g_stick[1] = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_Y, 0);
        g_stick[2] = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_Z, 0);
        g_stick[3] = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_RZ, 0);
        hat(AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_HAT_X, 0),
            AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_HAT_Y, 0));
        return 1;
    }
    if ((source & AINPUT_SOURCE_MOUSE) == AINPUT_SOURCE_MOUSE) {
        mouse(e);
        return 1;
    }
    if ((source & AINPUT_SOURCE_TOUCHSCREEN) == AINPUT_SOURCE_TOUCHSCREEN) {
        touch(e);
        return 1;
    }
    return 0;
}

/* Either stick moves the pointer, from 120 pixels a second just past the
 * dead zone up to 900 at a full push, as on the Vita. */
static void move_with_sticks(void)
{
    u32 now = plat_ticks_ms();
    float dt = g_last_pump ? (float)(now - g_last_pump) / 1000.0f : 0.0f;
    int i, moved = 0;
    if (dt > 0.1f)
        dt = 0.1f;
    g_last_pump = now;
    for (i = 0; i < 2; i++) {
        float sx = g_stick[i * 2], sy = g_stick[i * 2 + 1];
        float r = sqrtf(sx * sx + sy * sy), k, speed;
        if (r > 0.18f) {
            k = ((r > 1.0f ? 1.0f : r) - 0.18f) / 0.82f;
            speed = 120.0f + 780.0f * k * sqrtf(k);
            g_px += sx / r * speed * dt;
            g_py += sy / r * speed * dt;
            moved = 1;
        }
    }
    if (moved) {
        clamp_pointer();
        push_event(PLAT_EV_MOUSE_MOVE, 0, 0, 0);
    }
}

/* --- The activity ---------------------------------------------------------- */

static AAudioStream *g_stream;

static void on_command(struct android_app *app, int32_t cmd)
{
    (void)app;
    switch (cmd) {
    case APP_CMD_INIT_WINDOW:
        if (g_pause_start) {
            g_paused_ms += raw_ms() - g_pause_start;
            g_pause_start = 0;
        }
        if (g_stream)
            AAudioStream_requestStart(g_stream);
        break;
    case APP_CMD_TERM_WINDOW:
        if (!g_pause_start)
            g_pause_start = raw_ms();
        if (g_stream)
            AAudioStream_requestPause(g_stream);
        g_bw = g_bh = 0; /* the next window gets its geometry again */
        break;
    default:
        break;
    }
}

/* Handles what the looper has, waiting up to `ms` for the first event
 * (-1: forever). The system closing the activity ends the process. */
static void poll_looper(int ms)
{
    struct android_poll_source *source;
    int events;
    while (ALooper_pollOnce(ms, NULL, &events, (void **)&source) >= 0) {
        if (source)
            source->process(g_app, source);
        if (g_app->destroyRequested)
            exit(0);
        ms = 0;
    }
}

static void wait_window(void)
{
    while (!g_app->window)
        poll_looper(-1);
}

/* Exiting while the activity is still up makes the system start it
 * again: finish it first and wait until the system takes it down. */
static void finish_activity(void)
{
    int waited;
    if (!g_app || g_app->destroyRequested)
        return;
    if (g_stream)
        AAudioStream_requestStop(g_stream);
    ANativeActivity_finish(g_app->activity);
    for (waited = 0; !g_app->destroyRequested && waited < 100; waited++) {
        struct android_poll_source *source;
        int events;
        while (ALooper_pollOnce(50, NULL, &events, (void **)&source) >= 0)
            if (source)
                source->process(g_app, source);
    }
}

int plat_init(const char *title, int width, int height)
{
    (void)title;
    g_fw = width;
    g_fh = height;
    g_px = width / 2.0f;
    g_py = height / 2.0f;
    wait_window();
    return 0;
}

void plat_shutdown(void)
{
    plat_audio_close();
}

/* The input is read once each time the queue runs dry, and the next call
 * then says there is nothing more: a stick held over keeps adding pointer
 * moves, and the engine's `while (plat_poll(...))` would never get to draw
 * a frame. */
int plat_poll(plat_event *ev)
{
    static int pumped;
    if (g_ev_tail == g_ev_head && !pumped) {
        poll_looper(0);
        move_with_sticks();
        pumped = 1;
    }
    if (g_ev_tail == g_ev_head) {
        pumped = 0;
        return 0;
    }
    *ev = g_events[g_ev_tail];
    g_ev_tail = (g_ev_tail + 1) % EVENT_QUEUE_SIZE;
    return 1;
}

/* --- Video --------------------------------------------------------------- */

void plat_output_size(int *width, int *height)
{
    wait_window();
    *width = ANativeWindow_getWidth(g_app->window);
    *height = ANativeWindow_getHeight(g_app->window);
    if (*width <= 0 || *height <= 0) {
        *width = g_fw;
        *height = g_fh;
    }
}

void plat_present(const u32 *pixels, int width, int height, int pitch)
{
    ANativeWindow_Buffer buf;
    int bw, bh, ox, oy, x, y;
    wait_window();
    g_ww = ANativeWindow_getWidth(g_app->window);
    g_wh = ANativeWindow_getHeight(g_app->window);
    if (g_ww <= 0 || g_wh <= 0 || width <= 0 || height <= 0)
        return;
    if (width != g_fw || height != g_fh) {
        /* the pointer keeps its place on the screen */
        g_px = g_px * width / g_fw;
        g_py = g_py * height / g_fh;
        g_fw = width;
        g_fh = height;
    }
    /* the smallest buffer with the window's proportions that holds the
     * frame: the compositor scales it up */
    if ((long)g_ww * height >= (long)g_wh * width) {
        bh = height;
        bw = (int)(((long)height * g_ww + g_wh - 1) / g_wh);
    } else {
        bw = width;
        bh = (int)(((long)width * g_wh + g_ww - 1) / g_ww);
    }
    ox = (bw - width) / 2;
    oy = (bh - height) / 2;
    if (bw != g_bw || bh != g_bh) {
        ANativeWindow_setBuffersGeometry(g_app->window, bw, bh, WINDOW_FORMAT_RGBX_8888);
        g_bw = bw;
        g_bh = bh;
    }
    g_ox = ox;
    g_oy = oy;
    if (ANativeWindow_lock(g_app->window, &buf, NULL) != 0)
        return;
    for (y = 0; y < buf.height; y++) {
        u32 *out = (u32 *)buf.bits + (size_t)y * (size_t)buf.stride;
        const u32 *src;
        int sy = y - oy;
        if (sy < 0 || sy >= height || ox < 0 || ox + width > buf.width) {
            memset(out, 0, (size_t)buf.width * 4);
            continue;
        }
        memset(out, 0, (size_t)ox * 4);
        src = pixels + (size_t)sy * (size_t)pitch;
        /* 0x00RRGGBB to the buffer's R, G, B, X bytes */
        for (x = 0; x < width; x++) {
            u32 c = src[x];
            out[ox + x] = 0xFF000000u | (c & 0x00FF00u) | (c >> 16 & 0xFFu) | (c & 0xFFu) << 16;
        }
        memset(out + ox + width, 0, (size_t)(buf.width - ox - width) * 4);
    }
    ANativeWindow_unlockAndPost(g_app->window);
}

void plat_show_cursor(int show) { (void)show; }

/* The on-screen keyboard, when no physical one is attached; what is
 * typed arrives as key presses into the field, like a keyboard's. */
int plat_text_input(const char *title, const char *initial, int password, int clear)
{
    (void)title;
    (void)initial;
    (void)password;
    (void)clear;
    if (AConfiguration_getKeyboard(g_app->config) != ACONFIGURATION_KEYBOARD_QWERTY) {
        soft_keyboard(1);
        g_soft_keyboard = 1;
    }
    return 0;
}

void plat_text_done(void)
{
    hide_soft_keyboard();
}

/* --- Sound ----------------------------------------------------------------- */

static pthread_mutex_t g_audio_mutex = PTHREAD_MUTEX_INITIALIZER;
static plat_audio_fn g_audio_fn;
static void *g_audio_user;

static aaudio_data_callback_result_t audio_cb(AAudioStream *stream, void *user, void *data, int32_t frames)
{
    (void)stream;
    (void)user;
    pthread_mutex_lock(&g_audio_mutex);
    g_audio_fn(g_audio_user, (i16 *)data, frames);
    pthread_mutex_unlock(&g_audio_mutex);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

int plat_audio_open(int rate, plat_audio_fn fn, void *user)
{
    AAudioStreamBuilder *b;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK)
        return -1;
    g_audio_fn = fn;
    g_audio_user = user;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSampleRate(b, rate);
    AAudioStreamBuilder_setDataCallback(b, audio_cb, NULL);
    if (AAudioStreamBuilder_openStream(b, &g_stream) != AAUDIO_OK) {
        AAudioStreamBuilder_delete(b);
        g_stream = NULL;
        return -1;
    }
    AAudioStreamBuilder_delete(b);
    if (AAudioStream_getSampleRate(g_stream) != rate)
        __android_log_print(ANDROID_LOG_WARN, LOG_TAG, "audio at %d Hz, not %d", AAudioStream_getSampleRate(g_stream),
                            rate);
    AAudioStream_requestStart(g_stream);
    return 0;
}

void plat_audio_close(void)
{
    if (!g_stream)
        return;
    AAudioStream_requestStop(g_stream);
    AAudioStream_close(g_stream);
    g_stream = NULL;
}

void plat_audio_lock(void) { pthread_mutex_lock(&g_audio_mutex); }
void plat_audio_unlock(void) { pthread_mutex_unlock(&g_audio_mutex); }

/* --- Files and fonts --------------------------------------------------------- */

static const char *data_root(void)
{
    if (!g_root[0]) {
        const char *dir = g_app->activity->externalDataPath;
        if (!dir)
            dir = g_app->activity->internalDataPath;
        snprintf(g_root, sizeof(g_root), "%s", dir ? dir : ".");
        mkdir(g_root, 0777);
    }
    return g_root;
}

/* plat_save_dir: see plat.h. */
int plat_save_dir(char *out, size_t size)
{
    int n = snprintf(out, size, "%s/saves", data_root());
    if (n < 0 || (size_t)n >= size)
        return -1;
    mkdir(out, 0777);
    return 0;
}

/* A copy of the Windows font in the game folder first (cour.ttf,
 * arial.ttf, times.ttf), then the system's nearest: Cutive Mono for
 * Courier New, Roboto for Arial, Noto Serif for Times New Roman. The
 * system's Japanese fonts are CFF, which the engine does not read. */
int plat_font_path(const char *family, char *out, size_t size)
{
    static const struct {
        const char *family, *file, *system;
    } fonts[] = {
        { "Courier New", "cour.ttf", "/system/fonts/CutiveMono.ttf" },
        { "Arial", "arial.ttf", "/system/fonts/Roboto-Regular.ttf" },
        { "Times New Roman", "times.ttf", "/system/fonts/NotoSerif-Regular.ttf" },
        { "Japanese", "font.ttf", "/system/fonts/DroidSansFallback.ttf" },
    };
    size_t i;
    for (i = 0; i < sizeof(fonts) / sizeof(fonts[0]); i++) {
        if (strcmp(family, fonts[i].family) != 0)
            continue;
        snprintf(out, size, "%s/%s", g_game, fonts[i].file);
        if (access(out, R_OK) == 0)
            return 0;
        snprintf(out, size, "%s", fonts[i].system);
        return access(out, R_OK) == 0 ? 0 : -1;
    }
    return -1;
}

/* --- MIDI ---------------------------------------------------------------- */

/* No system synthesizer here yet: the earlier games play without music
 * (docs/OTHER-GAMES.md). */
int plat_midi_open(void) { return -1; }
void plat_midi_send(u8 status, u8 d1, u8 d2) { (void)status; (void)d1; (void)d2; }
void plat_midi_close(void) {}

/* --- Entry ------------------------------------------------------------------- */

/* stdout and stderr go to logcat. */
static void *log_thread(void *arg)
{
    int *fds = arg;
    char line[512];
    FILE *in = fdopen(fds[0], "r");
    while (in && fgets(line, sizeof(line), in))
        __android_log_write(ANDROID_LOG_INFO, LOG_TAG, line);
    return NULL;
}

/* The game's folder: the intent's "path", or files/game/. */
static void find_game(void)
{
    JavaVM *vm = g_app->activity->vm;
    jobject act = g_app->activity->clazz, intent;
    jmethodID m;
    jstring key, val;
    JNIEnv *env;
    snprintf(g_game, sizeof(g_game), "%s/game", data_root());
    if ((*vm)->AttachCurrentThread(vm, &env, NULL) != JNI_OK)
        return;
    m = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, act), "getIntent", "()Landroid/content/Intent;");
    intent = m ? (*env)->CallObjectMethod(env, act, m) : NULL;
    if (intent) {
        m = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, intent), "getStringExtra",
                                "(Ljava/lang/String;)Ljava/lang/String;");
        key = (*env)->NewStringUTF(env, "path");
        val = m && key ? (jstring)(*env)->CallObjectMethod(env, intent, m, key) : NULL;
        if (val) {
            const char *s = (*env)->GetStringUTFChars(env, val, NULL);
            if (s) {
                snprintf(g_game, sizeof(g_game), "%s", s);
                (*env)->ReleaseStringUTFChars(env, val, s);
            }
        }
    }
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionClear(env);
}

void android_main(struct android_app *app)
{
    static int fds[2];
    static char *argv[] = { "xfiles", "--game", g_game, NULL };
    pthread_t t;
    g_app = app;
    app->onAppCmd = on_command;
    app->onInputEvent = on_input;
    if (pipe(fds) == 0) {
        setvbuf(stdout, NULL, _IOLBF, 0);
        setvbuf(stderr, NULL, _IONBF, 0);
        dup2(fds[1], 1);
        dup2(fds[1], 2);
        pthread_create(&t, NULL, log_thread, fds);
    }
    atexit(finish_activity);
    find_game();
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "game folder: %s", g_game);
    xf_main(3, argv);
    /* The engine keeps its state in globals: a new start needs a new
     * process. */
    exit(0);
}

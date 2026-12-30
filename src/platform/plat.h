/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 xesf */
/* Platform layer. Each backend implements these functions with the
 * operating system's own APIs. The engine never calls the OS directly. */
#ifndef XF_PLAT_H
#define XF_PLAT_H

#include "xf_types.h"

enum {
    PLAT_EV_NONE,
    PLAT_EV_QUIT,
    PLAT_EV_MOUSE_MOVE,
    PLAT_EV_MOUSE_DOWN,
    PLAT_EV_MOUSE_UP,
    PLAT_EV_KEY_DOWN,
    PLAT_EV_KEY_UP
};

enum { PLAT_MOUSE_LEFT, PLAT_MOUSE_RIGHT };

/* Key codes the engine understands. Printable keys use their ASCII code. */
enum {
    PLAT_KEY_ESCAPE = 27,
    PLAT_KEY_RETURN = 13,
    PLAT_KEY_SPACE = 32,
    PLAT_KEY_LEFT = 0x100,
    PLAT_KEY_RIGHT,
    PLAT_KEY_UP,
    PLAT_KEY_DOWN,
    PLAT_KEY_F1
};

/* Modifier keys held during a key event. */
enum { PLAT_MOD_SHIFT = 1, PLAT_MOD_CTRL = 2, PLAT_MOD_ALT = 4, PLAT_MOD_CMD = 8 };

typedef struct {
    int type;
    int x, y;   /* mouse position in framebuffer pixels */
    int button; /* PLAT_MOUSE_* */
    int key;    /* PLAT_KEY_* or ASCII, lower case for letters */
    int mods;   /* PLAT_MOD_* */
} plat_event;

/* Called on the audio thread. Fills `frames` stereo frames of signed
 * 16-bit samples at the rate given to plat_audio_open. */
typedef void (*plat_audio_fn)(void *user, i16 *out, int frames);

int plat_init(const char *title, int width, int height);
void plat_shutdown(void);

/* Returns 1 and fills `ev` while events are pending, then 0. */
int plat_poll(plat_event *ev);

/* Shows a frame. Pixels are 0x00RRGGBB, `pitch` is in pixels. The frame
 * keeps its proportions in the window; mouse events are in the pixels of
 * the last frame shown, whatever its size. */
void plat_present(const u32 *pixels, int width, int height, int pitch);

/* The size in pixels a frame should have to fill the window or screen
 * one to one. Without a window (XF_HEADLESS), XF_OUTPUT=<w>x<h>, or the
 * size given to plat_init. */
void plat_output_size(int *width, int *height);

/* Finds an installed system font by family name ("Courier New"), or
 * "Japanese" for any TrueType font with Japanese characters. Returns 0
 * and its path, or -1 when the system has no such font. */
int plat_font_path(const char *family, char *out, size_t size);

/* The folder for saved games, created if needed. Returns 0 and its
 * path, or -1. */
int plat_save_dir(char *out, size_t size);

/* Moves the pointer the platform keeps itself (a gamepad's stick pointer),
 * in the pixels of the last frame shown; keyboard and d-pad navigation
 * move the pointer this way. Other platforms leave the mouse alone. */
void plat_set_pointer(int x, int y);
/* Asks for text with the system's on-screen keyboard, on machines with no
 * physical one. Returns 1 when the keyboard opened: what is typed arrives
 * later as key presses, `clear` backspaces first (to replace the field's
 * text), then the text. Returns 0 where there is no such keyboard. */
int plat_text_input(const char *title, const char *initial, int password, int clear);
/* The text field is done (it lost the focus, or its screen closed): an
 * on-screen keyboard still up closes. */
void plat_text_done(void);

/* Shows or hides the system pointer over the window (the game draws its
 * own cursors). */
void plat_show_cursor(int show);

u32 plat_ticks_ms(void);
void plat_sleep_ms(u32 ms);

/* General MIDI output through the system's own synthesizer, for the
 * earlier games' music. Returns 0, or -1 where the platform has none
 * (the engine then plays no music). Messages are channel messages:
 * a status byte and one or two data bytes. */
int plat_midi_open(void);
void plat_midi_send(u8 status, u8 d1, u8 d2);
void plat_midi_close(void);

int plat_audio_open(int rate, plat_audio_fn fn, void *user);
void plat_audio_close(void);
void plat_audio_lock(void);
void plat_audio_unlock(void);

#endif

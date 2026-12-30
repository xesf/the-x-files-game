/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 xesf */
/* The Linux backend's gamepads (pads.c). */
#ifndef XF_PADS_H
#define XF_PADS_H

#include "core/xf_types.h"

/* By place: A is the lower face button, B the right one, X the left one,
 * Y the upper one. */
enum {
    PAD_A, PAD_B, PAD_X, PAD_Y, PAD_L1, PAD_R1, PAD_SELECT, PAD_START,
    PAD_LEFT, PAD_RIGHT, PAD_UP, PAD_DOWN
};

/* Reads every pad and calls `button` for each press and release, in
 * order. Pads act as one: a button is down while any pad holds it. While
 * the window has no focus nothing is down, and a button held when the
 * focus comes back counts only from its next press. */
void pads_update(u32 now_ms, int focused, void (*button)(int which, int down));
/* The sticks, -1 to 1, right and down positive: left x, y, right x, y.
 * Of several pads, the one pushed furthest. */
void pads_sticks(float out[4]);
void pads_close(void);

#endif

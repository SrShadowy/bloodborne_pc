/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Yharnam Together on the pad: touchpad double tap = ping where the camera aims, touchpad held =
 * the team map. The game still gets the press. Called from the game's pad read. */
#pragma once

#include <stdint.h>

#include "gpu/bbcoop.h"

static inline void extra_coop_touchpad(int down, uint64_t now_us) {
    static int was, held_done;
    static uint64_t pressed_us, tapped_us;
    if (down && !was) {
        pressed_us = now_us;
        held_done = 0;
        if (tapped_us && now_us - tapped_us < 400000) {
            bbcoop_ping_aim();
            held_done = 1; /* the second tap is the ping: neither a hold nor a new first tap */
        }
        tapped_us = 0;
    } else if (down && !held_done && now_us - pressed_us >= 600000) {
        bbcoop_map_from_pad();
        held_done = 1;
    } else if (!down && was && !held_done) {
        tapped_us = now_us;
    }
    was = down;
}

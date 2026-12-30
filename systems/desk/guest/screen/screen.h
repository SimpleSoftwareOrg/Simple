#ifndef SYSTEMS_DESK_GUEST_SCREEN_SCREEN_H
#define SYSTEMS_DESK_GUEST_SCREEN_SCREEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/guest/catalog/guest_catalog.h"

enum {
    SCREEN_HISTORY_MAX = 64,
    SCREEN_MAX_BYTES = GUEST_SCREEN_MAX_BYTES,
    SCREEN_SCALE_ARITH_BITS = 64
};

typedef struct screen_size {
    uint32_t width;
    uint32_t height;
} screen_size;

typedef struct screen_point {
    uint32_t pos_x;
    uint32_t pos_y;
} screen_point;

typedef struct screen_state {
    uint64_t next_frame_seq;
    uint64_t frame_count;
    uint32_t display_width;
    uint32_t display_height;
    uint32_t pending_step;
    uint32_t history_count;
    uint32_t history_head;
    uint8_t pending_short_lived;
    uint8_t capturing;
    uint8_t console_locked;
    uint8_t size_set;
    uint8_t has_frame;
    uint8_t reserved[7];
    guest_screen_frame history[SCREEN_HISTORY_MAX];
} screen_state;

_Static_assert(offsetof(screen_state, history) == 48, "screen_state.history at 48");
_Static_assert(sizeof(screen_state) == 48 + SCREEN_HISTORY_MAX * GUEST_SCREEN_FRAME_BYTES,
               "screen_state size matches header and ring");

__attribute__((warn_unused_result)) bool screen_map_point(screen_size guest_size, screen_size scaled_size, screen_point scaled_point,
                                                          screen_point *guest_point);

__attribute__((warn_unused_result)) bool screen_last_frame(const screen_state *state, guest_screen_frame *out_frame);
__attribute__((warn_unused_result)) bool screen_history_frame(const screen_state *state, uint32_t age, guest_screen_frame *out_frame);
__attribute__((warn_unused_result)) bool screen_is_capturing(const screen_state *state);
__attribute__((warn_unused_result)) bool screen_is_console_locked(const screen_state *state);
__attribute__((warn_unused_result)) uint64_t screen_frame_count(const screen_state *state);
__attribute__((warn_unused_result)) uint32_t screen_history_count(const screen_state *state);

extern const ev_module screen_module;

#endif

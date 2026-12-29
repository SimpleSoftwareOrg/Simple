#ifndef LIB_VIEW_UISCREENS_TESTS_UILOOK_H
#define LIB_VIEW_UISCREENS_TESTS_UILOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/uiscreens/uiscreens.h"

enum { UILOOK_SURFACES = 2, UILOOK_PAD_MAX = 40000, UILOOK_PAD_ROOM = UILOOK_PAD_MAX + 2, UILOOK_LETTERS = 26 };

enum { UILOOK_CHILDREN = 2, UILOOK_COMPS = 8, UILOOK_PROPS = 16, UILOOK_DATA = 4, UILOOK_TEXT = 131072 };

enum { UILOOK_ARENAS = 2 * UILOOK_SURFACES };

typedef struct uilook_state {
    int64_t count;
    core_str_t pad;
    uint32_t twice;
    uint32_t second;
    uint32_t broken;
    uint32_t long_id;
} uilook_state;

typedef struct uilook_arena {
    a2ui_view_comp_t comps[UILOOK_COMPS];
    a2ui_view_prop_t props[UILOOK_PROPS];
    a2ui_view_data_t data[UILOOK_DATA];
    char text[UILOOK_TEXT];
} uilook_arena;

typedef struct uilook_room {
    a2ui_view_surface_t held[UILOOK_SURFACES];
    a2ui_view_surface_t next[UILOOK_SURFACES];
    uilook_arena arenas[UILOOK_ARENAS];
    a2ui_view_scratch_t scratch;
} uilook_room;

extern const uiscreens_look uilook_look;

__attribute__((warn_unused_result)) bool uilook_init(uilook_room *room, uiscreens *screens, const uiscreens_look *look, uint32_t surfaces);
__attribute__((warn_unused_result)) a2ui_view_rc_t uilook_draw(const uilook_state *state, const uiscreens_draw *draw);
__attribute__((warn_unused_result)) core_str_t uilook_pad(char *room, uint32_t pad, int64_t count);
void uilook_full(core_buf_t *out, uint64_t count);
void uilook_diff(core_buf_t *out, uint64_t count);
void uilook_delete(core_buf_t *out, const char *surface);

#endif

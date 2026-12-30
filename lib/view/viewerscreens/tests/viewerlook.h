#ifndef LIB_VIEW_VIEWERSCREENS_TESTS_VIEWERLOOK_H
#define LIB_VIEW_VIEWERSCREENS_TESTS_VIEWERLOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/viewerscreens/viewerscreens.h"

enum {
    VIEWERLOOK_SURFACES = 2,
    VIEWERLOOK_PAD_MAX = 40000,
    VIEWERLOOK_PAD_ROOM = VIEWERLOOK_PAD_MAX + 2,
    VIEWERLOOK_LETTERS = 26
};

enum {
    VIEWERLOOK_CHILDREN = 2,
    VIEWERLOOK_COMPS = 8,
    VIEWERLOOK_PROPS = 16,
    VIEWERLOOK_DATA = 8,
    VIEWERLOOK_TEXT = 131072
};

static const uint64_t VIEWERLOOK_MARK_MAIN = UINT64_C(1) << 0;
static const uint64_t VIEWERLOOK_MARK_PANEL = UINT64_C(1) << 1;
static const uint64_t VIEWERLOOK_MARK_SECOND = UINT64_C(1) << 2;
static const uint64_t VIEWERLOOK_MARK_HIGH = UINT64_C(1) << 63;

typedef struct viewerlook_state {
    int64_t count;
    int64_t second_count;
    core_str_t pad;
    core_str_t secret;
    uint64_t secret_person;
    uint32_t twice;
    uint32_t second;
    uint32_t extra;
    uint32_t broken;
    uint32_t long_id;
    uint32_t dynamic_marks;
    uint32_t hide_zero;
    a2ui_press_t press[VIEWERSCREENS_SLOTS_MAX];
    bool named[VIEWERSCREENS_SLOTS_MAX];
    uint64_t named_person[VIEWERSCREENS_SLOTS_MAX];
} viewerlook_state;

typedef struct viewerlook_arena {
    a2ui_view_comp_t comps[VIEWERLOOK_COMPS];
    a2ui_view_prop_t props[VIEWERLOOK_PROPS];
    a2ui_view_data_t data[VIEWERLOOK_DATA];
    char text[VIEWERLOOK_TEXT];
} viewerlook_arena;

typedef struct viewerlook_room {
    viewerscreens_slot slots[VIEWERSCREENS_SLOTS_MAX];
    a2ui_view_surface_t held[VIEWERSCREENS_SLOTS_MAX * VIEWERLOOK_SURFACES];
    a2ui_view_surface_t next[VIEWERSCREENS_SLOTS_MAX * VIEWERLOOK_SURFACES];
    viewerlook_arena held_arenas[VIEWERSCREENS_SLOTS_MAX * VIEWERLOOK_SURFACES];
    viewerlook_arena next_arenas[VIEWERSCREENS_SLOTS_MAX * VIEWERLOOK_SURFACES];
    a2ui_view_scratch_t scratch;
} viewerlook_room;

extern const viewerscreens_look viewerlook_look;
extern const viewerscreens_look viewerlook_answered_look;

typedef struct viewerlook_setup {
    const viewerscreens_look *look;
    const uint64_t *surface_marks;
    uint32_t slot_count;
    uint32_t surface_count;
} viewerlook_setup;

__attribute__((warn_unused_result)) bool viewerlook_init(viewerlook_room *room, viewerscreens *screens, const viewerlook_setup *setup);
__attribute__((warn_unused_result)) a2ui_view_rc_t viewerlook_draw(const viewerlook_state *state, viewerscreens_draw *draw);
__attribute__((warn_unused_result)) core_str_t viewerlook_pad(char *room, uint32_t pad, int64_t count);
void viewerlook_reset_calls(void);
__attribute__((warn_unused_result)) uint32_t viewerlook_calls(void);
__attribute__((warn_unused_result)) uint32_t viewerlook_slot_calls(uint32_t slot);
__attribute__((warn_unused_result)) uint32_t viewerlook_answered_calls(void);
void viewerlook_init_arena(a2ui_view_surface_t *surface, viewerlook_arena *arena);
__attribute__((warn_unused_result)) bool viewerlook_has_bytes(const void *hay, size_t hay_len, const char *needle);
__attribute__((warn_unused_result)) bool viewerlook_all_zero(const void *bytes, size_t len);
__attribute__((warn_unused_result)) bool viewerlook_arena_clean(const viewerlook_arena *arena);
__attribute__((warn_unused_result)) bool viewerlook_surface_clean(const a2ui_view_surface_t *surface);

#endif

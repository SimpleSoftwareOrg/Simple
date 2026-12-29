#ifndef LIB_VIEW_VIEWERSCREENS_VIEWERSCREENS_H
#define LIB_VIEW_VIEWERSCREENS_VIEWERSCREENS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/view/a2ui/a2ui.h"

enum {
    VIEWERSCREENS_SLOTS_MAX = 16,
    VIEWERSCREENS_SURFACES_MAX = 16,
    VIEWERSCREENS_ID_MAX = 32,
    VIEWERSCREENS_SKIP_MOST = 255,
    VIEWERSCREENS_LAYOUT_MAX = 1024,
    VIEWERSCREENS_MARKS_MAX = 64
};

enum {
    VIEWERSCREENS_UNIT_MAX = 65536,
    VIEWERSCREENS_UNIT_ROOM = VIEWERSCREENS_UNIT_MAX + 1
};

static const uint64_t VIEWERSCREENS_MARKS_ALL = UINT64_MAX;

typedef enum viewerscreens_rc {
    VIEWERSCREENS_NONE = 0,
    VIEWERSCREENS_UNIT,
    VIEWERSCREENS_ROOM
} viewerscreens_rc;

typedef struct viewerscreens_viewer {
    uint64_t person;
    core_str_t layout;
} viewerscreens_viewer;

typedef struct viewerscreens_draw {
    const void *state;
    uint32_t bytes;
    uint32_t slot;
    const viewerscreens_viewer *viewer;
    uint32_t surface;
    uint64_t marks;
    a2ui_view_surface_t *out;
    a2ui_view_scratch_t *scratch;
} viewerscreens_draw;

typedef struct viewerscreens_look {
    a2ui_view_rc_t (*render)(viewerscreens_draw *draw);
    bool (*answered)(const void *state, uint32_t slot, const viewerscreens_viewer *viewer, a2ui_press_t *press);
} viewerscreens_look;

typedef struct viewerscreens_open {
    uint64_t gens[VIEWERSCREENS_SURFACES_MAX];
    size_t lens[VIEWERSCREENS_SURFACES_MAX];
    uint32_t skipped;
    uint32_t skip_count;
    char ids[VIEWERSCREENS_SURFACES_MAX][VIEWERSCREENS_ID_MAX];
} viewerscreens_open;

typedef struct viewerscreens_answer {
    a2ui_press_t press;
    bool seen;
    bool waiting;
} viewerscreens_answer;

typedef struct viewerscreens_slot {
    bool active;
    uint64_t person;
    size_t layout_len;
    char layout[VIEWERSCREENS_LAYOUT_MAX];
    uint64_t gen;
    uint32_t present;
    uint32_t broken;
    uint32_t drawn;
    uint32_t flipped;
    uint64_t prev_gen[VIEWERSCREENS_SURFACES_MAX];
    uint64_t now_gen[VIEWERSCREENS_SURFACES_MAX];
    uint64_t marks[VIEWERSCREENS_SURFACES_MAX];
    viewerscreens_open open;
    viewerscreens_answer answer;
} viewerscreens_slot;

typedef struct viewerscreens_config {
    const viewerscreens_look *look;
    viewerscreens_slot *slots;
    a2ui_view_surface_t *held;
    a2ui_view_surface_t *next;
    a2ui_view_scratch_t *scratch;
    const uint64_t *surface_marks;
    uint32_t slot_count;
    uint32_t surface_count;
} viewerscreens_config;

typedef struct viewerscreens {
    viewerscreens_config config;
    uint64_t surface_marks[VIEWERSCREENS_SURFACES_MAX];
} viewerscreens;

typedef struct viewerscreens_out {
    char *bytes;
    uint32_t cap;
    uint32_t room;
    uint32_t len;
} viewerscreens_out;

typedef struct viewerscreens_step {
    const void *state;
    uint32_t bytes;
    uint64_t changed;
} viewerscreens_step;

__attribute__((warn_unused_result)) bool viewerscreens_init(viewerscreens *screens, const viewerscreens_config *config);
__attribute__((warn_unused_result)) bool viewerscreens_join(viewerscreens *screens, uint32_t slot, const viewerscreens_viewer *viewer);
__attribute__((warn_unused_result)) bool viewerscreens_set_layout(viewerscreens *screens, uint32_t slot, core_str_t layout);
void viewerscreens_leave(viewerscreens *screens, uint32_t slot);
void viewerscreens_refresh(viewerscreens *screens, uint32_t slot, const viewerscreens_step *step);
void viewerscreens_refresh_all(viewerscreens *screens, const viewerscreens_step *step);
__attribute__((warn_unused_result)) viewerscreens_rc viewerscreens_next(viewerscreens *screens, uint32_t slot, viewerscreens_out *out);
__attribute__((warn_unused_result)) uint32_t viewerscreens_skipped(const viewerscreens *screens, uint32_t slot);
__attribute__((warn_unused_result)) uint64_t viewerscreens_gen(const viewerscreens *screens, uint32_t slot);
__attribute__((warn_unused_result)) bool viewerscreens_active(const viewerscreens *screens, uint32_t slot);
__attribute__((warn_unused_result)) bool viewerscreens_viewer_of(const viewerscreens *screens, uint32_t slot, viewerscreens_viewer *out);

#endif

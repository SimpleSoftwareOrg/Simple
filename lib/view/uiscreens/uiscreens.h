#ifndef LIB_VIEW_UISCREENS_UISCREENS_H
#define LIB_VIEW_UISCREENS_UISCREENS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/view/a2ui/a2ui.h"

enum { UISCREENS_SLOTS = 4, UISCREENS_SURFACES = 16, UISCREENS_ID_MAX = 32, UISCREENS_SKIP_MOST = 255 };

enum { UISCREENS_UNIT_MAX = 65536, UISCREENS_UNIT_ROOM = UISCREENS_UNIT_MAX + 1 };

typedef enum uiscreens_rc { UISCREENS_NONE = 0, UISCREENS_UNIT, UISCREENS_ROOM } uiscreens_rc;

typedef struct uiscreens_draw {
    const void *state;
    uint32_t bytes;
    uint32_t surface;
    a2ui_view_surface_t *out;
    a2ui_view_scratch_t *scratch;
} uiscreens_draw;

typedef struct uiscreens_look {
    a2ui_view_rc_t (*render)(const uiscreens_draw *draw);
    bool (*answered)(const void *state, uint32_t slot, a2ui_press_t *press);
} uiscreens_look;

typedef struct uiscreens_config {
    const uiscreens_look *look;
    a2ui_view_surface_t *held;
    a2ui_view_surface_t *next;
    a2ui_view_scratch_t *scratch;
    uint32_t surface_count;
} uiscreens_config;

typedef struct uiscreens_open {
    uint64_t gens[UISCREENS_SURFACES];
    size_t lens[UISCREENS_SURFACES];
    uint32_t skipped;
    uint32_t skip_count;
    char ids[UISCREENS_SURFACES][UISCREENS_ID_MAX];
} uiscreens_open;

typedef struct uiscreens_answer {
    a2ui_press_t press;
    bool seen;
    bool waiting;
} uiscreens_answer;

typedef struct uiscreens {
    uiscreens_config config;
    a2ui_view_surface_t *prev;
    a2ui_view_surface_t *now;
    uint64_t gen;
    uint32_t present;
    uint32_t broken;
    uiscreens_open open[UISCREENS_SLOTS];
    uiscreens_answer answers[UISCREENS_SLOTS];
} uiscreens;

typedef struct uiscreens_out {
    char *bytes;
    uint32_t cap;
    uint32_t room;
    uint32_t len;
} uiscreens_out;

__attribute__((warn_unused_result)) bool uiscreens_init(uiscreens *screens, const uiscreens_config *config);
void uiscreens_refresh(uiscreens *screens, const void *state, uint32_t bytes);
void uiscreens_reset(uiscreens *screens, uint32_t slot);
__attribute__((warn_unused_result)) uiscreens_rc uiscreens_next(uiscreens *screens, uint32_t slot, uiscreens_out *out);
__attribute__((warn_unused_result)) uint32_t uiscreens_skipped(const uiscreens *screens, uint32_t slot);
__attribute__((warn_unused_result)) uint64_t uiscreens_gen(const uiscreens *screens);

#endif

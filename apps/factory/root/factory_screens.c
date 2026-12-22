#include <stdbool.h>
#include <stddef.h>

#include "apps/factory/root/factory_stream.h"
#include "lib/view/uiscreens/uiscreens.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"

enum {
    FACTORY_LOOK_SURFACES = 1,
    FACTORY_LOOK_COMPS = 8,
    FACTORY_LOOK_PROPS = 16,
    FACTORY_LOOK_DATA = 4,
    FACTORY_LOOK_TEXT = 131072
};

typedef struct factory_look_arena {
    a2ui_view_comp_t comps[FACTORY_LOOK_COMPS];
    a2ui_view_prop_t props[FACTORY_LOOK_PROPS];
    a2ui_view_data_t data[FACTORY_LOOK_DATA];
    char text[FACTORY_LOOK_TEXT];
} factory_look_arena;

typedef struct factory_look_room {
    a2ui_view_surface_t held[FACTORY_LOOK_SURFACES];
    a2ui_view_surface_t next[FACTORY_LOOK_SURFACES];
    factory_look_arena arenas[2 * FACTORY_LOOK_SURFACES];
    a2ui_view_scratch_t scratch;
} factory_look_room;

static factory_look_room factory_look;
static uiscreens factory_screens;

static void factory_screens_arena(a2ui_view_surface_t *surface, factory_look_arena *arena) {
    a2ui_view_caps_t caps = {FACTORY_LOOK_COMPS, FACTORY_LOOK_PROPS, FACTORY_LOOK_DATA, FACTORY_LOOK_TEXT};
    a2ui_view_mem_t mem = {arena->comps, arena->props, arena->data, arena->text};
    (void)a2ui_view_init(surface, &caps, &mem);
}

bool factory_screens_ready(void) {
    uiscreens_config config = {.look = &screen_press_look, .held = factory_look.held, .next = factory_look.next,
                               .scratch = &factory_look.scratch, .surface_count = FACTORY_LOOK_SURFACES};
    factory_screens_arena(&factory_look.held[0], &factory_look.arenas[0]);
    factory_screens_arena(&factory_look.next[0], &factory_look.arenas[1]);
    return uiscreens_init(&factory_screens, &config);
}

static void factory_screens_next(uistream_ask *ask) {
    uiscreens_out out = {.bytes = ask->unit, .cap = ask->unit_cap, .room = ask->room};
    uiscreens_rc said = uiscreens_next(&factory_screens, ask->slot, &out);
    ask->said = UISTREAM_NONE;
    if (said == UISCREENS_UNIT) ask->said = UISTREAM_UNIT;
    if (said == UISCREENS_ROOM) ask->said = UISTREAM_ROOM;
    ask->unit_len = out.len;
}

static void factory_screens_ask(void *context, uistream_ask *ask) {
    (void)context;
    if (ask->verb == UISTREAM_REFRESH) uiscreens_refresh(&factory_screens, ask->state, ask->bytes);
    if (ask->verb == UISTREAM_NEXT) factory_screens_next(ask);
    if (ask->verb == UISTREAM_RESET) uiscreens_reset(&factory_screens, ask->slot);
    if (ask->verb == UISTREAM_SKIPPED) ask->skipped = uiscreens_skipped(&factory_screens, ask->slot);
}

static const uistream_screens_ops factory_screens_ops = {.ask = factory_screens_ask};

uistream_screens factory_screens_port(void) {
    return (uistream_screens){.context = NULL, .ops = &factory_screens_ops};
}

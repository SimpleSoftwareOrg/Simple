#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/first/first.h"
#include "apps/factory/root/factory_stream.h"
#include "lib/view/uiscreens/uiscreens.h"
#include "systems/factory_work/run/run_disk/run_disk.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"

enum {
    FACTORY_LOOK_SURFACES = 2,
    FACTORY_LOOK_COMPS = FIRST_COMPS,
    FACTORY_LOOK_PROPS = FIRST_PROPS,
    FACTORY_LOOK_DATA = FIRST_DATA,
    FACTORY_LOOK_TEXT = 131072,
    FACTORY_SURFACE_COUNT = 0,
    FACTORY_SURFACE_RUN = 1
};

_Static_assert(FACTORY_LOOK_TEXT >= FIRST_TEXT, "the run surface fits an arena");

typedef struct factory_look_arena {
    a2ui_view_comp_t comps[FACTORY_LOOK_COMPS];
    a2ui_view_prop_t props[FACTORY_LOOK_PROPS];
    a2ui_view_data_t data[FACTORY_LOOK_DATA];
    char text[FACTORY_LOOK_TEXT];
} factory_look_arena;

typedef struct factory_screen_state {
    screen_count count;
    uint32_t has_count;
    uint32_t has_ledger;
    uint32_t has_issues;
    uint32_t has_disk;
    uint32_t has_projects;
    uint32_t spare;
    run_view run;
    run_ledger_book ledger;
    run_issues_book issues;
    run_disk_state disk;
    project_book projects;
    first_facts first;
} factory_screen_state;

typedef struct factory_look_room {
    a2ui_view_surface_t held[FACTORY_LOOK_SURFACES];
    a2ui_view_surface_t next[FACTORY_LOOK_SURFACES];
    factory_look_arena held_arenas[FACTORY_LOOK_SURFACES];
    factory_look_arena next_arenas[FACTORY_LOOK_SURFACES];
    a2ui_view_scratch_t scratch;
    factory_screen_state state;
    panels_room pages;
    first_memory memory;
    run_screen_cursor cursors[UISCREENS_SLOTS];
    const evhost *host;
} factory_look_room;

static const char FACTORY_COUNT_SELECTOR[] = "screen.count";
static const char FACTORY_LEDGER_SELECTOR[] = "run.ledger";
static const char FACTORY_ISSUES_SELECTOR[] = "run.issues";
static const char FACTORY_DISK_SELECTOR[] = "run.disk";
static const char FACTORY_PROJECTS_SELECTOR[] = "factory.projects";

static factory_look_room factory_look;
static uiscreens factory_screens;

static run_screen_sight factory_screens_sight(const factory_screen_state *state, const disk_words_view *disk) {
    return (run_screen_sight){.screen = &state->run,
                              .ledger = state->has_ledger != 0u ? &state->ledger : NULL,
                              .issues = state->has_issues != 0u ? &state->issues : NULL,
                              .disk = disk,
                              .projects = state->has_projects != 0u ? &state->projects : NULL};
}

static a2ui_view_rc_t factory_screens_run(const factory_screen_state *state, uiscreens_draw *part) {
    disk_words_view disk = run_disk_view(state->has_disk != 0u ? &state->disk : NULL, state->run.now_us);
    run_screen_sight run = factory_screens_sight(state, &disk);
    first_sight sight = {.run = &run, .facts = &state->first, .room = &factory_look.pages};
    part->state = &sight;
    part->bytes = sizeof sight;
    return first_render(part);
}

static a2ui_view_rc_t factory_screens_render(const uiscreens_draw *draw) {
    const factory_screen_state *state = draw == NULL ? NULL : draw->state;
    uiscreens_draw part;
    if (state == NULL || draw->bytes != sizeof *state) return A2UI_VIEW_BAD_ARG;
    part = *draw;
    part.surface = 0;
    if (draw->surface == FACTORY_SURFACE_COUNT) {
        part.state = state->has_count != 0u ? &state->count : NULL;
        part.bytes = state->has_count != 0u ? sizeof state->count : 0u;
        return screen_press_render(&part);
    }
    return draw->surface == FACTORY_SURFACE_RUN ? factory_screens_run(state, &part) : A2UI_VIEW_OK;
}

static const uiscreens_look factory_screens_look = {.render = factory_screens_render};

static bool factory_screens_arena(a2ui_view_surface_t *surface, factory_look_arena *arena) {
    a2ui_view_caps_t caps = {FACTORY_LOOK_COMPS, FACTORY_LOOK_PROPS, FACTORY_LOOK_DATA, FACTORY_LOOK_TEXT};
    a2ui_view_mem_t mem = {arena->comps, arena->props, arena->data, arena->text};
    return a2ui_view_init(surface, &caps, &mem) == A2UI_VIEW_OK;
}

bool factory_screens_ready(const evhost *host) {
    uiscreens_config config = {.look = &factory_screens_look, .held = factory_look.held, .next = factory_look.next,
                               .scratch = &factory_look.scratch, .surface_count = FACTORY_LOOK_SURFACES};
    if (host == NULL) return false;
    memset(&factory_look.state, 0, sizeof factory_look.state);
    memset(&factory_look.memory, 0, sizeof factory_look.memory);
    memset(factory_look.cursors, 0, sizeof factory_look.cursors);
    factory_look.host = host;
    for (uint32_t index = 0; index < FACTORY_LOOK_SURFACES; index++) {
        if (!factory_screens_arena(&factory_look.held[index], &factory_look.held_arenas[index])) return false;
        if (!factory_screens_arena(&factory_look.next[index], &factory_look.next_arenas[index])) return false;
    }
    return uiscreens_init(&factory_screens, &config);
}

static uint32_t factory_screens_take(const char *name, void *into, uint32_t size) {
    uint32_t bytes = 0;
    uint16_t selector = evhost_selector(factory_look.host, FACTORY_TASK, name);
    const void *held = selector == EVHOST_NONE ? NULL : evhost_state(factory_look.host, FACTORY_TASK, selector, &bytes);
    if (held == NULL || bytes != size) return 0;
    memcpy(into, held, size);
    return 1;
}

static core_str_t factory_screens_stored(const void *context, const uint8_t *hash) {
    uint32_t bytes = 0;
    const unsigned char *held = evhost_blob(context, hash, &bytes);
    return held == NULL ? (core_str_t){NULL, 0} : (core_str_t){(const char *)held, bytes};
}

static void factory_screens_first(factory_screen_state *state) {
    run_screen_sight run = factory_screens_sight(state, NULL);
    first_from from = {.sight = &run, .stored = factory_screens_stored, .context = factory_look.host, .memory = &factory_look.memory};
    first_facts_fill(&state->first, &from);
}

static void factory_screens_copy(const uistream_ask *ask) {
    factory_screen_state *state = &factory_look.state;
    state->has_count = factory_screens_take(FACTORY_COUNT_SELECTOR, &state->count, sizeof state->count);
    state->has_ledger = factory_screens_take(FACTORY_LEDGER_SELECTOR, &state->ledger, sizeof state->ledger);
    state->has_issues = factory_screens_take(FACTORY_ISSUES_SELECTOR, &state->issues, sizeof state->issues);
    state->has_disk = factory_screens_take(FACTORY_DISK_SELECTOR, &state->disk, sizeof state->disk);
    state->has_projects = factory_screens_take(FACTORY_PROJECTS_SELECTOR, &state->projects, sizeof state->projects);
    if (ask->state != NULL && ask->bytes == sizeof state->run) memcpy(&state->run, ask->state, sizeof state->run);
    else memset(&state->run, 0, sizeof state->run);
    factory_screens_first(state);
}

static void factory_screens_append(uistream_ask *ask) {
    run_screen_out out = {.bytes = ask->unit, .cap = ask->unit_cap, .room = ask->room, .len = 0};
    run_screen_said said = run_screen_append(&factory_look.state.run, &factory_look.cursors[ask->slot], &out);
    if (said == RUN_SCREEN_SAID_UNIT) ask->said = UISTREAM_UNIT;
    if (said == RUN_SCREEN_SAID_ROOM) ask->said = UISTREAM_ROOM;
    ask->unit_len = out.len;
}

static void factory_screens_next(uistream_ask *ask) {
    uiscreens_out out = {.bytes = ask->unit, .cap = ask->unit_cap, .room = ask->room};
    uint64_t before;
    uint64_t after;
    uiscreens_rc said;
    ask->said = UISTREAM_NONE;
    ask->unit_len = 0;
    if (ask->slot >= UISCREENS_SLOTS) return;
    before = factory_screens.open[ask->slot].gens[FACTORY_SURFACE_RUN];
    said = uiscreens_next(&factory_screens, ask->slot, &out);
    after = factory_screens.open[ask->slot].gens[FACTORY_SURFACE_RUN];
    if (after != before && (before == 0u || after != before + 1u)) run_screen_forget(&factory_look.cursors[ask->slot]);
    ask->unit_len = out.len;
    if (said == UISCREENS_UNIT) ask->said = UISTREAM_UNIT;
    if (said == UISCREENS_ROOM) ask->said = UISTREAM_ROOM;
    if (said == UISCREENS_NONE && after != 0u) factory_screens_append(ask);
}

static void factory_screens_reset(uint32_t slot) {
    uiscreens_reset(&factory_screens, slot);
    if (slot < UISCREENS_SLOTS) run_screen_forget(&factory_look.cursors[slot]);
}

static void factory_screens_ask(void *context, uistream_ask *ask) {
    (void)context;
    if (ask->verb == UISTREAM_REFRESH) factory_screens_copy(ask);
    if (ask->verb == UISTREAM_REFRESH) uiscreens_refresh(&factory_screens, &factory_look.state, sizeof factory_look.state);
    if (ask->verb == UISTREAM_NEXT) factory_screens_next(ask);
    if (ask->verb == UISTREAM_RESET) factory_screens_reset(ask->slot);
    if (ask->verb == UISTREAM_SKIPPED) ask->skipped = uiscreens_skipped(&factory_screens, ask->slot);
}

static const uistream_screens_ops factory_screens_ops = {.ask = factory_screens_ask};

uistream_screens factory_screens_port(void) {
    return (uistream_screens){.context = NULL, .ops = &factory_screens_ops};
}

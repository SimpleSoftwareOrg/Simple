#include "apps/factory/first/tests/first_kit.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/said/said.h"
#include "lib/sim/testfit/testfit.h"

enum { KIT_OUT = 131072, KIT_PAGES = 2, KIT_STORES = 8, KIT_STORE = FIRST_KIT_MESSAGE + SAID_FACTS_BYTES };

typedef struct kit_room {
    a2ui_view_comp_t comps[FIRST_COMPS];
    a2ui_view_prop_t props[FIRST_PROPS];
    a2ui_view_data_t data[FIRST_DATA];
    char words[FIRST_TEXT];
} kit_room;

static kit_room rooms[KIT_PAGES];
static a2ui_view_surface_t pages[KIT_PAGES];
static a2ui_view_scratch_t scratch;
static panels_room panel_room;
static char out_room[KIT_OUT];
static core_buf_t out;
static uint32_t shown;
static char stores[KIT_STORES][KIT_STORE];
static size_t store_bytes[KIT_STORES];
static uint8_t store_count;

run_view first_kit_view;
run_ledger_book first_kit_ledger;
run_issues_book first_kit_issues;
project_book first_kit_projects;
first_facts first_kit_facts;
run_screen_sight first_kit_sight;
first_memory first_kit_memory;
uint32_t first_kit_reads;
uint32_t first_kit_comps;

static void kit_project(uint32_t index, const char *name) {
    project_row *row = &first_kit_projects.rows[index];
    row->facts = (project_set){.project = index + 1u, .state = PROJECT_OPEN, .name_bytes = testfit_u8(strlen(name))};
    memcpy(row->name, name, strlen(name));
    first_kit_projects.count = index + 1u;
}

void first_kit_open(void) {
    memset(&first_kit_view, 0, sizeof first_kit_view);
    memset(&first_kit_ledger, 0, sizeof first_kit_ledger);
    memset(&first_kit_issues, 0, sizeof first_kit_issues);
    memset(&first_kit_projects, 0, sizeof first_kit_projects);
    memset(&first_kit_memory, 0, sizeof first_kit_memory);
    store_count = 0;
    first_kit_reads = 0;
    first_kit_comps = FIRST_COMPS;
    kit_project(0, "Clock");
    kit_project(1, "Kettle");
    first_kit_view.now_us = (int64_t)FIRST_KIT_NOW_S * FIRST_KIT_SECOND;
    first_kit_sight = (run_screen_sight){.screen = &first_kit_view, .ledger = &first_kit_ledger, .issues = &first_kit_issues, .projects = &first_kit_projects};
}

run_ledger_row *first_kit_add(const first_kit_run *run) {
    run_ledger_row *row = &first_kit_ledger.rows[first_kit_ledger.used];
    first_kit_ledger.used++;
    *row = (run_ledger_row){.run_id = run->run_id, .project = run->project, .phase = run->phase,
                            .issue = FIRST_KIT_ISSUES + testfit_low_u8((int64_t)run->run_id)};
    row->ended_us = (int64_t)(FIRST_KIT_NOW_S - run->ago_s) * FIRST_KIT_SECOND;
    row->asked_us = row->ended_us;
    row->verdict = RUN_PATCH_GOOD;
    row->cause = RUN_AGENT_CAUSE_EXIT;
    row->patch_bytes = 1;
    row->title_bytes = testfit_u16(strlen(run->title));
    memcpy(row->title, run->title, row->title_bytes);
    return row;
}

void first_kit_pull(run_ledger_row *row, uint8_t pull_state) {
    row->pull = testfit_low_u8((int64_t)row->run_id) + 1u;
    row->pull_state = pull_state;
}

void first_kit_says(run_ledger_row *row, const char *message) {
    said_facts facts = {.mark = said_facts_mark, .message_bytes = testfit_u32(strlen(message)), .message = SAID_MESSAGE, .whole = 1};
    core_buf_t stored;
    facts.message_shown = facts.message_bytes;
    core_buf_start(&stored, stores[store_count], sizeof stores[0]);
    said_put_facts(&stored, &facts, message);
    store_bytes[store_count] = core_buf_len(&stored);
    store_count++;
    row->said = (run_ledger_said){.bytes = testfit_u16(core_buf_len(&stored)), .status = RUN_SAID_WHOLE, .message = SAID_MESSAGE};
    row->said.hash[0] = store_count;
}

static core_str_t kit_stored(const void *context, const uint8_t *hash) {
    (void)context;
    first_kit_reads++;
    if (hash[0] == 0 || hash[0] > store_count) return (core_str_t){0};
    return (core_str_t){.ptr = stores[hash[0] - 1u], .len = store_bytes[hash[0] - 1u]};
}

void first_kit_fill(void) {
    const first_from from = {.sight = &first_kit_sight, .stored = kit_stored, .memory = &first_kit_memory};
    first_facts_fill(&first_kit_facts, &from);
}

static void kit_clear(uint32_t page) {
    const a2ui_view_caps_t caps = {first_kit_comps, FIRST_PROPS, FIRST_DATA, FIRST_TEXT};
    const a2ui_view_mem_t mem = {rooms[page].comps, rooms[page].props, rooms[page].data, rooms[page].words};
    testfit_sure(a2ui_view_init(&pages[page], &caps, &mem) == A2UI_VIEW_OK);
    CORE_BUF_START(&out, out_room);
}

static bool kit_renders(uint32_t page) {
    const first_sight sight = {.run = &first_kit_sight, .facts = &first_kit_facts, .room = &panel_room};
    const uiscreens_draw draw = {.state = &sight, .bytes = sizeof sight, .out = &pages[page], .scratch = &scratch};
    first_kit_fill();
    kit_clear(page);
    return first_render(&draw) == A2UI_VIEW_OK;
}

bool first_kit_draws(void) {
    return kit_renders(shown) && a2ui_view_emit_full(&pages[shown], &scratch, &out) == A2UI_VIEW_OK;
}

bool first_kit_draws_runs(void) {
    const uiscreens_draw draw = {.state = &first_kit_sight, .bytes = sizeof first_kit_sight, .out = &pages[shown], .scratch = &scratch};
    kit_clear(shown);
    return run_screen_render(&draw) == A2UI_VIEW_OK && a2ui_view_emit_full(&pages[shown], &scratch, &out) == A2UI_VIEW_OK;
}

bool first_kit_turns(void) {
    uint32_t held = shown;
    shown = (shown + 1u) % KIT_PAGES;
    return kit_renders(shown) && a2ui_view_emit_diff(&pages[held], &pages[shown], &scratch, &out) == A2UI_VIEW_OK;
}

const char *first_kit_text(void) {
    return core_buf_cstr(&out);
}

bool first_kit_has(const char *part) {
    return strstr(first_kit_text(), part) != NULL;
}

#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum { OUT_BYTES = 65536 };

static a2ui_view_comp_t comps[RUN_SCREEN_COMPS];
static a2ui_view_prop_t props[RUN_SCREEN_PROPS];
static a2ui_view_data_t data[RUN_SCREEN_DATA];
static char words[RUN_SCREEN_TEXT];
static a2ui_view_surface_t surface;
static a2ui_view_scratch_t scratch;
static char out_room[OUT_BYTES];
static core_buf_t out;

run_view look_kit_view;
run_ledger_book look_kit_ledger;
run_issues_book look_kit_issues;
const run_screen_sight look_kit_sight = {.screen = &look_kit_view, .ledger = &look_kit_ledger, .issues = &look_kit_issues};

run_ledger_row *look_kit_open(uint8_t phase) {
    run_ledger_row *row = &look_kit_ledger.rows[0];
    memset(&look_kit_view, 0, sizeof look_kit_view);
    memset(&look_kit_ledger, 0, sizeof look_kit_ledger);
    memset(&look_kit_issues, 0, sizeof look_kit_issues);
    if (phase == RUN_PHASE_FREE) return row;
    look_kit_ledger.used = 1;
    *row = (run_ledger_row){.run_id = LOOK_KIT_RUN, .issue = LOOK_KIT_ISSUE, .phase = phase, .asked_us = LOOK_KIT_SECOND};
    look_kit_view.run_id = LOOK_KIT_RUN;
    look_kit_view.now_us = LOOK_KIT_SECOND;
    return row;
}

void look_kit_list(const char *text, uint32_t count) {
    look_kit_issues.count = count;
    look_kit_issues.text_bytes = strlen(text) & UINT32_MAX;
    memcpy(look_kit_issues.text, text, look_kit_issues.text_bytes);
}

void look_kit_rows(const char *rows) {
    run_screen_keep_rows(&look_kit_view, rows, strlen(rows) & UINT32_MAX);
}

run_screen_patch *look_kit_patch(uint32_t part, uint32_t parts) {
    run_ledger_row *row = &look_kit_ledger.rows[look_kit_ledger.used - 1u];
    run_screen_patch *patch = &look_kit_view.patch;
    row->patch_bytes = LOOK_KIT_BYTES;
    memset(row->patch, LOOK_KIT_FILL, sizeof row->patch);
    *patch = (run_screen_patch){.run_id = row->run_id, .key = LOOK_KIT_SECOND, .bytes = LOOK_KIT_BYTES, .part = part, .parts = parts,
                                .read = {.run_id = row->run_id, .parts = part + 1u}, .what = RUN_SHOW_PATCH, .open = 1};
    memcpy(patch->hash, row->patch, sizeof patch->hash);
    memcpy(patch->read.hash, row->patch, sizeof patch->read.hash);
    return patch;
}

bool look_kit_emits(void) {
    a2ui_view_caps_t caps = {RUN_SCREEN_COMPS, RUN_SCREEN_PROPS, RUN_SCREEN_DATA, RUN_SCREEN_TEXT};
    a2ui_view_mem_t mem = {comps, props, data, words};
    uiscreens_draw request = {.state = &look_kit_sight, .bytes = sizeof look_kit_sight, .out = &surface, .scratch = &scratch};
    (void)a2ui_view_init(&surface, &caps, &mem);
    (void)core_buf_init(&out, out_room, sizeof out_room);
    return run_screen_render(&request) == A2UI_VIEW_OK && a2ui_view_emit_full(&surface, &scratch, &out) == A2UI_VIEW_OK;
}

bool look_kit_has(const char *part) {
    return strstr(core_buf_cstr(&out), part) != NULL;
}

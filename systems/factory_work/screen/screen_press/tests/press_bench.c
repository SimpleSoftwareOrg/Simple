#include "systems/factory_work/screen/screen_press/tests/press_bench.h"

#include <string.h>

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 1048576, LINE_ROOM = UI_ACTION_BYTES + UI_LINE_MAX };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(screen_press_scratch)];
static _Alignas(8) unsigned char sent[LINE_ROOM];
static screen_press_state press_state;
static evtest_kit kit;

static const ev_instance instances[] = {
    {.module = &screen_press_module, .state = &press_state, .state_bytes = sizeof press_state},
};

static const ev_subsystem subsystem = {.name = "screen", .catalog = &factory_screen_catalog, .instances = instances,
                                       .instance_count = 1};

static const ev_kind_ref inputs[] = {
    {SCREEN_UI_OPENED, &ui_opened_entry}, {SCREEN_UI_ACTION, &ui_action_entry}, {SCREEN_UI_CLOSED, &ui_closed_entry},
    {SCREEN_UI_VIEWER, &ui_viewer_entry}};

bool screen_press_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &subsystem, .module = "screen.press", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = AREA_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    memset(&press_state, 0, sizeof press_state);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest *press_bench_get(void) {
    return &kit.bench;
}

static evtest_rc press_bench_send(uint16_t kind, const void *fixed, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = fixed, .time_us = PRESS_BENCH_TIME, .stored = false};
    return evtest_kit_step(&kit, &event);
}

evtest_rc press_bench_line(uint64_t conn, core_str_t line) {
    ui_action action = {.conn = conn, .bytes = 0, .reserved = 0};
    if (line.len == 0u || line.len > UI_LINE_MAX) return EVTEST_ARG;
    action.bytes = line.len & UINT32_MAX;
    memcpy(sent, &action, sizeof action);
    memcpy(sent + UI_ACTION_BYTES, line.ptr, line.len);
    return press_bench_send(SCREEN_UI_ACTION, sent, UI_ACTION_BYTES + action.bytes);
}

evtest_rc press_bench_opened(uint64_t conn) {
    ui_opened opened = {.conn = conn, .slot = 0};
    return press_bench_send(SCREEN_UI_OPENED, &opened, sizeof opened);
}

evtest_rc press_bench_viewer(uint64_t conn, uint32_t person) {
    ui_viewer viewer = {.conn = conn, .person = person, .way = UI_WAY_LOCAL, .how = UI_HOW_SETTINGS};
    return press_bench_send(SCREEN_UI_VIEWER, &viewer, sizeof viewer);
}

evtest_rc press_bench_closed(uint64_t conn) {
    ui_closed closed = {.conn = conn, .sent = 0, .drop_bytes = 0, .reason = UI_CLOSED_PEER_GONE};
    return press_bench_send(SCREEN_UI_CLOSED, &closed, sizeof closed);
}

evtest_rc press_bench_refold(void) {
    return evtest_kit_refold(&kit);
}

bool press_bench_count(screen_count *count) {
    uint32_t bytes = 0;
    const void *state = evtest_state(&kit.bench, "screen.count", &bytes);
    if (state == NULL || bytes != sizeof *count) return false;
    memcpy(count, state, sizeof *count);
    return true;
}

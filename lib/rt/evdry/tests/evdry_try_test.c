#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evdry/evdry.h"
#include "lib/rt/evdry/tests/evdry_demo.h"
#include "lib/rt/evdry/tests/evdry_kit.h"

static evdry_kit_room try_room;
static evdry_report try_report;
static evdry_config try_config;
static unsigned char try_true_before[EVDRY_KIT_VIEW_BYTES];
static unsigned char try_first_out[EVDRY_KIT_AREA_CAP];
static _Alignas(8) unsigned char alt_pages[2][EVDRY_KIT_VIEW_BYTES];

typedef struct alt_twin_ctx {
    unsigned char (*pages)[EVDRY_KIT_VIEW_BYTES];
    uint32_t calls;
} alt_twin_ctx;

static void *alt_begin(void *context) {
    alt_twin_ctx *ctx = context;
    uint32_t slot = ctx->calls % 2u;
    ctx->calls++;
    memcpy(ctx->pages[slot], try_true_before, EVDRY_KIT_VIEW_BYTES);
    return ctx->pages[slot];
}

static bool alt_forget(void *context) {
    (void)context;
    return true;
}

static uint32_t count_module_handlers(const ev_system *system) {
    uint32_t total = 0;
    for (uint16_t sub = 0; sub < system->subsystem_count; sub++) {
        const ev_subsystem *part = &system->subsystems[sub];
        for (uint16_t inst = 0; inst < part->instance_count; inst++) {
            total += part->instances[inst].module->handler_count;
        }
    }
    return total;
}

static evdry_rc try_one_handler(ctest_t *test, uint16_t handler_idx, uint64_t seq, evstep_result *result) {
    evdry_demo_ask ask = {.request = 10 + handler_idx, .amount = 50};
    evdry_demo_added added = {.request = 10 + handler_idx, .total = 75};
    rawfile_origin origin = {.system = 2, .seq = 1, .offset = 64, .crc = 0x12345678u};
    evstep_input input = {.system = 0, .stored = false};
    evstep_area area = {.bytes = try_room.area, .used = 0, .cap = sizeof try_room.area};
    memset(try_room.area, 0, sizeof try_room.area);
    if (handler_idx == 0) {
        input.head = (ev_head){.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .seq = seq, .time_us = 100};
        input.payload = (const unsigned char *)&ask;
    } else {
        input.origin = &origin;
        input.head = (ev_head){.len = sizeof added, .kind = EVDRY_DEMO_FOREIGN_ADDED, .seq = seq, .time_us = 200};
        input.payload = (const unsigned char *)&added;
    }
    CHECK_EQ_I64(test, try_room.twin.state, EVDRY_KIT_RESTS);
    return evdry_try(&try_room.dry, &input, &area, result);
}

static void t_a_try_leaves_the_true_state_untouched(ctest_t *test) {
    evdry_kit_opts opts = {.system = &evdry_demo_kiosk, .system_index = 0, .check_states = true};
    evstep_result result;
    const ev_module *desk = evdry_demo_kiosk.subsystems[0].instances[0].module;
    uint32_t table_handlers = count_module_handlers(&evdry_demo_kiosk);
    uint32_t tried = 0;
    CHECK_EQ_I64(test, evdry_kit_open_copy(&try_room, &opts, &try_report), EVDRY_OK);
    CHECK_EQ_U64(test, table_handlers, EVDRY_DEMO_HANDLER_COUNT);
    memcpy(try_true_before, evdry_kit_true(&try_room), sizeof try_true_before);
    for (uint16_t idx = 0; idx < desk->handler_count; idx++) {
        CHECK_EQ_I64(test, try_one_handler(test, idx, 1 + idx, &result), EVDRY_OK);
        CHECK(test, result.bytes > 0);
        CHECK_EQ_I64(test, try_room.twin.state, EVDRY_KIT_RESTS);
        CHECK(test, memcmp(try_true_before, evdry_kit_true(&try_room), sizeof try_true_before) == 0);
        tried++;
    }
    CHECK_EQ_U64(test, tried, table_handlers);
    evdry_kit_close(&try_room);
}

static void t_a_refused_try_leaves_the_true_state_untouched(ctest_t *test) {
    evdry_kit_opts opts = {.system = &evdry_refuse_kiosk, .system_index = 0, .check_states = true};
    evdry_demo_ask ask = {.request = 1, .amount = 5};
    evstep_input input = {.system = 0, .stored = false,
                          .head = {.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .seq = 1, .time_us = 10},
                          .payload = (const unsigned char *)&ask};
    evstep_area area = {.bytes = try_room.area, .used = 0, .cap = sizeof try_room.area};
    evstep_result result;
    CHECK_EQ_I64(test, evdry_kit_open_copy(&try_room, &opts, &try_report), EVDRY_OK);
    memcpy(try_true_before, evdry_kit_true(&try_room), sizeof try_true_before);
    memset(try_room.area, 0, sizeof try_room.area);
    CHECK_EQ_I64(test, evdry_try(&try_room.dry, &input, &area, &result), EVDRY_REFUSED);
    CHECK_EQ_I64(test, result.reason, EV_REFUSED_TOO_MANY_EMITS);
    CHECK_EQ_I64(test, try_room.twin.state, EVDRY_KIT_RESTS);
    CHECK(test, memcmp(try_true_before, evdry_kit_true(&try_room), sizeof try_true_before) == 0);
    input.head.kind = EVDRY_DEMO_DESK_WAITING;
    CHECK_EQ_I64(test, evdry_try(&try_room.dry, &input, &area, &result), EVDRY_NOT_INPUT);
    CHECK_EQ_I64(test, try_room.twin.state, EVDRY_KIT_RESTS);
    CHECK(test, memcmp(try_true_before, evdry_kit_true(&try_room), sizeof try_true_before) == 0);
    evdry_kit_close(&try_room);
}

static void t_a_largest_group_try_leaves_the_true_state_untouched(ctest_t *test) {
    evdry_kit_opts opts = {.system = &evdry_big_kiosk, .system_index = 0, .check_states = true};
    evdry_demo_ask ask = {.request = 7, .amount = 9};
    evstep_input input = {.system = 0, .stored = false,
                          .head = {.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .seq = 1, .time_us = 10},
                          .payload = (const unsigned char *)&ask};
    evstep_area area = {.bytes = try_room.area, .used = 0, .cap = sizeof try_room.area};
    evstep_result result;
    CHECK_EQ_I64(test, evdry_kit_open_copy(&try_room, &opts, &try_report), EVDRY_OK);
    memcpy(try_true_before, evdry_kit_true(&try_room), sizeof try_true_before);
    memset(try_room.area, 0, sizeof try_room.area);
    CHECK_EQ_I64(test, evdry_try(&try_room.dry, &input, &area, &result), EVDRY_OK);
    CHECK_EQ_U64(test, result.records, 1u + EVDRY_DEMO_BIG_MOST);
    CHECK(test, result.bytes > 500u);
    CHECK_EQ_I64(test, try_room.twin.state, EVDRY_KIT_RESTS);
    CHECK(test, memcmp(try_true_before, evdry_kit_true(&try_room), sizeof try_true_before) == 0);
    evdry_kit_close(&try_room);
}

static void t_two_tries_in_a_row_match(ctest_t *test) {
    evdry_kit_opts opts = {.system = &evdry_demo_kiosk, .system_index = 0, .check_states = true};
    evstep_result first;
    evstep_result second;
    CHECK_EQ_I64(test, evdry_kit_open_copy(&try_room, &opts, &try_report), EVDRY_OK);
    memcpy(try_true_before, evdry_kit_true(&try_room), sizeof try_true_before);
    CHECK_EQ_I64(test, try_one_handler(test, 0, 1, &first), EVDRY_OK);
    memcpy(try_first_out, try_room.area, first.bytes);
    CHECK_EQ_I64(test, try_one_handler(test, 0, 1, &second), EVDRY_OK);
    CHECK_EQ_U64(test, first.bytes, second.bytes);
    CHECK_EQ_U64(test, first.records, second.records);
    CHECK(test, memcmp(try_first_out, try_room.area, first.bytes) == 0);
    CHECK(test, memcmp(try_true_before, evdry_kit_true(&try_room), sizeof try_true_before) == 0);
    evdry_kit_close(&try_room);
}

static void t_cheat_write_is_caught_and_isolated(ctest_t *test) {
    evdry_kit_opts checked_opts = {.system = &evdry_cheat_kiosk, .system_index = 0, .check_states = true};
    evdry_kit_opts fast_opts = {.system = &evdry_cheat_kiosk, .system_index = 0, .check_states = false};
    evdry_demo_ask ask = {.request = 1, .amount = 2};
    evstep_input input = {.system = 0, .stored = false,
                          .head = {.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .seq = 1, .time_us = 10},
                          .payload = (const unsigned char *)&ask};
    evstep_area area = {.bytes = try_room.area, .used = 0, .cap = sizeof try_room.area};
    evstep_result result;
    CHECK_EQ_I64(test, evdry_kit_open_copy(&try_room, &checked_opts, &try_report), EVDRY_OK);
    memcpy(try_true_before, evdry_kit_true(&try_room), sizeof try_true_before);
    memset(try_room.area, 0, sizeof try_room.area);
    CHECK_EQ_I64(test, evdry_try(&try_room.dry, &input, &area, &result), EVDRY_REFUSED);
    CHECK_EQ_I64(test, result.reason, EV_REFUSED_STATE_CHANGED);
    CHECK(test, memcmp(try_true_before, evdry_kit_true(&try_room), sizeof try_true_before) == 0);
    evdry_kit_close(&try_room);
    CHECK_EQ_I64(test, evdry_kit_open_copy(&try_room, &fast_opts, &try_report), EVDRY_OK);
    memcpy(try_true_before, evdry_kit_true(&try_room), sizeof try_true_before);
    area.used = 0;
    CHECK_EQ_I64(test, evdry_try(&try_room.dry, &input, &area, &result), EVDRY_OK);
    CHECK(test, memcmp(try_true_before, evdry_kit_true(&try_room), sizeof try_true_before) == 0);
    evdry_kit_close(&try_room);
}

static const evdry_twin_ops alt_twin_ops = {.begin = alt_begin, .forget = alt_forget};

static void fill_alt_config(alt_twin_ctx *ctx) {
    try_config = (evdry_config){
        .system = &evdry_demo_kiosk,
        .twin = {.true_base = try_true_before, .view_bytes = EVDRY_KIT_VIEW_BYTES, .ops = &alt_twin_ops, .context = ctx},
        .table_mem = try_room.table,
        .table_bytes = sizeof try_room.table,
        .true_tables = {.kinds = try_room.true_kinds, .kind_cap = EVDRY_KIT_KINDS_CAP, .refs = try_room.true_refs,
                        .ref_cap = EVDRY_KIT_REFS_CAP, .instances = try_room.true_instances,
                        .instance_cap = EVDRY_KIT_INST_CAP},
        .trial_tables = {.kinds = try_room.trial_kinds, .kind_cap = EVDRY_KIT_KINDS_CAP, .refs = try_room.trial_refs,
                         .ref_cap = EVDRY_KIT_REFS_CAP, .instances = try_room.trial_instances,
                         .instance_cap = EVDRY_KIT_INST_CAP},
        .scratch = try_room.scratch,
        .scratch_bytes = sizeof try_room.scratch,
        .check_states = true,
    };
}

static void t_dynamic_trial_base_rebases(ctest_t *test) {
    static alt_twin_ctx ctx;
    ctx = (alt_twin_ctx){.pages = alt_pages, .calls = 0};
    evstep_result first;
    evstep_result second;
    evdry_demo_ask ask = {.request = 4, .amount = 8};
    evstep_input input = {.system = 0, .stored = false,
                          .head = {.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .seq = 1, .time_us = 1},
                          .payload = (const unsigned char *)&ask};
    evstep_area area = {.bytes = try_room.area, .used = 0, .cap = sizeof try_room.area};
    fill_alt_config(&ctx);
    CHECK_EQ_I64(test, evdry_open(&try_room.dry, &try_config, &try_report), EVDRY_OK);
    memset(try_room.area, 0, sizeof try_room.area);
    CHECK_EQ_I64(test, evdry_try(&try_room.dry, &input, &area, &first), EVDRY_OK);
    memcpy(try_first_out, try_room.area, first.bytes);
    area.used = 0;
    memset(try_room.area, 0, sizeof try_room.area);
    CHECK_EQ_I64(test, evdry_try(&try_room.dry, &input, &area, &second), EVDRY_OK);
    CHECK_EQ_U64(test, ctx.calls, 2);
    CHECK_EQ_U64(test, first.bytes, second.bytes);
    CHECK(test, memcmp(try_first_out, try_room.area, first.bytes) == 0);
    evdry_close(&try_room.dry);
}

static void t_try_writes_scratch_and_keeps_next_seq(ctest_t *test) {
    evdry_kit_opts opts = {.system = &evdry_demo_kiosk, .system_index = 0, .check_states = true};
    evstep_result result;
    uint64_t seq_before;
    CHECK_EQ_I64(test, evdry_kit_open_copy(&try_room, &opts, &try_report), EVDRY_OK);
    memset(try_room.scratch, 0x5A, sizeof try_room.scratch);
    seq_before = evdry_next_seq(&try_room.dry);
    CHECK_EQ_I64(test, try_one_handler(test, 0, seq_before, &result), EVDRY_OK);
    CHECK_EQ_U64(test, try_room.scratch[0], 0);
    CHECK_EQ_U64(test, try_room.scratch[EVDRY_KIT_SCRATCH_CAP - 1], 0);
    CHECK_EQ_U64(test, evdry_next_seq(&try_room.dry), seq_before);
    evdry_kit_close(&try_room);
}

CTEST_SUITE("evdry_try",
            {"a_try_leaves_the_true_state_untouched", t_a_try_leaves_the_true_state_untouched},
            {"a_refused_try_leaves_the_true_state_untouched", t_a_refused_try_leaves_the_true_state_untouched},
            {"a_largest_group_try_leaves_the_true_state_untouched",
             t_a_largest_group_try_leaves_the_true_state_untouched},
            {"two_tries_in_a_row_match", t_two_tries_in_a_row_match},
            {"cheat_write_is_caught_and_isolated", t_cheat_write_is_caught_and_isolated},
            {"try_writes_scratch_and_keeps_next_seq", t_try_writes_scratch_and_keeps_next_seq},
            {"dynamic_trial_base_rebases", t_dynamic_trial_base_rebases})

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evdry/evdry.h"
#include "lib/rt/evdry/tests/evdry_demo.h"
#include "lib/rt/evdry/tests/evdry_kit.h"

static evdry_kit_room args_room;
static evdry_report args_report;
static evdry_config args_config;
static rawfile_record args_record;
static unsigned char args_true[EVDRY_KIT_VIEW_BYTES];
static unsigned char args_trial[EVDRY_KIT_VIEW_BYTES];

typedef struct stub_twin_ctx {
    bool begin_null;
    bool unaligned;
    bool forget_fail;
} stub_twin_ctx;

static void *stub_begin(void *context) {
    stub_twin_ctx *ctx = context;
    if (ctx->begin_null) return NULL;
    if (ctx->unaligned) return args_trial + 1;
    return args_trial;
}

static bool stub_forget(void *context) {
    stub_twin_ctx *ctx = context;
    return !ctx->forget_fail;
}

static const evdry_twin_ops stub_twin_ops = {.begin = stub_begin, .forget = stub_forget};

static void fill_stub_config(stub_twin_ctx *ctx) {
    args_config = (evdry_config){
        .system = &evdry_demo_kiosk,
        .twin = {.true_base = args_true, .view_bytes = sizeof args_true, .ops = &stub_twin_ops, .context = ctx},
        .table_mem = args_room.table,
        .table_bytes = sizeof args_room.table,
        .true_tables = {.kinds = args_room.true_kinds, .kind_cap = EVDRY_KIT_KINDS_CAP, .refs = args_room.true_refs,
                        .ref_cap = EVDRY_KIT_REFS_CAP, .instances = args_room.true_instances,
                        .instance_cap = EVDRY_KIT_INST_CAP},
        .trial_tables = {.kinds = args_room.trial_kinds, .kind_cap = EVDRY_KIT_KINDS_CAP, .refs = args_room.trial_refs,
                         .ref_cap = EVDRY_KIT_REFS_CAP, .instances = args_room.trial_instances,
                         .instance_cap = EVDRY_KIT_INST_CAP},
        .scratch = args_room.scratch,
        .scratch_bytes = sizeof args_room.scratch,
        .check_states = true,
    };
}

static void t_null_and_closed_are_refused(ctest_t *test) {
    evdry_need_bytes need;
    evstep_input input = {0};
    evstep_area area = {0};
    evstep_result result = {0};
    CHECK_EQ_I64(test, evdry_need(NULL, &need, &args_report), EVDRY_ARG);
    CHECK_EQ_I64(test, evdry_open(NULL, NULL, &args_report), EVDRY_ARG);
    memset(&args_room.dry, 0, sizeof args_room.dry);
    memset(&args_record, 0, sizeof args_record);
    CHECK_EQ_I64(test, evdry_take(&args_room.dry, &args_record), EVDRY_ARG);
    CHECK_EQ_I64(test, evdry_try(&args_room.dry, &input, &area, &result), EVDRY_ARG);
    CHECK_EQ_I64(test, evdry_clear(&args_room.dry), EVDRY_ARG);
    CHECK_EQ_U64(test, evdry_next_seq(&args_room.dry), 0);
    CHECK_EQ_U64(test, evdry_system(&args_room.dry), EV_NO_KIND);
    CHECK(test, evdry_plan(&args_room.dry) == NULL);
    CHECK(test, evdry_state(&args_room.dry, 0, NULL) == NULL);
    CHECK(test, strcmp(evdry_result_name(EVDRY_OK), "ok") == 0);
    CHECK(test, strcmp(evdry_result_name((evdry_rc)999), "unknown-result") == 0);
}

static void t_bad_config_and_alignment_are_refused(ctest_t *test) {
    static stub_twin_ctx ctx;
    ctx = (stub_twin_ctx){0};
    fill_stub_config(&ctx);
    args_config.system_index = 2;
    CHECK_EQ_I64(test, evdry_open(&args_room.dry, &args_config, &args_report), EVDRY_ARG);
    fill_stub_config(&ctx);
    args_config.twin.true_base = args_true + 1;
    CHECK_EQ_I64(test, evdry_open(&args_room.dry, &args_config, &args_report), EVDRY_ARG);
    fill_stub_config(&ctx);
    args_config.table_mem = args_room.table + 1;
    CHECK_EQ_I64(test, evdry_open(&args_room.dry, &args_config, &args_report), EVDRY_ARG);
    fill_stub_config(&ctx);
    args_config.scratch = args_room.scratch + 1;
    CHECK_EQ_I64(test, evdry_open(&args_room.dry, &args_config, &args_report), EVDRY_ARG);
}

static void check_twin_edges(ctest_t *test, stub_twin_ctx *ctx, evstep_input *input) {
    evstep_area area = {.bytes = args_room.area, .used = 0, .cap = sizeof args_room.area};
    evstep_result result;
    ctx->begin_null = true;
    CHECK_EQ_I64(test, evdry_try(&args_room.dry, input, &area, &result), EVDRY_TWIN);
    ctx->begin_null = false;
    ctx->unaligned = true;
    CHECK_EQ_I64(test, evdry_try(&args_room.dry, input, &area, &result), EVDRY_TWIN);
    ctx->unaligned = false;
    ctx->forget_fail = true;
    memset(args_room.area, 0, sizeof args_room.area);
    CHECK_EQ_I64(test, evdry_try(&args_room.dry, input, &area, &result), EVDRY_TWIN);
    ctx->forget_fail = false;
    CHECK_EQ_I64(test, evdry_try(&args_room.dry, input, &area, &result), EVDRY_SPOILED);
    CHECK_EQ_I64(test, evdry_clear(&args_room.dry), EVDRY_SPOILED);
}

static void t_twin_failures_spoil_the_handle(ctest_t *test) {
    static stub_twin_ctx ctx;
    ctx = (stub_twin_ctx){0};
    evdry_demo_ask ask = {.request = 1, .amount = 2};
    evstep_input input = {.system = 1, .stored = false,
                          .head = {.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .seq = 1, .time_us = 1},
                          .payload = (const unsigned char *)&ask};
    evstep_area area = {.bytes = args_room.area, .used = 0, .cap = sizeof args_room.area};
    evstep_result result;
    fill_stub_config(&ctx);
    CHECK_EQ_I64(test, evdry_open(&args_room.dry, &args_config, &args_report), EVDRY_OK);
    CHECK_EQ_I64(test, evdry_try(&args_room.dry, &input, &area, &result), EVDRY_SYSTEM);
    input.system = 0;
    check_twin_edges(test, &ctx, &input);
    evdry_close(&args_room.dry);
}

static void t_solo_bidi_and_system_index_one(ctest_t *test) {
    evdry_kit_opts solo0 = {.system = &evdry_solo_kiosk, .system_index = 0, .check_states = true};
    evdry_kit_opts solo1 = {.system = &evdry_solo_kiosk, .system_index = 1, .check_states = true};
    evdry_kit_opts bidi = {.system = &evdry_bidi_kiosk, .system_index = 0, .check_states = true};
    evdry_demo_ask ask = {.request = 3, .amount = 4};
    evstep_input input = {.system = 0, .stored = false,
                          .head = {.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .seq = 1, .time_us = 1},
                          .payload = (const unsigned char *)&ask};
    evstep_area area = {.bytes = args_room.area, .used = 0, .cap = sizeof args_room.area};
    evstep_result result;
    CHECK_EQ_I64(test, evdry_kit_open_copy(&args_room, &solo0, &args_report), EVDRY_OK);
    CHECK_EQ_U64(test, args_room.dry.application.system_count, 1);
    memset(args_room.area, 0, sizeof args_room.area);
    CHECK_EQ_I64(test, evdry_try(&args_room.dry, &input, &area, &result), EVDRY_OK);
    evdry_kit_close(&args_room);
    CHECK_EQ_I64(test, evdry_kit_open_copy(&args_room, &solo1, &args_report), EVDRY_OK);
    CHECK_EQ_U64(test, evdry_system(&args_room.dry), 1);
    CHECK_EQ_U64(test, args_room.dry.application.system_count, 2);
    input.system = 1;
    area.used = 0;
    memset(args_room.area, 0, sizeof args_room.area);
    CHECK_EQ_I64(test, evdry_try(&args_room.dry, &input, &area, &result), EVDRY_OK);
    evdry_kit_close(&args_room);
    CHECK_EQ_I64(test, evdry_kit_open_copy(&args_room, &bidi, &args_report), EVDRY_OK);
    evdry_kit_close(&args_room);
}

static void t_apps_hash_mismatch_is_refused(ctest_t *test) {
    static const ev_field bad_fields[] = {{.name = "request", .scalar = EV_U32, .offset = 0, .count = 1}};
    static const ev_entry bad_ask = {.name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = 4, .fields = bad_fields, .field_count = 1};
    static const ev_entry *const bad_entries[] = {&bad_ask};
    static const ev_catalog bad_cat = {.name = "kiosk.desk", .scope = 1, .entries = bad_entries, .entry_count = 1};
    static const ev_subsystem bad_sub = {.name = "desk", .catalog = &bad_cat};
    static const ev_system bad_sys = {.name = "kiosk", .subsystems = &bad_sub, .subsystem_count = 1};
    const ev_system *apps[1] = {&bad_sys};
    static stub_twin_ctx ctx;
    ctx = (stub_twin_ctx){0};
    fill_stub_config(&ctx);
    args_config.apps = apps;
    args_config.app_count = 1;
    CHECK_EQ_I64(test, evdry_open(&args_room.dry, &args_config, &args_report), EVDRY_GRAFT);
    CHECK_EQ_I64(test, args_report.graft.result, EVGRAFT_ENTRY_CHANGED);
}

CTEST_SUITE("evdry_args",
            {"null_and_closed_are_refused", t_null_and_closed_are_refused},
            {"bad_config_and_alignment_are_refused", t_bad_config_and_alignment_are_refused},
            {"twin_failures_spoil_the_handle", t_twin_failures_spoil_the_handle},
            {"solo_bidi_and_system_index_one", t_solo_bidi_and_system_index_one},
            {"apps_hash_mismatch_is_refused", t_apps_hash_mismatch_is_refused})

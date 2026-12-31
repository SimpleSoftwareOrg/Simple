#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evdry/evdry.h"
#include "lib/rt/evdry/tests/evdry_demo.h"
#include "lib/rt/evdry/tests/evdry_kit.h"

static evdry_kit_room lim_room;
static evdry_report lim_report;
static evdry_config lim_config;
static evdry_need_bytes lim_need;
static rawfile_record lim_record;
static unsigned char lim_rec_buf[256];
static unsigned char lim_true[EVDRY_KIT_VIEW_BYTES];
static unsigned char lim_trial[EVDRY_KIT_VIEW_BYTES];
static const ev_entry *lim_foreign_entries[EV_MAX_INPUTS + 1];
static ev_kind_ref lim_inputs[EV_MAX_INPUTS + 1];
static ev_entry lim_entry_objs[EV_MAX_INPUTS + 1];
static ev_fold lim_folds[EV_MAX_INPUTS + 1];
static ev_emit lim_emits[EV_MAX_OUTLETS + 1];
static ev_handler lim_out_handlers[13];
static ev_selector lim_selectors[5];
static ev_module lim_modules[5];
static ev_instance lim_shared[5];
static char lim_lib_names[EV_MAX_LIBRARIES + 1][8];
static ev_field lim_field = {.name = "mark", .scalar = EV_U64, .offset = 0, .count = 1};
static const ev_field lim_big_ask_fields[] = {
    {.name = "request", .scalar = EV_U64, .offset = 0, .count = 1},
    {.name = "amount", .scalar = EV_I64, .offset = 8, .count = 1},
};
static const ev_field lim_big_120_field = {.name = "words", .scalar = EV_U64, .offset = 0, .count = 15};
static const ev_field lim_big_200_field = {.name = "words", .scalar = EV_U64, .offset = 0, .count = 25};
static const ev_entry lim_big_ask = {.name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = 16, .fields = lim_big_ask_fields, .field_count = 2};
static const ev_entry lim_big_out120 = {.name = "ext.out120", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY,
                                        .fixed_bytes = 120, .fields = &lim_big_120_field, .field_count = 1};
static const ev_entry lim_big_out200 = {.name = "ext.out200", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY,
                                        .fixed_bytes = 200, .fields = &lim_big_200_field, .field_count = 1};
static const ev_entry lim_big_bidi200 = {.name = "ext.bidi200", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = 200, .fields = &lim_big_200_field, .field_count = 1};

_Static_assert(EV_MAX_OUTLETS == EV_MAX_INPUTS, "outlet and input caps match");

static void lim_noop_fold(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static void lim_noop_handle(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static void *lim_begin(void *context) {
    (void)context;
    return lim_trial;
}

static bool lim_forget(void *context) {
    (void)context;
    return true;
}

static const evdry_twin_ops lim_twin_ops = {.begin = lim_begin, .forget = lim_forget};

static void fill_exact_config(void) {
    lim_config = (evdry_config){
        .system = &evdry_demo_kiosk,
        .twin = {.true_base = lim_true, .view_bytes = lim_need.state_bytes, .ops = &lim_twin_ops},
        .table_mem = lim_room.table,
        .table_bytes = lim_need.table_bytes,
        .true_tables = {.kinds = lim_room.true_kinds, .kind_cap = lim_need.kinds, .refs = lim_room.true_refs,
                        .ref_cap = lim_need.refs, .instances = lim_room.true_instances,
                        .instance_cap = lim_need.instances},
        .trial_tables = {.kinds = lim_room.trial_kinds, .kind_cap = lim_need.kinds, .refs = lim_room.trial_refs,
                         .ref_cap = lim_need.refs, .instances = lim_room.trial_instances,
                         .instance_cap = lim_need.instances},
        .scratch = lim_room.scratch,
        .scratch_bytes = sizeof lim_room.scratch,
        .check_states = true,
    };
}

static void check_one_less_fails(ctest_t *test) {
    fill_exact_config();
    lim_config.table_bytes = lim_need.table_bytes - 1;
    CHECK_EQ_I64(test, evdry_open(&lim_room.dry, &lim_config, &lim_report), EVDRY_MEMORY);
    fill_exact_config();
    lim_config.twin.view_bytes = lim_need.state_bytes - 1;
    CHECK_EQ_I64(test, evdry_open(&lim_room.dry, &lim_config, &lim_report), EVDRY_MEMORY);
    fill_exact_config();
    lim_config.true_tables.kind_cap = lim_need.kinds - 1;
    CHECK_EQ_I64(test, evdry_open(&lim_room.dry, &lim_config, &lim_report), EVDRY_MEMORY);
    fill_exact_config();
    lim_config.true_tables.ref_cap = lim_need.refs - 1;
    CHECK_EQ_I64(test, evdry_open(&lim_room.dry, &lim_config, &lim_report), EVDRY_MEMORY);
    fill_exact_config();
    lim_config.true_tables.instance_cap = lim_need.instances - 1;
    CHECK_EQ_I64(test, evdry_open(&lim_room.dry, &lim_config, &lim_report), EVDRY_MEMORY);
    fill_exact_config();
    lim_config.trial_tables.kind_cap = lim_need.kinds - 1;
    CHECK_EQ_I64(test, evdry_open(&lim_room.dry, &lim_config, &lim_report), EVDRY_MEMORY);
}

static void t_exact_need_succeeds_and_one_less_fails(ctest_t *test) {
    evdry_need_args nargs = {.system = &evdry_demo_kiosk};
    CHECK_EQ_I64(test, evdry_need(&nargs, &lim_need, &lim_report), EVDRY_OK);
    CHECK(test, lim_need.has_peer);
    CHECK_EQ_U64(test, lim_need.standin_inputs, 2);
    CHECK_EQ_U64(test, lim_need.standin_outlets, 1);
    CHECK_EQ_U64(test, lim_need.standin_routes, 3);
    fill_exact_config();
    CHECK_EQ_I64(test, evdry_open(&lim_room.dry, &lim_config, &lim_report), EVDRY_OK);
    evdry_close(&lim_room.dry);
    check_one_less_fails(test);
}

static void t_standin_input_limit_is_enforced(ctest_t *test) {
    ev_catalog foreign_cat;
    ev_system system;
    evdry_need_args nargs;
    for (uint16_t idx = 0; idx < EV_MAX_INPUTS + 1; idx++) {
        lim_entry_objs[idx] = (ev_entry){.name = "ext.ev", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY,
                                         .fixed_bytes = 8, .fields = &lim_field, .field_count = 1};
        lim_foreign_entries[idx] = &lim_entry_objs[idx];
        lim_inputs[idx] = (ev_kind_ref){.kind = (uint16_t)(EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + idx),
                                        .entry = &lim_entry_objs[idx]};
    }
    foreign_cat = (ev_catalog){.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN, .entries = lim_foreign_entries,
                               .entry_count = EV_MAX_INPUTS + 1};
    system = (ev_system){.name = "kiosk", .foreign = &foreign_cat, .inputs = lim_inputs,
                         .input_count = EV_MAX_INPUTS + 1};
    nargs = (evdry_need_args){.system = &system};
    CHECK_EQ_I64(test, evdry_need(&nargs, &lim_need, &lim_report), EVDRY_GRAFT);
    foreign_cat.entry_count = EV_MAX_INPUTS;
    system.input_count = EV_MAX_INPUTS;
    CHECK_EQ_I64(test, evdry_need(&nargs, &lim_need, &lim_report), EVDRY_OK);
    CHECK_EQ_U64(test, lim_need.standin_outlets, EV_MAX_INPUTS);
}

static void t_next_seq_at_max_is_refused(ctest_t *test) {
    evdry_kit_opts opts = {.system = &evdry_demo_kiosk, .system_index = 0, .check_states = true};
    evdry_demo_ask ask = {.request = 1, .amount = 1};
    evdry_kit_event spec = {.system = 1,
                            .head = {.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .seq = UINT64_MAX, .time_us = 1},
                            .payload = &ask};
    uint32_t len = evdry_kit_seal_event(lim_rec_buf, sizeof lim_rec_buf, &spec);
    CHECK(test, len > 0 && evdry_kit_parse(lim_rec_buf, len, &lim_record));
    CHECK_EQ_I64(test, evdry_kit_open_copy(&lim_room, &opts, &lim_report), EVDRY_OK);
    lim_room.dry.next_seq = UINT64_MAX;
    CHECK_EQ_I64(test, evdry_take(&lim_room.dry, &lim_record), EVDRY_SEQUENCE);
    CHECK_EQ_U64(test, evdry_next_seq(&lim_room.dry), UINT64_MAX);
    evdry_kit_close(&lim_room);
}

static void t_solo_index_one_exact_need(ctest_t *test) {
    evdry_need_args nargs = {.system = &evdry_solo_kiosk, .system_index = 1};
    evdry_config cfg;
    CHECK_EQ_I64(test, evdry_need(&nargs, &lim_need, &lim_report), EVDRY_OK);
    CHECK(test, lim_need.has_peer);
    cfg = (evdry_config){
        .system = &evdry_solo_kiosk,
        .system_index = 1,
        .twin = {.true_base = lim_true, .view_bytes = lim_need.state_bytes, .ops = &lim_twin_ops},
        .table_mem = lim_room.table,
        .table_bytes = lim_need.table_bytes,
        .true_tables = {.kinds = lim_room.true_kinds, .kind_cap = lim_need.kinds, .refs = lim_room.true_refs,
                        .ref_cap = lim_need.refs, .instances = lim_room.true_instances,
                        .instance_cap = lim_need.instances},
        .trial_tables = {.kinds = lim_room.trial_kinds, .kind_cap = lim_need.kinds, .refs = lim_room.trial_refs,
                         .ref_cap = lim_need.refs, .instances = lim_room.trial_instances,
                         .instance_cap = lim_need.instances},
        .scratch = lim_room.scratch,
        .scratch_bytes = sizeof lim_room.scratch,
        .check_states = true,
    };
    CHECK_EQ_I64(test, evdry_open(&lim_room.dry, &cfg, &lim_report), EVDRY_OK);
    CHECK_EQ_I64(test, lim_report.plan, EVPLAN_OK);
    evdry_close(&lim_room.dry);
    cfg.true_tables.kind_cap = lim_need.kinds - 1;
    CHECK_EQ_I64(test, evdry_open(&lim_room.dry, &cfg, &lim_report), EVDRY_MEMORY);
}

static void init_consumed_foreign(void) {
    for (uint16_t idx = 0; idx < EV_MAX_INPUTS + 1; idx++) {
        lim_entry_objs[idx] = (ev_entry){.name = "ext.ev", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = 8, .fields = &lim_field, .field_count = 1};
        lim_foreign_entries[idx] = &lim_entry_objs[idx];
        lim_folds[idx] = (ev_fold){.kind = (uint16_t)(EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + idx),
                                   .least = 8, .entry = &lim_entry_objs[idx], .fold = lim_noop_fold};
    }
    for (uint16_t group = 0; group < 5; group++) {
        uint16_t start = (uint16_t)(group * EV_MAX_FOLDS);
        uint16_t count = group < 4 ? EV_MAX_FOLDS : 1;
        lim_selectors[group] = (ev_selector){.name = "lim.sel", .offset = 0, .bytes = 8,
                                             .folds = &lim_folds[start], .fold_count = count};
        lim_modules[group] = (ev_module){.name = "lim.mod", .selectors = &lim_selectors[group],
                                         .selector_count = 1, .state_bytes = 8};
        lim_shared[group] = (ev_instance){.module = &lim_modules[group], .state_bytes = 8};
    }
}

static void t_standin_consumed_input_limit_is_enforced(ctest_t *test) {
    ev_catalog foreign_cat;
    ev_system system;
    evdry_need_args nargs;
    init_consumed_foreign();
    foreign_cat = (ev_catalog){.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN, .entries = lim_foreign_entries,
                               .entry_count = EV_MAX_INPUTS};
    system = (ev_system){.name = "kiosk", .foreign = &foreign_cat, .shared = lim_shared, .shared_count = 4};
    nargs = (evdry_need_args){.system = &system};
    CHECK_EQ_I64(test, evdry_need(&nargs, &lim_need, &lim_report), EVDRY_OK);
    CHECK_EQ_U64(test, lim_need.standin_inputs, EV_MAX_INPUTS);
    CHECK_EQ_U64(test, lim_need.standin_outlets, 0);
    foreign_cat.entry_count = EV_MAX_INPUTS + 1;
    system.shared_count = 5;
    CHECK_EQ_I64(test, evdry_need(&nargs, &lim_need, &lim_report), EVDRY_LIMIT);
}

static void t_standin_library_limit_is_enforced(ctest_t *test) {
    ev_catalog foreign_cat;
    ev_system system;
    evdry_need_args nargs;
    for (uint16_t idx = 0; idx < EV_MAX_LIBRARIES + 1; idx++) {
        lim_lib_names[idx][0] = 'l';
        lim_lib_names[idx][1] = (char)('a' + idx);
        memcpy(lim_lib_names[idx] + 2, ".ev", 4);
        lim_entry_objs[idx] = (ev_entry){.name = lim_lib_names[idx], .border = EV_EXTERNAL,
                                         .use = EV_RECORDED_ONLY, .fixed_bytes = 8, .fields = &lim_field,
                                         .field_count = 1};
        lim_foreign_entries[idx] = &lim_entry_objs[idx];
    }
    foreign_cat = (ev_catalog){.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN, .entries = lim_foreign_entries,
                               .entry_count = EV_MAX_LIBRARIES};
    system = (ev_system){.name = "kiosk", .foreign = &foreign_cat};
    nargs = (evdry_need_args){.system = &system};
    CHECK_EQ_I64(test, evdry_need(&nargs, &lim_need, &lim_report), EVDRY_OK);
    foreign_cat.entry_count = EV_MAX_LIBRARIES + 1;
    CHECK_EQ_I64(test, evdry_need(&nargs, &lim_need, &lim_report), EVDRY_LIMIT);
}

static void t_null_report_is_safe(ctest_t *test) {
    evdry_need_args nargs = {.system = &evdry_demo_kiosk};
    CHECK_EQ_I64(test, evdry_need(&nargs, &lim_need, NULL), EVDRY_OK);
    fill_exact_config();
    CHECK_EQ_I64(test, evdry_open(&lim_room.dry, &lim_config, NULL), EVDRY_OK);
    evdry_close(&lim_room.dry);
}

static void init_emitted_foreign(void) {
    uint16_t start = 0;
    for (uint16_t idx = 0; idx < EV_MAX_OUTLETS + 1; idx++) {
        lim_entry_objs[idx] = (ev_entry){.name = "ext.ev", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY,
                                         .fixed_bytes = 8, .fields = &lim_field, .field_count = 1};
        lim_foreign_entries[idx] = &lim_entry_objs[idx];
        lim_emits[idx] = (ev_emit){.kind = (uint16_t)(EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + idx),
                                   .most = 1, .entry = &lim_entry_objs[idx]};
    }
    for (uint16_t hdx = 0; hdx < 13; hdx++) {
        uint16_t count = hdx < 12 ? EV_MAX_EMITS : 16;
        lim_out_handlers[hdx] = (ev_handler){.kind = EVDRY_DEMO_DESK_ASK, .least = 16, .entry = &lim_big_ask,
                                             .handle = lim_noop_handle, .emits = &lim_emits[start],
                                             .emit_count = count};
        start = (uint16_t)(start + EV_MAX_EMITS);
    }
}

static void t_standin_outlet_limit_is_enforced(ctest_t *test) {
    ev_catalog foreign_cat;
    ev_module module;
    ev_instance shared;
    ev_system system;
    evdry_need_args nargs;
    init_emitted_foreign();
    foreign_cat = (ev_catalog){.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN, .entries = lim_foreign_entries,
                               .entry_count = EV_MAX_OUTLETS};
    module = (ev_module){.name = "lim.outmod", .handlers = lim_out_handlers, .handler_count = 13};
    shared = (ev_instance){.module = &module};
    system = (ev_system){.name = "kiosk", .foreign = &foreign_cat, .shared = &shared, .shared_count = 1};
    nargs = (evdry_need_args){.system = &system};
    CHECK_EQ_I64(test, evdry_need(&nargs, &lim_need, &lim_report), EVDRY_OK);
    CHECK_EQ_U64(test, lim_need.standin_outlets, EV_MAX_OUTLETS);
    CHECK_EQ_U64(test, lim_need.standin_inputs, 0);
    foreign_cat.entry_count = EV_MAX_OUTLETS + 1;
    lim_out_handlers[12].emit_count = 17;
    CHECK_EQ_I64(test, evdry_need(&nargs, &lim_need, &lim_report), EVDRY_LIMIT);
}

static void check_big_foreign_open(ctest_t *test, const ev_system *sys, uint32_t want_step, uint32_t want_inbox) {
    evdry_need_args nargs = {.system = sys};
    evdry_config cfg;
    CHECK_EQ_I64(test, evdry_need(&nargs, &lim_need, &lim_report), EVDRY_OK);
    cfg = (evdry_config){
        .system = sys,
        .twin = {.true_base = lim_true, .view_bytes = lim_need.state_bytes, .ops = &lim_twin_ops},
        .table_mem = lim_room.table,
        .table_bytes = lim_need.table_bytes,
        .true_tables = {.kinds = lim_room.true_kinds, .kind_cap = lim_need.kinds, .refs = lim_room.true_refs,
                        .ref_cap = lim_need.refs, .instances = lim_room.true_instances,
                        .instance_cap = lim_need.instances},
        .trial_tables = {.kinds = lim_room.trial_kinds, .kind_cap = lim_need.kinds, .refs = lim_room.trial_refs,
                         .ref_cap = lim_need.refs, .instances = lim_room.trial_instances,
                         .instance_cap = lim_need.instances},
        .scratch = lim_room.scratch,
        .scratch_bytes = sizeof lim_room.scratch,
        .check_states = true,
    };
    CHECK_EQ_I64(test, evdry_open(&lim_room.dry, &cfg, &lim_report), EVDRY_OK);
    CHECK_EQ_U64(test, lim_room.dry.peer.step_bytes, want_step);
    CHECK_EQ_U64(test, lim_room.dry.peer.inbox_bytes, want_inbox);
    evdry_close(&lim_room.dry);
}

static const ev_entry *const lim_desk_entries[] = {&lim_big_ask};
static const ev_catalog lim_desk_cat = {.name = "kiosk.desk", .scope = 1, .entries = lim_desk_entries,
                                        .entry_count = 1};
static const ev_kind_ref lim_desk_in[] = {{.kind = EVDRY_DEMO_DESK_ASK, .entry = &lim_big_ask}};

static const ev_entry *const lim_120_list[] = {&lim_big_out120};
static const ev_catalog lim_120_cat = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN, .entries = lim_120_list,
                                       .entry_count = 1};
static const ev_emit lim_120_emits[] = {{.kind = EVDRY_DEMO_FOREIGN_ADD, .most = 1, .entry = &lim_big_out120}};
static const ev_handler lim_120_handlers[] = {{.kind = EVDRY_DEMO_DESK_ASK, .least = 16, .entry = &lim_big_ask,
                                               .handle = lim_noop_handle, .emits = lim_120_emits, .emit_count = 1}};
static const ev_module lim_120_mod = {.name = "desk.e120", .handlers = lim_120_handlers, .handler_count = 1};
static const ev_instance lim_120_inst[] = {{.module = &lim_120_mod}};
static const ev_subsystem lim_120_sub[] = {{.name = "desk", .catalog = &lim_desk_cat, .instances = lim_120_inst,
                                            .instance_count = 1}};
static const ev_system lim_120_sys = {.name = "kiosk", .subsystems = lim_120_sub, .subsystem_count = 1,
                                      .foreign = &lim_120_cat, .inputs = lim_desk_in, .input_count = 1,
                                      .step_bytes = 1024, .inbox_bytes = 4096, .inbox_inputs = 32};

static const ev_entry *const lim_200_list[] = {&lim_big_out200};
static const ev_catalog lim_200_cat = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN, .entries = lim_200_list,
                                       .entry_count = 1};
static const ev_emit lim_200_emits[] = {{.kind = EVDRY_DEMO_FOREIGN_ADD, .most = 1, .entry = &lim_big_out200}};
static const ev_handler lim_200_handlers[] = {{.kind = EVDRY_DEMO_DESK_ASK, .least = 16, .entry = &lim_big_ask,
                                               .handle = lim_noop_handle, .emits = lim_200_emits, .emit_count = 1}};
static const ev_module lim_200_mod = {.name = "desk.e200", .handlers = lim_200_handlers, .handler_count = 1};
static const ev_instance lim_200_inst[] = {{.module = &lim_200_mod}};
static const ev_subsystem lim_200_sub[] = {{.name = "desk", .catalog = &lim_desk_cat, .instances = lim_200_inst,
                                            .instance_count = 1}};
static const ev_system lim_200_sys = {.name = "kiosk", .subsystems = lim_200_sub, .subsystem_count = 1,
                                      .foreign = &lim_200_cat, .inputs = lim_desk_in, .input_count = 1,
                                      .step_bytes = 1024, .inbox_bytes = 4096, .inbox_inputs = 32};

static const ev_entry *const lim_bidi_list[] = {&lim_big_bidi200};
static const ev_catalog lim_bidi_cat = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN, .entries = lim_bidi_list,
                                        .entry_count = 1};
static const ev_emit lim_bidi_emits[] = {{.kind = EVDRY_DEMO_FOREIGN_ADD, .most = 1, .entry = &lim_big_bidi200}};
static const ev_handler lim_bidi_handlers[] = {
    {.kind = EVDRY_DEMO_DESK_ASK, .least = 16, .entry = &lim_big_ask, .handle = lim_noop_handle,
     .emits = lim_bidi_emits, .emit_count = 1},
    {.kind = EVDRY_DEMO_FOREIGN_ADD, .least = 200, .entry = &lim_big_bidi200, .handle = lim_noop_handle},
};
static const ev_fold lim_bidi_folds[] = {{.kind = EVDRY_DEMO_FOREIGN_ADD, .least = 200, .entry = &lim_big_bidi200,
                                          .fold = lim_noop_fold}};
static const ev_selector lim_bidi_sel[] = {{.name = "desk.book", .offset = 0, .bytes = 8,
                                            .folds = lim_bidi_folds, .fold_count = 1}};
static const ev_module lim_bidi_mod = {.name = "desk.b200", .handlers = lim_bidi_handlers, .handler_count = 2,
                                       .selectors = lim_bidi_sel, .selector_count = 1, .state_bytes = 8};
static const ev_instance lim_bidi_inst[] = {{.module = &lim_bidi_mod, .state_bytes = 8}};
static const ev_subsystem lim_bidi_sub[] = {{.name = "desk", .catalog = &lim_desk_cat, .instances = lim_bidi_inst,
                                             .instance_count = 1}};
static const ev_system lim_bidi_sys = {.name = "kiosk", .subsystems = lim_bidi_sub, .subsystem_count = 1,
                                       .foreign = &lim_bidi_cat, .inputs = lim_desk_in, .input_count = 1,
                                       .step_bytes = 1024, .inbox_bytes = 4096, .inbox_inputs = 32};

static void t_large_foreign_outlets_open_ok(ctest_t *test) {
    uint32_t extra = EV_RECORD_RECEIVED_OVERHEAD - EV_RECORD_EVENT_OVERHEAD;
    uint32_t step120 = EV_RECORD_EVENT_OVERHEAD + 120u + extra + EV_STEP_REFUSAL_BYTES;
    uint32_t step200 = EV_RECORD_EVENT_OVERHEAD + 200u + extra + EV_STEP_REFUSAL_BYTES;
    uint32_t inbox200 = EV_RECORD_EVENT_OVERHEAD + 200u;
    check_big_foreign_open(test, &lim_120_sys, step120, 0);
    check_big_foreign_open(test, &lim_200_sys, step200, 0);
    check_big_foreign_open(test, &lim_bidi_sys, step200, inbox200);
}

CTEST_SUITE("evdry_limits",
            {"exact_need_succeeds_and_one_less_fails", t_exact_need_succeeds_and_one_less_fails},
            {"standin_input_limit_is_enforced", t_standin_input_limit_is_enforced},
            {"standin_consumed_input_limit_is_enforced", t_standin_consumed_input_limit_is_enforced},
            {"standin_outlet_limit_is_enforced", t_standin_outlet_limit_is_enforced},
            {"standin_library_limit_is_enforced", t_standin_library_limit_is_enforced},
            {"large_foreign_outlets_open_ok", t_large_foreign_outlets_open_ok},
            {"solo_index_one_exact_need", t_solo_index_one_exact_need},
            {"next_seq_at_max_is_refused", t_next_seq_at_max_is_refused},
            {"null_report_is_safe", t_null_report_is_safe})

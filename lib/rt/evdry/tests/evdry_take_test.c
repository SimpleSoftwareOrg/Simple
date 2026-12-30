#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evdry/evdry.h"
#include "lib/rt/evdry/tests/evdry_demo.h"
#include "lib/rt/evdry/tests/evdry_kit.h"

static evdry_kit_room take_room;
static evdry take_snapshot;
static evplan_instance take_trial_inst_before[EVDRY_KIT_INST_CAP];
static evdry_report take_report;
static rawfile_record take_record;
static rawfile_record take_first;
static rawfile_record take_second;
static rawfile_record take_third;
static unsigned char take_true_before[EVDRY_KIT_VIEW_BYTES];
static unsigned char take_rec_buf[256];

static bool make_ask_record(uint64_t seq, uint64_t request, int64_t amount, rawfile_record *record) {
    evdry_demo_ask ask = {.request = request, .amount = amount};
    evdry_kit_event spec = {.system = 1,
                            .head = {.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .seq = seq, .time_us = 100},
                            .payload = &ask};
    uint32_t len = evdry_kit_seal_event(take_rec_buf, sizeof take_rec_buf, &spec);
    return len > 0 && evdry_kit_parse(take_rec_buf, len, record);
}

static bool make_added_record(uint64_t seq, uint64_t request, int64_t total, rawfile_record *record) {
    evdry_demo_added added = {.request = request, .total = total};
    rawfile_origin origin = {.system = 2, .seq = 9, .offset = 64, .crc = 0x11223344u};
    evdry_kit_event spec = {.system = 1, .origin = &origin,
                            .head = {.len = sizeof added, .kind = EVDRY_DEMO_FOREIGN_ADDED, .seq = seq,
                                     .time_us = 150},
                            .payload = &added};
    uint32_t len = evdry_kit_seal_event(take_rec_buf, sizeof take_rec_buf, &spec);
    return len > 0 && evdry_kit_parse(take_rec_buf, len, record);
}

static bool parse_third_record(uint32_t total_bytes) {
    uint32_t pos;
    if (!rawfile_parse(take_room.area, total_bytes, 0, &take_first)) return false;
    pos = take_first.size;
    if (!rawfile_parse(take_room.area + pos, total_bytes - pos, pos, &take_second)) return false;
    pos += take_second.size;
    if (!rawfile_parse(take_room.area + pos, total_bytes - pos, pos, &take_third)) return false;
    return take_third.payload != NULL;
}

static void t_a_step_of_an_open_group_counts_at_once(ctest_t *test) {
    evdry_kit_opts opts = {.system = &evdry_demo_kiosk, .system_index = 0, .check_states = true};
    evdry_demo_ask ask = {.request = 2, .amount = 10};
    evstep_input input = {.system = 0, .stored = false,
                          .head = {.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .seq = 2, .time_us = 101},
                          .payload = (const unsigned char *)&ask};
    evstep_area area = {.bytes = take_room.area, .used = 0, .cap = sizeof take_room.area};
    evstep_result result;
    evdry_demo_add emitted;
    CHECK_EQ_I64(test, evdry_kit_open_copy(&take_room, &opts, &take_report), EVDRY_OK);
    CHECK(test, make_ask_record(1, 5, 100, &take_record));
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_OK);
    CHECK_EQ_U64(test, evdry_next_seq(&take_room.dry), 2);
    memset(take_room.area, 0, sizeof take_room.area);
    CHECK_EQ_I64(test, evdry_try(&take_room.dry, &input, &area, &result), EVDRY_OK);
    CHECK_EQ_U64(test, result.records, 3);
    if (!parse_third_record(result.bytes)) {
        CHECK(test, false);
        evdry_kit_close(&take_room);
        return;
    }
    CHECK_EQ_U64(test, take_third.head.kind, EVDRY_DEMO_FOREIGN_ADD);
    memcpy(&emitted, take_third.payload, sizeof emitted);
    CHECK_EQ_I64(test, emitted.amount, 15);
    evdry_kit_close(&take_room);
}

static void check_refused_seq(ctest_t *test, uint64_t bad_seq) {
    uint64_t seq_before = evdry_next_seq(&take_room.dry);
    memcpy(take_true_before, evdry_kit_true(&take_room), sizeof take_true_before);
    CHECK(test, make_ask_record(bad_seq, 1, 10, &take_record));
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_SEQUENCE);
    CHECK_EQ_U64(test, evdry_next_seq(&take_room.dry), seq_before);
    CHECK(test, memcmp(take_true_before, evdry_kit_true(&take_room), sizeof take_true_before) == 0);
}

static void t_a_gap_in_the_numbers_is_refused(ctest_t *test) {
    evdry_kit_opts opts = {.system = &evdry_demo_kiosk, .system_index = 0, .check_states = true};
    CHECK_EQ_I64(test, evdry_kit_open_copy(&take_room, &opts, &take_report), EVDRY_OK);
    check_refused_seq(test, 0);
    check_refused_seq(test, 2);
    check_refused_seq(test, UINT64_MAX);
    CHECK(test, make_ask_record(1, 3, 20, &take_record));
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_OK);
    CHECK_EQ_U64(test, evdry_next_seq(&take_room.dry), 2);
    check_refused_seq(test, 1);
    check_refused_seq(test, 0);
    check_refused_seq(test, 3);
    check_refused_seq(test, UINT64_MAX);
    CHECK(test, make_added_record(2, 3, 30, &take_record));
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_OK);
    CHECK_EQ_U64(test, evdry_next_seq(&take_room.dry), 3);
    check_refused_seq(test, 1);
    check_refused_seq(test, 2);
    check_refused_seq(test, 4);
    check_refused_seq(test, UINT64_MAX);
    evdry_kit_close(&take_room);
}

static void t_a_refused_take_leaves_state_and_seq_unchanged(ctest_t *test) {
    evdry_kit_opts opts = {.system = &evdry_demo_kiosk, .system_index = 0, .check_states = true};
    CHECK_EQ_I64(test, evdry_kit_open_copy(&take_room, &opts, &take_report), EVDRY_OK);
    CHECK(test, make_ask_record(1, 4, 10, &take_record));
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_OK);
    memcpy(take_true_before, evdry_kit_true(&take_room), sizeof take_true_before);
    CHECK(test, make_ask_record(2, 4, 10, &take_record));
    take_record.system = 2;
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_SYSTEM);
    take_record.system = 1;
    take_record.type = RAWFILE_COMMIT;
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_RECORD_TYPE);
    take_record.type = RAWFILE_EVENT;
    take_record.head.kind = EV_SCOPE_KINDS + 99;
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_UNKNOWN_KIND);
    take_record.head.kind = EVDRY_DEMO_DESK_ASK;
    take_record.head.len = 1;
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_INVALID);
    CHECK(test, make_added_record(2, 4, 10, &take_record));
    take_record.origin.system = 0;
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_ARG);
    take_record.origin.system = 1;
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_ARG);
    CHECK_EQ_U64(test, evdry_next_seq(&take_room.dry), 2);
    CHECK(test, memcmp(take_true_before, evdry_kit_true(&take_room), sizeof take_true_before) == 0);
    evdry_kit_close(&take_room);
}

static void t_after_clear_it_equals_a_fresh_one(ctest_t *test) {
    evdry_kit_opts opts = {.system = &evdry_demo_kiosk, .system_index = 0, .check_states = true};
    evdry_demo_ask ask = {.request = 2, .amount = 5};
    evstep_input input = {.system = 0, .stored = false,
                          .head = {.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .seq = 1, .time_us = 50},
                          .payload = (const unsigned char *)&ask};
    evstep_area area = {.bytes = take_room.area, .used = 0, .cap = sizeof take_room.area};
    evstep_result result;
    unsigned char *true_view;
    CHECK_EQ_I64(test, evdry_kit_open_copy(&take_room, &opts, &take_report), EVDRY_OK);
    true_view = evdry_kit_true(&take_room);
    memcpy(&take_snapshot, &take_room.dry, sizeof take_snapshot);
    memcpy(take_trial_inst_before, take_room.trial_instances, sizeof take_trial_inst_before);
    memcpy(take_true_before, true_view, sizeof take_true_before);
    CHECK(test, make_ask_record(1, 7, 100, &take_record));
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_OK);
    CHECK(test, make_added_record(2, 7, 88, &take_record));
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_OK);
    true_view[EVDRY_KIT_VIEW_BYTES - 1] = 0x5Au;
    memset(take_room.area, 0, sizeof take_room.area);
    CHECK_EQ_I64(test, evdry_try(&take_room.dry, &input, &area, &result), EVDRY_OK);
    CHECK(test, memcmp(take_trial_inst_before, take_room.trial_instances, sizeof take_trial_inst_before) != 0);
    CHECK_EQ_I64(test, evdry_clear(&take_room.dry), EVDRY_OK);
    CHECK(test, memcmp(take_true_before, true_view, sizeof take_true_before) == 0);
    CHECK(test, memcmp(&take_snapshot, &take_room.dry, sizeof take_snapshot) == 0);
    CHECK(test, memcmp(take_trial_inst_before, take_room.trial_instances, sizeof take_trial_inst_before) == 0);
    CHECK(test, take_room.dry.trial_base == NULL);
    CHECK_EQ_U64(test, evdry_next_seq(&take_room.dry), 1);
    evdry_kit_close(&take_room);
}

typedef struct head_seen_state {
    uint64_t cause;
    uint16_t reserved;
    uint16_t pad;
    uint32_t count;
} head_seen_state;

static void fold_seen_head(void *state, const ev_head *head, const unsigned char *payload) {
    head_seen_state *seen = state;
    (void)payload;
    seen->cause = head->cause;
    seen->reserved = head->reserved;
    seen->count += 1u;
}

static void handle_head_noop(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static const ev_entry *const HEAD_DESK_ENTRIES[] = {&evdry_demo_ask_entry};
static const ev_catalog HEAD_DESK_CATALOG = {.name = "kiosk.desk", .scope = 1, .entries = HEAD_DESK_ENTRIES,
                                             .entry_count = 1};
static const ev_entry *const HEAD_FOREIGN_ENTRIES[] = {&evdry_demo_added_entry};
static const ev_catalog HEAD_FOREIGN_CATALOG = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN,
                                                .entries = HEAD_FOREIGN_ENTRIES, .entry_count = 1};
static const ev_handler HEAD_HANDLERS[] = {
    {.kind = EVDRY_DEMO_DESK_ASK, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .handle = handle_head_noop},
    {.kind = EVDRY_DEMO_FOREIGN_ADD, .least = sizeof(evdry_demo_added), .entry = &evdry_demo_added_entry,
     .handle = handle_head_noop},
};
static const ev_fold HEAD_FOLDS[] = {
    {.kind = EVDRY_DEMO_DESK_ASK, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .fold = fold_seen_head},
    {.kind = EVDRY_DEMO_FOREIGN_ADD, .least = sizeof(evdry_demo_added), .entry = &evdry_demo_added_entry,
     .fold = fold_seen_head},
};
static const ev_selector HEAD_SELECTORS[] = {
    {.name = "desk.seen", .offset = 0, .bytes = sizeof(head_seen_state), .folds = HEAD_FOLDS, .fold_count = 2},
};
static const ev_module HEAD_MODULE = {.name = "desk.watch", .handlers = HEAD_HANDLERS, .handler_count = 2,
                                      .selectors = HEAD_SELECTORS, .selector_count = 1,
                                      .state_bytes = sizeof(head_seen_state)};
static const ev_instance HEAD_INSTANCES[] = {{.module = &HEAD_MODULE, .state_bytes = sizeof(head_seen_state)}};
static const ev_subsystem HEAD_SUBS[] = {{.name = "desk", .catalog = &HEAD_DESK_CATALOG,
                                          .instances = HEAD_INSTANCES, .instance_count = 1}};
static const ev_kind_ref HEAD_INPUTS[] = {{.kind = EVDRY_DEMO_DESK_ASK, .entry = &evdry_demo_ask_entry}};
static const ev_system HEAD_SYSTEM = {.name = "kiosk", .subsystems = HEAD_SUBS, .subsystem_count = 1,
                                      .foreign = &HEAD_FOREIGN_CATALOG, .inputs = HEAD_INPUTS, .input_count = 1,
                                      .step_bytes = 1024, .inbox_bytes = 4096, .inbox_inputs = 32};

static bool read_head_seen(ctest_t *test, head_seen_state *seen) {
    uint32_t state_bytes = 0;
    const void *state_ptr = evdry_state(&take_room.dry, 0, &state_bytes);
    CHECK(test, state_ptr != NULL);
    CHECK_EQ_U64(test, state_bytes, sizeof *seen);
    if (state_ptr == NULL || state_bytes != sizeof *seen) return false;
    memcpy(seen, state_ptr, sizeof *seen);
    return true;
}

static bool stamp_and_parse(uint32_t size, uint32_t head_at, uint16_t reserved, rawfile_record *record) {
    if (size == 0) return false;
    memcpy(take_rec_buf + head_at + 6, &reserved, sizeof reserved);
    if (!rawfile_seal(take_rec_buf, size)) return false;
    return evdry_kit_parse(take_rec_buf, size, record);
}

static bool make_head_event(uint64_t seq, uint16_t reserved, uint64_t cause, rawfile_record *record) {
    evdry_demo_ask ask = {.request = 1, .amount = 2};
    evdry_kit_event spec = {.system = 1,
                            .head = {.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .reserved = 0,
                                     .seq = seq, .cause = cause, .time_us = 100},
                            .payload = &ask};
    uint32_t len = evdry_kit_seal_event(take_rec_buf, sizeof take_rec_buf, &spec);
    return stamp_and_parse(len, RAWFILE_EVENT_HEAD_AT, reserved, record);
}

static bool make_head_received(const ev_head *head, uint64_t origin_seq, rawfile_record *record) {
    evdry_demo_added added = {.request = 1, .total = 2};
    rawfile_origin origin = {.system = 2, .seq = origin_seq, .offset = 64, .crc = 0x11223344u};
    ev_head clean = *head;
    evdry_kit_event spec;
    uint32_t len;
    clean.reserved = 0;
    spec = (evdry_kit_event){.system = 1, .origin = &origin, .head = clean, .payload = &added};
    len = evdry_kit_seal_event(take_rec_buf, sizeof take_rec_buf, &spec);
    return stamp_and_parse(len, RAWFILE_RECEIVED_HEAD_AT, head->reserved, record);
}

static void t_take_uses_evstep_head_of(ctest_t *test) {
    evdry_kit_opts opts = {.system = &HEAD_SYSTEM, .system_index = 0, .check_states = true};
    ev_head rx_head = {.len = sizeof(evdry_demo_added), .kind = EVDRY_DEMO_FOREIGN_ADD, .reserved = 0x1234u,
                       .seq = 2, .cause = 123, .time_us = 150};
    head_seen_state seen = {0};
    CHECK_EQ_I64(test, evdry_kit_open_copy(&take_room, &opts, &take_report), EVDRY_OK);
    CHECK(test, make_head_event(1, 0xA55Au, 42, &take_record));
    CHECK_EQ_U64(test, take_record.head.reserved, 0xA55Au);
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_OK);
    if (read_head_seen(test, &seen)) {
        CHECK_EQ_U64(test, seen.count, 1);
        CHECK_EQ_U64(test, seen.reserved, 0);
        CHECK_EQ_U64(test, seen.cause, 42);
    }
    CHECK(test, make_head_received(&rx_head, 99, &take_record));
    CHECK_EQ_U64(test, take_record.head.reserved, 0x1234u);
    CHECK_EQ_U64(test, take_record.head.cause, 123);
    CHECK_EQ_U64(test, take_record.origin.seq, 99);
    CHECK_EQ_I64(test, evdry_take(&take_room.dry, &take_record), EVDRY_OK);
    if (read_head_seen(test, &seen)) {
        CHECK_EQ_U64(test, seen.count, 2);
        CHECK_EQ_U64(test, seen.reserved, 0);
        CHECK_EQ_U64(test, seen.cause, 99);
    }
    evdry_kit_close(&take_room);
}

CTEST_SUITE("evdry_take",
            {"a_step_of_an_open_group_counts_at_once", t_a_step_of_an_open_group_counts_at_once},
            {"a_gap_in_the_numbers_is_refused", t_a_gap_in_the_numbers_is_refused},
            {"a_refused_take_leaves_state_and_seq_unchanged", t_a_refused_take_leaves_state_and_seq_unchanged},
            {"after_clear_it_equals_a_fresh_one", t_after_clear_it_equals_a_fresh_one},
            {"take_uses_evstep_head_of", t_take_uses_evstep_head_of})

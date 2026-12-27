#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evdry/evdry.h"
#include "lib/rt/evdry/tests/evdry_demo.h"
#include "lib/rt/evdry/tests/evdry_kit.h"

enum { REPLAY_MAX_STEPS = 8, REPLAY_LOG_CAP = 4096 };

typedef struct replay_step {
    uint32_t offset;
    uint32_t bytes;
    uint32_t records;
} replay_step;

typedef struct replay_log {
    _Alignas(8) unsigned char bytes[REPLAY_LOG_CAP];
    uint32_t used;
    replay_step steps[REPLAY_MAX_STEPS];
    uint32_t count;
} replay_log;

static evdry_kit_room rec_room;
static evdry_kit_room test_room;
static evdry_report replay_report;
static rawfile_record replay_record;
static rawfile_record replay_first;
static replay_log log_data;

static bool record_step(replay_log *log, const evstep_input *input) {
    evstep_area area = {.bytes = log->bytes, .used = log->used, .cap = sizeof log->bytes};
    evstep_result result;
    uint32_t cursor;
    if (log->count >= REPLAY_MAX_STEPS) return false;
    if (evdry_try(&rec_room.dry, input, &area, &result) != EVDRY_OK) return false;
    cursor = result.start;
    while (cursor < result.start + result.bytes) {
        if (!rawfile_parse(log->bytes + cursor, result.start + result.bytes - cursor, cursor, &replay_record)) {
            return false;
        }
        if (evdry_take(&rec_room.dry, &replay_record) != EVDRY_OK) return false;
        cursor += replay_record.size;
    }
    log->steps[log->count++] = (replay_step){.offset = result.start, .bytes = result.bytes, .records = result.records};
    log->used = result.start + result.bytes;
    return true;
}

static bool append_ask(replay_log *log, uint64_t request, int64_t amount) {
    evdry_demo_ask ask = {.request = request, .amount = amount};
    evstep_input input = {.system = 0, .stored = true,
                          .head = {.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .seq = evdry_next_seq(&rec_room.dry),
                                   .time_us = 10},
                          .payload = (const unsigned char *)&ask};
    return record_step(log, &input);
}

static bool append_added(replay_log *log, uint64_t request, int64_t total, const rawfile_origin *origin) {
    evdry_demo_added added = {.request = request, .total = total};
    evstep_input input = {.system = 0, .stored = true, .origin = origin,
                          .head = {.len = sizeof added, .kind = EVDRY_DEMO_FOREIGN_ADDED,
                                   .seq = evdry_next_seq(&rec_room.dry), .time_us = 10},
                          .payload = (const unsigned char *)&added};
    return record_step(log, &input);
}

static bool build_demo_log(ctest_t *test, replay_log *log) {
    evdry_kit_opts opts = {.system = &evdry_demo_kiosk, .system_index = 0, .check_states = true};
    rawfile_origin origin_first = {.system = 2, .seq = 7, .offset = 128, .crc = 0x55667788u};
    rawfile_origin origin_last = {.system = 2, .seq = 9, .offset = 192, .crc = 0x99AABBCCu};
    memset(log, 0, sizeof *log);
    CHECK_EQ_I64(test, evdry_kit_open_copy(&rec_room, &opts, &replay_report), EVDRY_OK);
    if (!append_ask(log, 1, 10)) return false;
    if (!append_added(log, 1, 55, &origin_first)) return false;
    if (!append_ask(log, 2, 20)) return false;
    if (!append_ask(log, 3, 30)) return false;
    if (!append_added(log, 3, 100, &origin_last)) return false;
    evdry_kit_close(&rec_room);
    return true;
}

static bool try_and_take_step(ctest_t *test, const unsigned char *stored, uint32_t step_bytes) {
    evstep_input input;
    evstep_area area = {.bytes = test_room.area, .used = 0, .cap = sizeof test_room.area};
    evstep_result result;
    uint32_t cursor = 0;
    bool differed;
    CHECK(test, rawfile_parse(stored, step_bytes, 0, &replay_first));
    input = (evstep_input){.system = 0, .stored = true,
                           .origin = replay_first.type == RAWFILE_RECEIVED ? &replay_first.origin : NULL,
                           .head = {.len = replay_first.head.len, .kind = replay_first.head.kind,
                                    .seq = replay_first.head.seq, .time_us = replay_first.head.time_us},
                           .payload = replay_first.payload};
    memset(test_room.area, 0, sizeof test_room.area);
    CHECK_EQ_I64(test, evdry_try(&test_room.dry, &input, &area, &result), EVDRY_OK);
    differed = result.bytes != step_bytes || memcmp(test_room.area, stored, step_bytes) != 0;
    while (cursor < step_bytes) {
        CHECK(test, rawfile_parse(stored + cursor, step_bytes - cursor, cursor, &replay_record));
        CHECK_EQ_I64(test, evdry_take(&test_room.dry, &replay_record), EVDRY_OK);
        cursor += replay_record.size;
    }
    return differed;
}

static uint32_t run_replay_count_diffs(ctest_t *test, const ev_system *system, const replay_log *log) {
    evdry_kit_opts opts = {.system = system, .system_index = 0, .check_states = true};
    uint32_t diffs = 0;
    CHECK_EQ_I64(test, evdry_kit_open_copy(&test_room, &opts, &replay_report), EVDRY_OK);
    for (uint32_t step = 0; step < log->count; step++) {
        if (try_and_take_step(test, log->bytes + log->steps[step].offset, log->steps[step].bytes)) diffs++;
    }
    return diffs;
}

static void t_the_stored_code_tries_what_is_stored(ctest_t *test) {
    CHECK(test, build_demo_log(test, &log_data));
    CHECK_EQ_U64(test, log_data.count, 5);
    CHECK_EQ_U64(test, run_replay_count_diffs(test, &evdry_demo_kiosk, &log_data), 0);
    evdry_kit_close(&test_room);
}

static void t_an_early_difference_does_not_spread(ctest_t *test) {
    CHECK(test, build_demo_log(test, &log_data));
    CHECK_EQ_U64(test, log_data.count, 5);
    CHECK_EQ_U64(test, run_replay_count_diffs(test, &evdry_wrong_kiosk, &log_data), 1);
    evdry_kit_close(&test_room);
}

static void t_a_state_with_another_layout_is_folded_from_the_file(ctest_t *test) {
    evdry_demo_v2_state v2_state;
    uint16_t selector;
    uint32_t bytes = 0;
    const void *state_ptr;
    CHECK(test, build_demo_log(test, &log_data));
    CHECK_EQ_U64(test, run_replay_count_diffs(test, &evdry_v2_kiosk, &log_data), 0);
    selector = evplan_selector_named(evdry_plan(&test_room.dry), 0, "desk.book");
    CHECK(test, selector != EVPLAN_NONE);
    state_ptr = evdry_state(&test_room.dry, selector, &bytes);
    CHECK(test, state_ptr != NULL);
    CHECK_EQ_U64(test, bytes, EVDRY_DEMO_V2_STATE_BYTES);
    if (state_ptr == NULL || bytes != EVDRY_DEMO_V2_STATE_BYTES) {
        evdry_kit_close(&test_room);
        return;
    }
    memcpy(&v2_state, state_ptr, sizeof v2_state);
    CHECK_EQ_U64(test, v2_state.requests, 6);
    CHECK_EQ_I64(test, v2_state.total, 161);
    CHECK_EQ_U64(test, v2_state.ask_count, 3);
    evdry_kit_close(&test_room);
}

CTEST_SUITE("evdry_replay",
            {"the_stored_code_tries_what_is_stored", t_the_stored_code_tries_what_is_stored},
            {"an_early_difference_does_not_spread", t_an_early_difference_does_not_spread},
            {"a_state_with_another_layout_is_folded_from_the_file",
             t_a_state_with_another_layout_is_folded_from_the_file})

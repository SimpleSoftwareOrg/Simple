#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtake/tests/evtake_kit.h"

enum {
    RECORD_BYTES = 64,
    FIRST_LINE_SEQ = EVTAKE_KIT_SEQ + 1,
    CASCADE_RECORDS = 10,
    FIRST_REPLY = 4
};

static evtake_kit kit;
static evtake_snapshot before;
static evtake_snapshot after_run;
static _Alignas(8) unsigned char sample[EVTAKE_KIT_AREA_BYTES];

static uint32_t setup_cascade(void) {
    evtake_desk_batch batch = {.key = 7, .lines = EVTAKE_BATCH_LINES, .replies = EVTAKE_LINE_REPLIES};
    uint32_t len;
    if (!evtake_kit_open(&kit, &evtake_app)) return 0;
    evtake_kit_batch(&kit, &batch);
    if (evtake_kit_run(&kit) != EVSTEP_DONE) return 0;
    len = kit.step_result.bytes;
    memcpy(sample, kit.area.bytes, len);
    evtake_kit_save(&kit, &after_run);
    evplan_clear_states(&kit.plan, EVTAKE_FRONT);
    evtake_kit_reset_area(&kit);
    evtake_kit_save(&kit, &before);
    return len;
}

static bool cause_is(uint32_t index, uint64_t cause) {
    rawfile_record record;
    uint32_t offset = index * RECORD_BYTES;
    if (!rawfile_parse(sample + offset, RECORD_BYTES, offset, &record)) return false;
    return record.head.kind == EVTAKE_DESK_REPLY && record.head.cause == cause;
}

static void t_a_taken_cascade_equals_a_run_cascade(ctest_t *test) {
    uint32_t len = setup_cascade();
    CHECK(test, len == CASCADE_RECORDS * RECORD_BYTES);
    CHECK(test, cause_is(4, FIRST_LINE_SEQ) && cause_is(6, FIRST_LINE_SEQ));
    CHECK(test, cause_is(7, FIRST_LINE_SEQ + 1) && cause_is(8, FIRST_LINE_SEQ + 2));
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_OK);
    CHECK(test, kit.report.records == CASCADE_RECORDS);
    CHECK(test, evtake_kit_same(&kit, &after_run));
    CHECK(test, evtake_kit_guards_hold(&kit));
}

static void t_one_parent_over_its_own_limit_is_refused(ctest_t *test) {
    uint32_t len = setup_cascade();
    uint32_t offset = 7u * RECORD_BYTES;
    CHECK(test, len == CASCADE_RECORDS * RECORD_BYTES);
    evtake_kit_store64(sample + offset + RAWFILE_EVENT_HEAD_AT + 16, FIRST_LINE_SEQ);
    CHECK(test, rawfile_seal(sample + offset, RECORD_BYTES));
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_TOO_MANY);
    CHECK(test, kit.report.record == 7u && kit.report.kind == EVTAKE_DESK_REPLY);
    CHECK(test, evtake_kit_same(&kit, &before));
    CHECK(test, evtake_kit_guards_hold(&kit));
}

static void t_a_kind_its_parent_does_not_declare_is_refused(ctest_t *test) {
    evtake_count_add add = {.key = 7, .amount = 1, .mode = 0, .serial = 0};
    evtake_kit_buf buf = {.bytes = sample, .offset = RECORD_BYTES, .cap = sizeof sample};
    ev_head head = {.len = sizeof add, .kind = EVTAKE_FRONT_ADD, .reserved = 0, .seq = EVTAKE_KIT_SEQ + 1u,
                    .cause = EVTAKE_KIT_SEQ, .time_us = evtake_kit_time};
    CHECK(test, setup_cascade() > 0);
    CHECK(test, evtake_kit_append_event(&buf, EVTAKE_FRONT + 1u, &head, &add) > 0);
    CHECK(test, evtake_kit_take(&kit, sample, buf.offset, &kit.report) == EVTAKE_TOO_MANY);
    CHECK(test, kit.report.record == 1u && kit.report.kind == EVTAKE_FRONT_ADD);
    CHECK(test, evtake_kit_same(&kit, &before));
    CHECK(test, evtake_kit_guards_hold(&kit));
}

static bool put_total(uint32_t index, int64_t total) {
    unsigned char *record = sample + (index * RECORD_BYTES);
    evtake_kit_store64(record + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + 8, (uint64_t)total);
    return rawfile_seal(record, RECORD_BYTES);
}

static bool taken_totals_are(int64_t first, int64_t second, int64_t sum) {
    uint32_t len = setup_cascade();
    bool sealed = put_total(FIRST_REPLY, first) && put_total(FIRST_REPLY + 1u, second);
    for (uint32_t index = FIRST_REPLY + 2u; index < CASCADE_RECORDS; index++) sealed = sealed && put_total(index, 0);
    if (!sealed || evtake_kit_take(&kit, sample, len, &kit.report) != EVTAKE_OK) return false;
    return evtake_book_state()->totals == sum && memcmp(kit.area.bytes, sample, len) == 0;
}

static void t_totals_at_both_ends_are_taken_and_go_around(ctest_t *test) {
    CHECK(test, taken_totals_are(-4683743612465315650, -4683743612465315840, 9079256848778920126));
    CHECK(test, taken_totals_are(INT64_MIN, 0, INT64_MIN));
    CHECK(test, taken_totals_are(INT64_MIN, -1, INT64_MAX));
    CHECK(test, taken_totals_are(INT64_MAX, 1, INT64_MIN));
}

static bool taken_like_run(void) {
    uint32_t len;
    evtake_kit_save(&kit, &before);
    if (evtake_kit_run(&kit) != EVSTEP_DONE) return false;
    len = kit.step_result.bytes;
    memcpy(sample, kit.area.bytes, len);
    evtake_kit_save(&kit, &after_run);
    evtake_kit_restore(&kit, &before);
    return evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_OK && evtake_kit_same(&kit, &after_run);
}

static void t_full_books_go_around_in_a_run_and_a_taken_step(ctest_t *test) {
    evtake_desk_ask ask = {.key = 7, .amount = 1, .mode = EVTAKE_ASK_FORWARD, .note_bytes = 0};
    evtake_count_add add = {.key = 7, .amount = 1, .mode = 0, .serial = 0};
    CHECK(test, evtake_kit_open(&kit, &evtake_app));
    evtake_book_state()->amount = INT64_MAX;
    evtake_kit_ask(&kit, &ask, NULL);
    CHECK(test, taken_like_run());
    CHECK(test, evtake_book_state()->amount == INT64_MIN);
    evtake_kit_reset_area(&kit);
    evtake_totals_state()->sums[7] = INT64_MAX;
    evtake_kit_add(&kit, &add, 5);
    CHECK(test, taken_like_run());
    CHECK(test, evtake_totals_state()->sums[7] == INT64_MIN);
}

CTEST_SUITE("evtake_cascade",
            {"a_taken_cascade_equals_a_run_cascade", t_a_taken_cascade_equals_a_run_cascade},
            {"one_parent_over_its_own_limit_is_refused", t_one_parent_over_its_own_limit_is_refused},
            {"a_kind_its_parent_does_not_declare_is_refused", t_a_kind_its_parent_does_not_declare_is_refused},
            {"totals_at_both_ends_are_taken_and_go_around", t_totals_at_both_ends_are_taken_and_go_around},
            {"full_books_go_around_in_a_run_and_a_taken_step", t_full_books_go_around_in_a_run_and_a_taken_step})

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"

enum { UNKNOWN_KIND = 0x0C03, LEVEL_90 = 2 };

static bool stored(uint16_t kind, uint32_t number) {
    bench_raise spec = alerts_bench_spec(kind, number);
    return alerts_bench_fold_opened(&spec, alerts_bench_now_us()) == EVTEST_OK;
}

static bool three_stored(void) {
    return alerts_bench_open() && stored(NOTIFY_KIND_CARD_GAP, 5) && stored(UNKNOWN_KIND, 6) &&
           stored(NOTIFY_KIND_INVOICE_UNPAID, 7);
}

static void t_a_stored_notice_of_an_unknown_kind_keeps_its_number(ctest_t *test) {
    CHECK(test, three_stored());
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), 3);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), 3);
    CHECK_EQ_U64(test, alerts_bench_list()->n_ignored, 0);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 2)->kind, UNKNOWN_KIND);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 3)->kind, NOTIFY_KIND_INVOICE_UNPAID);
}

static void t_a_done_after_it_marks_the_notice_it_names(ctest_t *test) {
    bench_mark third = {.notification = 3, .person = BENCH_PERSON};
    CHECK(test, three_stored());
    CHECK_EQ_I64(test, alerts_bench_fold_done(&third, alerts_bench_later_us()), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 1)->state, ALERTS_STATE_OPEN);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 2)->state, ALERTS_STATE_OPEN);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 3)->state, ALERTS_STATE_DONE);
}

static void t_it_can_be_marked_done_with_a_note(ctest_t *test) {
    bench_mark mark = {.notification = 2, .person = BENCH_PERSON, .note = "seen"};
    CHECK(test, three_stored());
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 2)->state, ALERTS_STATE_DONE);
    CHECK_EQ_U64(test, alerts_note(alerts_bench_list(), 2).len, 4);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), 2);
}

static void t_the_same_unknown_pair_is_listed_once(ctest_t *test) {
    CHECK(test, three_stored());
    CHECK(test, stored(UNKNOWN_KIND, 6));
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), 3);
    CHECK_EQ_U64(test, alerts_bench_list()->n_ignored, 1);
}

static void t_a_stored_level_this_build_does_not_raise_keeps_its_number(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_TABLE_FILLING, LEVEL_90);
    CHECK(test, alerts_bench_open());
    CHECK_EQ_I64(test, alerts_bench_raise(&spec, false), EVTEST_OK);
    CHECK(test, alerts_bench_rejected(0, &spec, NOTIFY_REJECT_BAD_FIELD));
    CHECK(test, stored(NOTIFY_KIND_TABLE_FILLING, LEVEL_90));
    CHECK(test, stored(NOTIFY_KIND_CARD_GAP, 5));
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 2)->kind, NOTIFY_KIND_CARD_GAP);
    CHECK_EQ_U64(test, alerts_bench_list()->n_ignored, 0);
}

CTEST_SUITE("alerts_newer",
            {"a_stored_notice_of_an_unknown_kind_keeps_its_number", t_a_stored_notice_of_an_unknown_kind_keeps_its_number},
            {"a_done_after_it_marks_the_notice_it_names", t_a_done_after_it_marks_the_notice_it_names},
            {"it_can_be_marked_done_with_a_note", t_it_can_be_marked_done_with_a_note},
            {"the_same_unknown_pair_is_listed_once", t_the_same_unknown_pair_is_listed_once},
            {"a_stored_level_this_build_does_not_raise_keeps_its_number",
             t_a_stored_level_this_build_does_not_raise_keeps_its_number})

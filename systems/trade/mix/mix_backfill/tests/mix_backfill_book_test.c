#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_backfill/tests/mix_backfill_bench.h"

static void t_the_book_layout_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mix_backfill_book), 24);
    CHECK_EQ_U64(test, offsetof(mix_backfill_book, asked_us), 0);
    CHECK_EQ_U64(test, offsetof(mix_backfill_book, from_night), 8);
    CHECK_EQ_U64(test, offsetof(mix_backfill_book, to_night), 12);
    CHECK_EQ_U64(test, offsetof(mix_backfill_book, requests), 16);
    CHECK_EQ_U64(test, offsetof(mix_backfill_book, reserved), 20);
    CHECK_EQ_U64(test, sizeof(mix_backfill_scratch), 17664);
}

static void t_each_request_is_folded_and_counted(ctest_t *test) {
    const mix_backfill_book *book = NULL;
    int64_t asked = backfill_noon_us("2026-12-14") + 7000000;
    CHECK(test, backfill_reset());
    (void)backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_PERSON, "{\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-10\"}", asked);
    book = backfill_book_after();
    CHECK(test, book != NULL);
    if (book == NULL) return;
    CHECK_EQ_I64(test, book->from_night, 20788);
    CHECK_EQ_I64(test, book->to_night, 20797);
    CHECK_EQ_U64(test, book->requests, 1);
    CHECK_EQ_I64(test, book->asked_us, asked);
    (void)backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_PERSON, "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-02\"}", asked + 5);
    book = backfill_book_after();
    CHECK(test, book != NULL);
    if (book == NULL) return;
    CHECK_EQ_I64(test, book->from_night, 20758);
    CHECK_EQ_I64(test, book->to_night, 20759);
    CHECK_EQ_U64(test, book->requests, 2);
    CHECK_EQ_I64(test, book->asked_us, asked + 5);
}

static void t_a_refusal_folds_nothing(ctest_t *test) {
    const mix_backfill_book *book = NULL;
    CHECK(test, backfill_reset());
    (void)backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_READER, "{\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-10\"}",
                       backfill_noon_us("2026-12-14"));
    book = backfill_book_after();
    CHECK(test, book != NULL);
    if (book == NULL) return;
    CHECK_EQ_U64(test, book->requests, 0);
    CHECK_EQ_I64(test, book->from_night, 0);
}

static void t_a_stored_window_out_of_bounds_is_left_out(ctest_t *test) {
    static const int32_t windows[][2] = {{INT32_MIN, INT32_MAX}, {10956, 10957}, {47481, 47482}, {20800, 20799},
                                         {20700, 20792}, {INT32_MAX, INT32_MIN}};
    const mix_backfill_book *book = NULL;
    CHECK(test, backfill_reset());
    for (uint32_t index = 0; index < sizeof windows / sizeof windows[0]; index++) {
        CHECK(test, backfill_fold_wanted(windows[index][0], windows[index][1], INT64_MAX));
    }
    CHECK(test, backfill_fold_wanted(20701, 20792, INT64_MIN));
    CHECK(test, backfill_fold_wanted(10957, 10957, 0));
    CHECK(test, backfill_fold_wanted(47481, 47481, 0));
    book = backfill_book();
    CHECK(test, book != NULL);
    if (book == NULL) return;
    CHECK_EQ_U64(test, book->requests, 3);
    CHECK_EQ_I64(test, book->from_night, 47481);
    CHECK_EQ_I64(test, book->asked_us, 0);
}

static void t_nights_in_counts_a_window_or_gives_zero(ctest_t *test) {
    CHECK_EQ_I64(test, mix_backfill_nights_in(20710, 20800), 91);
    CHECK_EQ_I64(test, mix_backfill_nights_in(20709, 20800), 92);
    CHECK_EQ_I64(test, mix_backfill_nights_in(20708, 20800), 0);
    CHECK_EQ_I64(test, mix_backfill_nights_in(20800, 20800), 1);
    CHECK_EQ_I64(test, mix_backfill_nights_in(20801, 20800), 0);
    CHECK_EQ_I64(test, mix_backfill_nights_in(10956, 10957), 0);
    CHECK_EQ_I64(test, mix_backfill_nights_in(10957, 10957), 1);
    CHECK_EQ_I64(test, mix_backfill_nights_in(47481, 47482), 0);
    CHECK_EQ_I64(test, mix_backfill_nights_in(47481, 47481), 1);
    CHECK_EQ_I64(test, mix_backfill_nights_in(INT32_MIN, INT32_MAX), 0);
}

CTEST_SUITE("mix_backfill_book", {"the_book_layout_is_pinned", t_the_book_layout_is_pinned},
            {"each_request_is_folded_and_counted", t_each_request_is_folded_and_counted},
            {"a_refusal_folds_nothing", t_a_refusal_folds_nothing},
            {"a_stored_window_out_of_bounds_is_left_out", t_a_stored_window_out_of_bounds_is_left_out},
            {"nights_in_counts_a_window_or_gives_zero", t_nights_in_counts_a_window_or_gives_zero})

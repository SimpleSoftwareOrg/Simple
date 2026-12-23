#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

enum { LIST_PUB = 40, LIST_PLACE = 3, LIST_FIRST_WAIT_S = 600, LIST_LONG_S = 90000, LIST_NOT_FOUND = 404, LIST_FINE = 200 };

typedef struct list_look {
    uint8_t outcome;
    uint8_t verdict;
    uint16_t status;
} list_look;

static const list_look BY_NAME = {.outcome = OUTCALL_OUTCOME_OK, .verdict = CHANNELS_CHECK_ABSENT, .status = LIST_NOT_FOUND};
static const list_look NOT_LISTED = {.outcome = OUTCALL_OUTCOME_OK, .verdict = CHANNELS_CHECK_ABSENT, .status = LIST_FINE};

static void list_open(ctest_t *test) {
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(LIST_PLACE, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(LIST_PUB, LIST_PLACE, CHAN_WATCH_BENCH_BASE_TIME_S, "lst40"));
}

static uint8_t list_asked(ctest_t *test, uint32_t wait_s, uint32_t *call) {
    outcall_want want;
    channels_call_arg arg;
    memset(&want, 0, sizeof want);
    if (wait_s > 0u) CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(wait_s));
    CHECK(test, chan_watch_bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    memcpy(&arg, want.arg, sizeof arg);
    *call = want.call;
    return arg.ref_bytes;
}

static void list_answer(ctest_t *test, uint32_t call, const list_look *look) {
    outcall_done done = chan_watch_bench_make_done(call, 3, look->outcome, look->verdict);
    done.http_status = look->status;
    CHECK(test, chan_watch_bench_answer(&done));
}

static uint32_t list_owed(ctest_t *test) {
    uint32_t call = 0;
    list_open(test);
    CHECK(test, list_asked(test, LIST_FIRST_WAIT_S, &call) > 0u);
    list_answer(test, call, &BY_NAME);
    CHECK(test, list_asked(test, LIST_FIRST_WAIT_S, &call) > 0u);
    list_answer(test, call, &BY_NAME);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_GONE), 0);
    CHECK_EQ_U64(test, list_asked(test, 0, &call), 0);
    return call;
}

static void list_told(ctest_t *test, uint8_t checks) {
    channels_gone gone;
    memset(&gone, 0, sizeof gone);
    CHECK(test, chan_watch_bench_find_output(CHANNELS_GONE, 0, &gone, sizeof gone));
    CHECK_EQ_U64(test, gone.absent_count, checks);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_ALERT), 1);
}

static void list_no_more(ctest_t *test) {
    CHECK(test, chan_watch_bench_tick(LIST_LONG_S));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_a_list_without_the_post_makes_the_gone_certain(ctest_t *test) {
    uint32_t call = list_owed(test);
    list_answer(test, call, &NOT_LISTED);
    list_told(test, CHANNELS_GONE_CERTAIN_CHECKS);
    list_no_more(test);
}

static void t_a_list_with_the_post_starts_the_count_again(ctest_t *test) {
    const list_look present = {.outcome = OUTCALL_OUTCOME_OK, .verdict = CHANNELS_CHECK_PRESENT, .status = LIST_FINE};
    uint32_t call = list_owed(test);
    list_answer(test, call, &present);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_CONFIRMED), 1);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_GONE), 0);
    CHECK(test, list_asked(test, LIST_LONG_S, &call) > 0u);
    list_answer(test, call, &BY_NAME);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_GONE), 0);
    CHECK(test, list_asked(test, LIST_FIRST_WAIT_S, &call) > 0u);
}

static void list_stays_as_before(ctest_t *test, const list_look *look) {
    uint32_t call = list_owed(test);
    list_answer(test, call, look);
    list_told(test, 2);
    list_no_more(test);
}

static void t_a_list_that_fails_leaves_the_gone_as_before(ctest_t *test) {
    const list_look failed = {.outcome = OUTCALL_OUTCOME_UNKNOWN, .verdict = CHANNELS_CHECK_NONE, .status = 503};
    list_stays_as_before(test, &failed);
}

static void t_a_list_of_a_place_that_is_not_found_leaves_the_gone_as_before(ctest_t *test) {
    const list_look refused = {.outcome = OUTCALL_OUTCOME_REFUSED, .verdict = CHANNELS_CHECK_NONE, .status = LIST_NOT_FOUND};
    list_stays_as_before(test, &refused);
}

static void t_a_list_that_is_cut_off_leaves_the_gone_as_before(ctest_t *test) {
    const list_look cut = {.outcome = OUTCALL_OUTCOME_OK, .verdict = CHANNELS_CHECK_UNSURE, .status = LIST_FINE};
    list_stays_as_before(test, &cut);
}

static void t_a_miss_that_is_no_404_asks_no_list(ctest_t *test) {
    uint32_t call = 0;
    list_open(test);
    CHECK(test, list_asked(test, LIST_FIRST_WAIT_S, &call) > 0u);
    list_answer(test, call, &NOT_LISTED);
    CHECK(test, list_asked(test, LIST_FIRST_WAIT_S, &call) > 0u);
    list_answer(test, call, &NOT_LISTED);
    list_told(test, 2);
    list_no_more(test);
}

static void list_not_sent(ctest_t *test, bool is_on, bool is_halted) {
    uint32_t call = 0;
    list_open(test);
    CHECK(test, list_asked(test, LIST_FIRST_WAIT_S, &call) > 0u);
    list_answer(test, call, &BY_NAME);
    CHECK(test, list_asked(test, LIST_FIRST_WAIT_S, &call) > 0u);
    list_answer(test, call, &BY_NAME);
    chan_watch_bench_switch(is_on, is_halted);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    list_told(test, 2);
    list_no_more(test);
}

static void t_a_channel_that_is_switched_off_gets_no_list(ctest_t *test) {
    list_not_sent(test, false, false);
}

static void t_a_channel_that_is_halted_gets_no_list(ctest_t *test) {
    list_not_sent(test, true, true);
}

static void t_a_busy_queue_keeps_the_list_owed(ctest_t *test) {
    uint32_t call = list_owed(test);
    outcall_done busy = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_LIMITED, CHANNELS_CHECK_NONE);
    busy.attempts = 0;
    CHECK(test, chan_watch_bench_answer(&busy));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_GONE), 0);
    CHECK_EQ_U64(test, list_asked(test, LIST_FIRST_WAIT_S, &call), 0);
}

static void t_restarts_between_and_during_keep_the_order(ctest_t *test) {
    uint32_t call = 0;
    list_open(test);
    CHECK(test, list_asked(test, LIST_FIRST_WAIT_S, &call) > 0u);
    list_answer(test, call, &BY_NAME);
    CHECK(test, chan_watch_bench_start(2));
    chan_watch_bench_switch(true, false);
    CHECK(test, list_asked(test, LIST_FIRST_WAIT_S, &call) > 0u);
    list_answer(test, call, &BY_NAME);
    CHECK_EQ_U64(test, list_asked(test, 0, &call), 0);
    CHECK(test, chan_watch_bench_start(3));
    chan_watch_bench_switch(true, false);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_GONE), 0);
    CHECK_EQ_U64(test, list_asked(test, 0, &call), 0);
    list_answer(test, call, &NOT_LISTED);
    list_told(test, CHANNELS_GONE_CERTAIN_CHECKS);
}

CTEST_SUITE("chan_watch_list",
            {"a_list_without_the_post_makes_the_gone_certain", t_a_list_without_the_post_makes_the_gone_certain},
            {"a_list_with_the_post_starts_the_count_again", t_a_list_with_the_post_starts_the_count_again},
            {"a_list_that_fails_leaves_the_gone_as_before", t_a_list_that_fails_leaves_the_gone_as_before},
            {"a_list_of_a_place_that_is_not_found_leaves_the_gone_as_before",
             t_a_list_of_a_place_that_is_not_found_leaves_the_gone_as_before},
            {"a_list_that_is_cut_off_leaves_the_gone_as_before", t_a_list_that_is_cut_off_leaves_the_gone_as_before},
            {"a_miss_that_is_no_404_asks_no_list", t_a_miss_that_is_no_404_asks_no_list},
            {"a_channel_that_is_switched_off_gets_no_list", t_a_channel_that_is_switched_off_gets_no_list},
            {"a_channel_that_is_halted_gets_no_list", t_a_channel_that_is_halted_gets_no_list},
            {"a_busy_queue_keeps_the_list_owed", t_a_busy_queue_keeps_the_list_owed},
            {"restarts_between_and_during_keep_the_order", t_restarts_between_and_during_keep_the_order})

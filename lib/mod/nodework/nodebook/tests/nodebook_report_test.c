#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/nodework/nodebook/tests/nodebook_bench.h"

enum { NODE = 2, OTHER_NODE = 3, CODE = -3 };

static uint64_t job;
static uint64_t key;

static bool open_with_try(void) {
    if (!nodebook_bench_open()) return false;
    job = bench_want_job();
    key = bench_place(job, NODE);
    return job != 0 && key != 0;
}

static evtest_rc report_try(uint8_t phase) {
    bench_list_clear();
    (void)bench_list(key, phase);
    return bench_report(NODE);
}

static void t_a_placed_try_is_ordered_with_its_job(ctest_t *test) {
    nodework_want want;
    CHECK(test, open_with_try());
    CHECK_EQ_U64(test, evtest_output_count(&nodebook_bench_kit()->bench), 1);
    CHECK(test, bench_output(BENCH_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.verb, NODEWORK_RUN);
    CHECK_EQ_U64(test, want.key.seq, key);
    CHECK_EQ_U64(test, want.key.cluster, 1);
    CHECK_EQ_U64(test, want.key.epoch, NODEBOOK_EPOCH);
    CHECK_EQ_U64(test, want.node, NODE);
    CHECK_EQ_U64(test, want.job, job);
    CHECK_EQ_U64(test, want.demand.memory_bytes, BENCH_MEMORY);
    CHECK_EQ_U64(test, want.wall_limit_ms, BENCH_WALL_MS);
    CHECK_EQ_U64(test, want.spec_digest[NODEWORK_DIGEST_BYTES - 1], BENCH_DIGEST_FILL);
}

static void t_a_try_the_book_cannot_keep_is_not_ordered(ctest_t *test) {
    CHECK(test, open_with_try());
    CHECK(test, bench_place(job, NODE) != 0);
    CHECK_EQ_U64(test, evtest_output_count(&nodebook_bench_kit()->bench), 0);
    CHECK(test, bench_place(job + 1000, OTHER_NODE) != 0);
    CHECK_EQ_U64(test, evtest_output_count(&nodebook_bench_kit()->bench), 0);
}

static void t_a_lost_order_is_sent_again_until_the_try_is_seen_started(ctest_t *test) {
    CHECK(test, open_with_try());
    CHECK_EQ_I64(test, bench_report(NODE), EVTEST_OK);
    CHECK(test, bench_ordered(NODEWORK_RUN, key, NODE));
    CHECK_EQ_I64(test, report_try(NODEWORK_ACCEPTED), EVTEST_OK);
    CHECK(test, bench_ordered(NODEWORK_RUN, key, NODE));
    CHECK_EQ_I64(test, report_try(NODEWORK_RUNNING), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_WANT), 0);
    CHECK_EQ_U64(test, bench_phase(key), NODEBOOK_STARTED);
}

static void t_forget_is_ordered_only_in_the_step_that_stores_the_result(ctest_t *test) {
    CHECK(test, open_with_try());
    CHECK_EQ_I64(test, report_try(NODEWORK_ACCEPTED), EVTEST_OK);
    CHECK_EQ_U64(test, bench_orders(NODEWORK_FORGET), 0);
    CHECK_EQ_I64(test, report_try(NODEWORK_RUNNING), EVTEST_OK);
    CHECK_EQ_U64(test, bench_orders(NODEWORK_FORGET), 0);
    CHECK_EQ_I64(test, report_try(NODEWORK_RUNNING), EVTEST_OK);
    CHECK_EQ_U64(test, bench_orders(NODEWORK_FORGET), 0);
    CHECK_EQ_I64(test, report_try(NODEWORK_ENDED), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_ENDED), 1);
    CHECK_EQ_U64(test, bench_orders(NODEWORK_FORGET), 1);
    CHECK(test, bench_ordered(NODEWORK_FORGET, key, NODE));
}

static void t_a_stored_end_is_not_stored_twice_and_forget_is_repeated(ctest_t *test) {
    CHECK(test, open_with_try());
    CHECK_EQ_I64(test, report_try(NODEWORK_ENDED), EVTEST_OK);
    CHECK_EQ_I64(test, report_try(NODEWORK_ENDED), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_ENDED), 0);
    CHECK(test, bench_ordered(NODEWORK_FORGET, key, NODE));
    bench_list_clear();
    CHECK_EQ_I64(test, bench_report(NODE), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_WANT), 0);
    CHECK_EQ_U64(test, bench_phase(key), NODEBOOK_FREE);
}

static void t_the_stored_end_carries_what_the_node_said(ctest_t *test) {
    nodework_seen *seen;
    nodework_ended ended;
    CHECK(test, open_with_try());
    seen = bench_list(key, NODEWORK_ENDED);
    seen->code = CODE;
    seen->cpu_ms = 11;
    seen->peak_kib = 12;
    seen->cause = NODEWORK_CAUSE_MEMORY;
    seen->result_digest[NODEWORK_DIGEST_BYTES - 1] = 13;
    CHECK_EQ_I64(test, bench_report(NODE), EVTEST_OK);
    CHECK(test, bench_output(BENCH_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.key.seq, key);
    CHECK_EQ_U64(test, ended.job, job);
    CHECK_EQ_I64(test, ended.code, CODE);
    CHECK_EQ_U64(test, ended.cpu_ms, 11);
    CHECK_EQ_U64(test, ended.peak_kib, 12);
    CHECK_EQ_U64(test, ended.cause, NODEWORK_CAUSE_MEMORY);
    CHECK_EQ_U64(test, ended.is_result, 1);
    CHECK_EQ_U64(test, ended.result_digest[NODEWORK_DIGEST_BYTES - 1], 13);
}

static void t_a_started_try_the_node_dropped_is_stored_as_lost(ctest_t *test) {
    nodework_ended ended;
    CHECK(test, open_with_try());
    CHECK_EQ_I64(test, report_try(NODEWORK_RUNNING), EVTEST_OK);
    bench_list_clear();
    CHECK_EQ_I64(test, bench_report(NODE), EVTEST_OK);
    CHECK(test, bench_output(BENCH_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.cause, NODEWORK_CAUSE_LOST);
    CHECK_EQ_U64(test, ended.is_result, 0);
    CHECK_EQ_U64(test, bench_count(BENCH_WANT), 0);
}

static void t_other_work_under_the_key_closes_the_try_as_not_started(ctest_t *test) {
    nodework_not_started closed;
    CHECK(test, open_with_try());
    bench_list(key, NODEWORK_RUNNING)->spec_digest[0] = 1;
    CHECK_EQ_I64(test, bench_report(NODE), EVTEST_OK);
    CHECK(test, bench_output(BENCH_NOT_STARTED, 0, &closed, sizeof closed));
    CHECK_EQ_U64(test, closed.key.seq, key);
    CHECK_EQ_U64(test, closed.job, job);
    CHECK_EQ_U64(test, closed.reason, NODEWORK_OTHER_WORK);
    CHECK_EQ_U64(test, bench_count(BENCH_WANT), 0);
    CHECK_EQ_I64(test, bench_report(NODE), EVTEST_OK);
    CHECK(test, bench_ordered(NODEWORK_STOP, key, NODE));
}

static void t_a_key_the_head_gave_to_another_node_is_stopped_only_here(ctest_t *test) {
    CHECK(test, open_with_try());
    (void)bench_list(key, NODEWORK_RUNNING);
    CHECK_EQ_I64(test, bench_report(OTHER_NODE), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_WANT), 1);
    CHECK(test, bench_ordered(NODEWORK_STOP, key, OTHER_NODE));
    CHECK_EQ_U64(test, bench_phase(key), NODEBOOK_ORDERED);
}

static void t_an_older_report_gives_only_a_look(ctest_t *test) {
    nodework_report old = {.boot = 1, .starts = 1, .number = 1, .node = NODE};
    static nodebook_state before;
    CHECK(test, open_with_try());
    CHECK_EQ_I64(test, report_try(NODEWORK_RUNNING), EVTEST_OK);
    before = *nodebook_bench_book();
    (void)bench_list(BENCH_UNKNOWN_KEY, NODEWORK_RUNNING);
    CHECK_EQ_I64(test, bench_report_as(&old), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&nodebook_bench_kit()->bench), 1);
    CHECK_EQ_U64(test, bench_count(BENCH_LOOK), 1);
    CHECK(test, memcmp(&before, nodebook_bench_book(), sizeof before) == 0);
}

static bool fill_node(void) {
    bool placed = nodebook_bench_open();
    bench_list_clear();
    for (uint32_t index = 0; index < NODEWORK_TRIES_MOST; index++) {
        uint64_t number = bench_want_job();
        uint64_t seq = bench_place(number, NODE);
        placed = placed && seq != 0;
        (void)bench_list(seq, NODEWORK_RUNNING);
    }
    return placed;
}

static void list_unknown(void) {
    bench_list_clear();
    for (uint32_t index = 0; index < NODEWORK_TRIES_MOST; index++) (void)bench_list(BENCH_UNKNOWN_KEY + index, NODEWORK_RUNNING);
}

static void t_a_report_of_32_unknown_and_32_missing_tries_fits_the_records(ctest_t *test) {
    CHECK(test, fill_node());
    list_unknown();
    CHECK_EQ_I64(test, bench_report(NODE), EVTEST_OK);
    CHECK_EQ_U64(test, bench_orders(NODEWORK_RUN), NODEWORK_TRIES_MOST);
    CHECK_EQ_U64(test, bench_orders(NODEWORK_STOP), NODEWORK_TRIES_MOST);
    CHECK_EQ_U64(test, bench_count(BENCH_LOOK), 1);
    CHECK(test, fill_node());
    CHECK_EQ_I64(test, bench_report(NODE), EVTEST_OK);
    list_unknown();
    CHECK_EQ_I64(test, bench_report(NODE), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_ENDED), NODEWORK_TRIES_MOST);
    CHECK_EQ_U64(test, bench_orders(NODEWORK_STOP), NODEWORK_TRIES_MOST);
}

static void t_a_full_report_of_ends_stores_and_forgets_them_all(ctest_t *test) {
    CHECK(test, fill_node());
    bench_list_clear();
    for (uint32_t index = 0; index < NODEWORK_TRIES_MOST; index++) {
        (void)bench_list(nodebook_bench_book()->tries[index].key.seq, NODEWORK_ENDED);
    }
    CHECK_EQ_I64(test, bench_report(NODE), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_ENDED), NODEWORK_TRIES_MOST);
    CHECK_EQ_U64(test, bench_orders(NODEWORK_FORGET), NODEWORK_TRIES_MOST);
}

CTEST_SUITE("nodebook_report",
            {"a_placed_try_is_ordered_with_its_job", t_a_placed_try_is_ordered_with_its_job},
            {"a_try_the_book_cannot_keep_is_not_ordered", t_a_try_the_book_cannot_keep_is_not_ordered},
            {"a_lost_order_is_sent_again_until_the_try_is_seen_started",
             t_a_lost_order_is_sent_again_until_the_try_is_seen_started},
            {"forget_is_ordered_only_in_the_step_that_stores_the_result",
             t_forget_is_ordered_only_in_the_step_that_stores_the_result},
            {"a_stored_end_is_not_stored_twice_and_forget_is_repeated",
             t_a_stored_end_is_not_stored_twice_and_forget_is_repeated},
            {"the_stored_end_carries_what_the_node_said", t_the_stored_end_carries_what_the_node_said},
            {"a_started_try_the_node_dropped_is_stored_as_lost", t_a_started_try_the_node_dropped_is_stored_as_lost},
            {"other_work_under_the_key_closes_the_try_as_not_started",
             t_other_work_under_the_key_closes_the_try_as_not_started},
            {"a_key_the_head_gave_to_another_node_is_stopped_only_here",
             t_a_key_the_head_gave_to_another_node_is_stopped_only_here},
            {"an_older_report_gives_only_a_look", t_an_older_report_gives_only_a_look},
            {"a_report_of_32_unknown_and_32_missing_tries_fits_the_records",
             t_a_report_of_32_unknown_and_32_missing_tries_fits_the_records},
            {"a_full_report_of_ends_stores_and_forgets_them_all", t_a_full_report_of_ends_stores_and_forgets_them_all})

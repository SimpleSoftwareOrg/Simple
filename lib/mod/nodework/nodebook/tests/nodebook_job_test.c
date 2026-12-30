#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/nodework/nodebook/tests/nodebook_bench.h"

enum { NODE = 2, OTHER_NODE = 3 };

static evtest_rc report_try(uint64_t seq, uint16_t node, uint8_t phase, uint8_t cause) {
    bench_list_clear();
    bench_list(seq, phase)->cause = cause;
    return bench_report(node);
}

static bool look_is_last(void) {
    uint32_t count = evtest_output_count(&nodebook_bench_kit()->bench);
    ev_head head;
    return count > 0 && evtest_output(&nodebook_bench_kit()->bench, count - 1u, &head, NULL) && head.kind == BENCH_LOOK &&
           bench_count(BENCH_LOOK) == 1;
}

typedef struct short_report {
    nodework_report fixed;
    nodework_seen stranger;
} short_report;

static void t_look_is_the_last_record_of_the_handler(ctest_t *test) {
    nodework_job_wanted wanted = {.wall_limit_ms = 1, .work_class = NODEWORK_PURE};
    short_report report = {.fixed = {.boot = 1, .starts = 1, .number = 1, .node = NODE, .count = 1},
                           .stranger = {.key = {.seq = BENCH_UNKNOWN_KEY, .cluster = 1, .epoch = NODEBOOK_EPOCH},
                                        .phase = NODEWORK_RUNNING}};
    nodework_refused refused = {.key = {.cluster = 1, .epoch = NODEBOOK_EPOCH}, .node = NODE,
                                .reason = NODEWORK_NO_ROOM};
    nodework_node_changed changed = {.node = NODE, .health = NODEWORK_AWAY};
    ev_started started = {.starts = 9};
    CHECK(test, nodebook_bench_open());
    refused.key.seq = bench_place(bench_want_job(), NODE);
    CHECK_EQ_I64(test, nodebook_bench_deliver(BENCH_REPORT, &report, sizeof report), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&nodebook_bench_kit()->bench), 3);
    CHECK(test, look_is_last());
    CHECK_EQ_I64(test, nodebook_bench_deliver(BENCH_REFUSED, &refused, sizeof refused), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&nodebook_bench_kit()->bench), 2);
    CHECK(test, look_is_last());
    CHECK_EQ_I64(test, nodebook_bench_deliver(BENCH_NODE_CHANGED, &changed, sizeof changed), EVTEST_OK);
    CHECK(test, look_is_last());
    CHECK_EQ_I64(test, nodebook_bench_deliver(EV_KIND_STARTED, &started, sizeof started), EVTEST_OK);
    CHECK(test, look_is_last());
    CHECK_EQ_I64(test, nodebook_bench_deliver(BENCH_JOB_WANTED, &wanted, sizeof wanted), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&nodebook_bench_kit()->bench), 1);
    CHECK(test, look_is_last());
    for (uint32_t index = 1; index < NODEBOOK_JOBS; index++) CHECK(test, bench_want_job() != 0);
    CHECK_EQ_I64(test, nodebook_bench_deliver(BENCH_JOB_WANTED, &wanted, sizeof wanted), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&nodebook_bench_kit()->bench), 2);
    CHECK(test, look_is_last());
}

static void t_look_sees_the_book_after_all_before_it(ctest_t *test) {
    uint64_t job;
    CHECK(test, nodebook_bench_open());
    CHECK_EQ_U64(test, bench_waiting_at_look(), 0);
    job = bench_want_job();
    CHECK_EQ_U64(test, bench_waiting_at_look(), 1);
    for (uint32_t tries = 1; tries < NODEBOOK_FAILURES_MOST; tries++) {
        CHECK_EQ_I64(test, nodebook_bench_refuse(bench_place(job, NODE), NODE, NODEWORK_CLOSED), EVTEST_OK);
        CHECK_EQ_U64(test, bench_waiting_at_look(), 1);
    }
    CHECK_EQ_I64(test, nodebook_bench_refuse(bench_place(job, NODE), NODE, NODEWORK_CLOSED), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_JOB_DROPPED), 1);
    CHECK_EQ_U64(test, bench_waiting_at_look(), 0);
}

static void t_the_first_result_wins_and_the_other_try_is_stopped(ctest_t *test) {
    nodework_ended ended;
    uint64_t job;
    uint64_t first;
    uint64_t second;
    CHECK(test, nodebook_bench_open());
    job = bench_want_job();
    first = bench_place(job, NODE);
    second = bench_place(job, OTHER_NODE);
    CHECK_EQ_I64(test, report_try(first, NODE, NODEWORK_RUNNING, 0), EVTEST_OK);
    CHECK_EQ_I64(test, report_try(second, OTHER_NODE, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT), EVTEST_OK);
    CHECK(test, bench_output(BENCH_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.is_result, 1);
    CHECK_EQ_U64(test, bench_orders(NODEWORK_STOP), 1);
    CHECK(test, bench_ordered(NODEWORK_STOP, first, NODE));
    CHECK_EQ_U64(test, bench_phase(first), NODEBOOK_STOPPING_STARTED);
    CHECK_EQ_I64(test, report_try(first, NODE, NODEWORK_RUNNING, 0), EVTEST_OK);
    CHECK(test, bench_ordered(NODEWORK_STOP, first, NODE));
    CHECK_EQ_I64(test, report_try(first, NODE, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT), EVTEST_OK);
    CHECK(test, bench_output(BENCH_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.is_result, 0);
    CHECK(test, bench_ordered(NODEWORK_FORGET, first, NODE));
    CHECK_EQ_U64(test, bench_orders(NODEWORK_STOP), 0);
    CHECK_EQ_U64(test, bench_count(BENCH_JOB_DROPPED), 0);
}

static void t_a_stop_of_a_try_never_seen_started_ends_by_a_refusal(ctest_t *test) {
    uint64_t job;
    uint64_t first;
    uint64_t second;
    CHECK(test, nodebook_bench_open());
    job = bench_want_job();
    first = bench_place(job, NODE);
    second = bench_place(job, OTHER_NODE);
    CHECK_EQ_I64(test, report_try(first, NODE, NODEWORK_ENDED, NODEWORK_CAUSE_WALL), EVTEST_OK);
    CHECK(test, bench_ordered(NODEWORK_STOP, second, OTHER_NODE));
    CHECK_EQ_U64(test, bench_phase(second), NODEBOOK_STOPPING);
    bench_list_clear();
    CHECK_EQ_I64(test, bench_report(OTHER_NODE), EVTEST_OK);
    CHECK(test, bench_ordered(NODEWORK_STOP, second, OTHER_NODE));
    CHECK_EQ_U64(test, bench_orders(NODEWORK_RUN), 0);
    CHECK_EQ_I64(test, nodebook_bench_refuse(second, OTHER_NODE, NODEWORK_STOPPED), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_NOT_STARTED), 1);
    CHECK_EQ_U64(test, bench_count(BENCH_JOB_DROPPED), 0);
    CHECK_EQ_I64(test, bench_report(NODE), EVTEST_OK);
    CHECK(test, nodebook_find_job(nodebook_bench_book(), job) == NULL);
}

static void t_a_refusal_of_a_closed_or_unknown_key_changes_nothing(ctest_t *test) {
    static nodebook_state before;
    uint64_t closed;
    uint64_t running;
    CHECK(test, nodebook_bench_open());
    closed = bench_place(bench_want_job(), NODE);
    CHECK_EQ_I64(test, report_try(closed, NODE, NODEWORK_ENDED, NODEWORK_CAUSE_LOST), EVTEST_OK);
    running = bench_place(bench_want_job(), OTHER_NODE);
    CHECK_EQ_I64(test, report_try(running, OTHER_NODE, NODEWORK_RUNNING, 0), EVTEST_OK);
    before = *nodebook_bench_book();
    CHECK_EQ_I64(test, nodebook_bench_refuse(closed, NODE, NODEWORK_NO_ROOM), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&nodebook_bench_kit()->bench), 1);
    CHECK_EQ_I64(test, nodebook_bench_refuse(running, OTHER_NODE, NODEWORK_NO_ROOM), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&nodebook_bench_kit()->bench), 1);
    CHECK_EQ_I64(test, nodebook_bench_refuse(BENCH_UNKNOWN_KEY, NODE, NODEWORK_NO_ROOM), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&nodebook_bench_kit()->bench), 1);
    CHECK(test, memcmp(&before, nodebook_bench_book(), sizeof before) == 0);
}

static void t_a_refusal_from_another_node_changes_nothing(ctest_t *test) {
    static nodebook_state before;
    uint64_t placed;
    CHECK(test, nodebook_bench_open());
    placed = bench_place(bench_want_job(), NODE);
    before = *nodebook_bench_book();
    CHECK_EQ_I64(test, nodebook_bench_refuse(placed, OTHER_NODE, NODEWORK_NO_ROOM), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&nodebook_bench_kit()->bench), 1);
    CHECK(test, memcmp(&before, nodebook_bench_book(), sizeof before) == 0);
    CHECK_EQ_I64(test, nodebook_bench_refuse(placed, NODE, NODEWORK_NO_ROOM), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_NOT_STARTED), 1);
}

static evtest_rc fail_try(uint32_t which, uint64_t seq) {
    if (which % 3u == 0) return nodebook_bench_refuse(seq, NODE, NODEWORK_NO_ROOM);
    if (which % 3u == 1u) return report_try(seq, NODE, NODEWORK_ENDED, NODEWORK_CAUSE_REBOOT);
    if (report_try(seq, NODE, NODEWORK_RUNNING, 0) != EVTEST_OK) return EVTEST_ARG;
    bench_list_clear();
    return bench_report(NODE);
}

static void t_the_eighth_try_without_a_result_drops_the_job(ctest_t *test) {
    nodework_job_dropped dropped;
    uint64_t job;
    uint64_t other;
    CHECK(test, nodebook_bench_open());
    job = bench_want_job();
    for (uint32_t which = 0; which + 1u < NODEBOOK_FAILURES_MOST; which++) {
        CHECK_EQ_I64(test, fail_try(which, bench_place(job, NODE)), EVTEST_OK);
        CHECK_EQ_U64(test, bench_count(BENCH_JOB_DROPPED), 0);
        CHECK_EQ_U64(test, bench_waiting_at_look(), 1);
    }
    other = bench_place(job, OTHER_NODE);
    CHECK_EQ_I64(test, fail_try(1, bench_place(job, NODE)), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_JOB_DROPPED), 1);
    CHECK(test, bench_output(BENCH_JOB_DROPPED, 0, &dropped, sizeof dropped));
    CHECK_EQ_U64(test, dropped.job, job);
    CHECK_EQ_U64(test, dropped.reason, NODEWORK_TOO_MANY_TRIES);
    CHECK(test, bench_ordered(NODEWORK_STOP, other, OTHER_NODE));
    CHECK_EQ_I64(test, nodebook_bench_refuse(other, OTHER_NODE, NODEWORK_STOPPED), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_JOB_DROPPED), 0);
}

static void t_a_full_book_drops_the_job_with_a_record(ctest_t *test) {
    nodework_job_dropped dropped;
    uint64_t number;
    CHECK(test, nodebook_bench_open());
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) {
        CHECK(test, bench_want_job() != 0);
        CHECK_EQ_U64(test, bench_count(BENCH_JOB_DROPPED), 0);
    }
    number = bench_want_job();
    CHECK(test, bench_output(BENCH_JOB_DROPPED, 0, &dropped, sizeof dropped));
    CHECK_EQ_U64(test, dropped.job, number);
    CHECK_EQ_U64(test, dropped.reason, NODEWORK_BOOK_FULL);
    CHECK(test, nodebook_find_job(nodebook_bench_book(), number) == NULL);
}

static void t_folding_the_stored_records_again_gives_the_same_book(ctest_t *test) {
    static nodebook_state before;
    uint64_t job;
    uint64_t first;
    CHECK(test, nodebook_bench_open());
    job = bench_want_job();
    first = bench_place(job, NODE);
    CHECK(test, bench_place(job, OTHER_NODE) != 0);
    CHECK_EQ_I64(test, nodebook_bench_refuse(bench_place(bench_want_job(), NODE), NODE, NODEWORK_NO_ROOM), EVTEST_OK);
    CHECK_EQ_I64(test, report_try(first, NODE, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT), EVTEST_OK);
    before = *nodebook_bench_book();
    CHECK_EQ_I64(test, evtest_kit_refold(nodebook_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(&before, nodebook_bench_book(), sizeof before) == 0);
    CHECK_EQ_I64(test, nodebook_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, nodebook_bench_book()->nodes[NODE].health, NODEWORK_SUSPECT);
    CHECK_EQ_U64(test, bench_phase(first), NODEBOOK_CLOSED);
}

CTEST_SUITE("nodebook_job",
            {"look_is_the_last_record_of_the_handler", t_look_is_the_last_record_of_the_handler},
            {"look_sees_the_book_after_all_before_it", t_look_sees_the_book_after_all_before_it},
            {"the_first_result_wins_and_the_other_try_is_stopped", t_the_first_result_wins_and_the_other_try_is_stopped},
            {"a_stop_of_a_try_never_seen_started_ends_by_a_refusal",
             t_a_stop_of_a_try_never_seen_started_ends_by_a_refusal},
            {"a_refusal_of_a_closed_or_unknown_key_changes_nothing",
             t_a_refusal_of_a_closed_or_unknown_key_changes_nothing},
            {"a_refusal_from_another_node_changes_nothing", t_a_refusal_from_another_node_changes_nothing},
            {"the_eighth_try_without_a_result_drops_the_job", t_the_eighth_try_without_a_result_drops_the_job},
            {"a_full_book_drops_the_job_with_a_record", t_a_full_book_drops_the_job_with_a_record},
            {"folding_the_stored_records_again_gives_the_same_book",
             t_folding_the_stored_records_again_gives_the_same_book})

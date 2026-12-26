#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/nodework/catalog/nodebook_book.h"

enum { JOB = 5, KEY = 40, NODE = 2, OTHER_NODE = 3, MEMORY = 1000, CORES = 2000, DIGEST_FILL = 0x5A, LIST_MOST = 4,
       SEEN_BYTES = sizeof(nodework_seen) };

static nodebook_state book;
static nodebook_state before;
static nodework_seen listed[LIST_MOST];

static ev_head head_of(uint64_t seq) {
    return (ev_head){.seq = seq};
}

static nodework_key key_of(uint64_t seq) {
    return (nodework_key){.seq = seq, .cluster = 1, .epoch = NODEBOOK_EPOCH};
}

static void want_job(uint64_t number) {
    ev_head head = head_of(number);
    nodework_job_wanted wanted = {.demand = {.memory_bytes = MEMORY, .disk_bytes = 2, .network_bytes = 3, .cpu_milli = CORES,
                                             .disk_operations = 4},
                                  .wall_limit_ms = 60000, .processor_ms = 700, .work_class = NODEWORK_PURE};
    memset(wanted.spec_digest, DIGEST_FILL, sizeof wanted.spec_digest);
    nodebook_book_on_job_wanted(&book, &head, &wanted);
}

static void place(uint64_t seq, uint64_t job, uint16_t node) {
    ev_head head = head_of(seq);
    nodework_placed placed = {.job = job, .cluster = 1, .epoch = NODEBOOK_EPOCH, .node = node};
    nodebook_book_on_placed(&book, &head, &placed);
}

static void open_book(void) {
    memset(&book, 0, sizeof book);
    want_job(JOB);
    place(KEY, JOB, NODE);
}

static void list_try(uint32_t index, uint64_t seq, uint8_t phase) {
    nodework_seen seen = {.key = key_of(seq), .phase = phase};
    if (phase == NODEWORK_ENDED) seen.cause = NODEWORK_CAUSE_EXIT;
    listed[index] = seen;
}

static void report(uint16_t node, uint64_t number, uint8_t count) {
    ev_head head = head_of(1000);
    nodework_report event = {.boot = 9, .starts = 4, .number = number, .size = {.memory_bytes = MEMORY}, .node = node,
                             .count = count};
    ev_bytes tail = {.bytes = (const unsigned char *)listed, .len = (uint32_t)count * SEEN_BYTES};
    nodebook_book_on_report(&book, &head, &event, tail);
}

static void end_try(uint64_t seq, uint8_t cause) {
    ev_head head = head_of(1000);
    nodework_ended ended = {.key = key_of(seq), .job = JOB, .cause = cause, .is_result = nodebook_cause_is_result(cause)};
    nodebook_book_on_ended(&book, &head, &ended);
}

static void refuse_try(uint64_t seq, uint8_t reason) {
    ev_head head = head_of(1000);
    nodework_not_started refused = {.key = key_of(seq), .job = JOB, .reason = reason};
    nodebook_book_on_not_started(&book, &head, &refused);
}

static void order(uint64_t seq, uint16_t node, uint8_t verb) {
    ev_head head = head_of(1000);
    nodework_want want = {.key = key_of(seq), .node = node, .verb = verb};
    nodebook_book_on_want(&book, &head, &want);
}

static uint8_t phase_of(uint64_t seq) {
    nodework_key key = key_of(seq);
    const nodebook_try *row = nodebook_find_try(&book, &key);
    return row == NULL ? NODEBOOK_FREE : row->phase;
}

static bool waits(void) {
    const nodebook_job *job = nodebook_find_job(&book, JOB);
    return job != NULL && nodebook_job_waits(&book, job);
}

static void t_a_job_is_kept_under_the_number_of_its_record(ctest_t *test) {
    const nodebook_job *job;
    open_book();
    job = nodebook_find_job(&book, JOB);
    CHECK(test, job != NULL);
    CHECK_EQ_U64(test, job->demand.memory_bytes, MEMORY);
    CHECK_EQ_U64(test, job->wall_limit_ms, 60000);
    CHECK_EQ_U64(test, job->processor_ms, 700);
    CHECK_EQ_U64(test, job->work_class, NODEWORK_PURE);
    CHECK_EQ_U64(test, job->spec_digest[NODEWORK_DIGEST_BYTES - 1], DIGEST_FILL);
    CHECK(test, nodebook_find_job(&book, 0) == NULL);
}

static void t_a_job_waits_while_it_has_no_open_try(ctest_t *test) {
    memset(&book, 0, sizeof book);
    want_job(JOB);
    CHECK(test, waits());
    place(KEY, JOB, NODE);
    CHECK(test, !waits());
    end_try(KEY, NODEWORK_CAUSE_REBOOT);
    CHECK(test, waits());
    place(KEY + 1, JOB, NODE);
    end_try(KEY + 1, NODEWORK_CAUSE_EXIT);
    CHECK(test, !waits());
}

static void t_a_full_book_keeps_no_more_jobs(ctest_t *test) {
    memset(&book, 0, sizeof book);
    for (uint64_t number = 1; number <= NODEBOOK_JOBS; number++) {
        CHECK(test, nodebook_has_job_room(&book));
        want_job(number);
    }
    CHECK(test, !nodebook_has_job_room(&book));
    before = book;
    want_job(NODEBOOK_JOBS + 1);
    CHECK(test, memcmp(&before, &book, sizeof book) == 0);
}

static void t_a_placed_try_carries_the_digest_of_its_job(ctest_t *test) {
    nodework_key key = key_of(KEY);
    const nodebook_try *row;
    open_book();
    row = nodebook_find_try(&book, &key);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->job, JOB);
    CHECK_EQ_U64(test, row->node, NODE);
    CHECK_EQ_U64(test, row->phase, NODEBOOK_ORDERED);
    CHECK_EQ_U64(test, row->spec_digest[0], DIGEST_FILL);
    key.cluster = 2;
    CHECK(test, nodebook_find_try(&book, &key) == NULL);
}

static void t_a_try_that_cannot_be_kept_changes_nothing(ctest_t *test) {
    ev_head head = head_of(KEY + 1);
    nodework_placed placed = {.job = JOB, .cluster = 1, .epoch = NODEBOOK_EPOCH + 1, .node = OTHER_NODE};
    open_book();
    before = book;
    nodebook_book_on_placed(&book, &head, &placed);
    place(KEY + 1, JOB + 1, OTHER_NODE);
    place(KEY + 1, JOB, NODE);
    place(KEY + 1, JOB, NODEBOOK_NODES);
    CHECK(test, memcmp(&before, &book, sizeof book) == 0);
    place(KEY + 1, JOB, OTHER_NODE);
    CHECK_EQ_U64(test, phase_of(KEY + 1), NODEBOOK_ORDERED);
    place(KEY + 2, JOB, OTHER_NODE + 1);
    CHECK_EQ_U64(test, phase_of(KEY + 2), NODEBOOK_FREE);
    end_try(KEY, NODEWORK_CAUSE_EXIT);
    end_try(KEY + 1, NODEWORK_CAUSE_LOST);
    place(KEY + 2, JOB, OTHER_NODE + 1);
    CHECK_EQ_U64(test, phase_of(KEY + 2), NODEBOOK_FREE);
}

static void t_a_node_has_32_places_and_the_book_256(ctest_t *test) {
    nodework_placed placed = {.job = JOB, .cluster = 1, .epoch = NODEBOOK_EPOCH, .node = OTHER_NODE};
    memset(&book, 0, sizeof book);
    for (uint64_t job = 1; job < NODEBOOK_TRIES; job++) {
        uint16_t node = (uint16_t)((job - 1u) / NODEWORK_TRIES_MOST);
        want_job(job);
        place(KEY + job, job, node);
        CHECK_EQ_U64(test, nodebook_places_used(&book, node), (job - 1u) % NODEWORK_TRIES_MOST + 1u);
    }
    placed.node = 0;
    CHECK(test, !nodebook_takes_placed(&book, &placed));
    placed.node = NODEBOOK_NODES - 1;
    CHECK(test, nodebook_takes_placed(&book, &placed));
    place(KEY, JOB, NODEBOOK_NODES - 1);
    placed.job = JOB + 1;
    placed.node = NODEBOOK_NODES - 2;
    CHECK(test, !nodebook_takes_placed(&book, &placed));
}

static void t_a_report_marks_the_tries_of_its_node_as_started(ctest_t *test) {
    open_book();
    place(KEY + 1, JOB, OTHER_NODE);
    list_try(0, KEY + 1, NODEWORK_RUNNING);
    list_try(1, KEY, NODEWORK_RUNNING);
    report(NODE, 1, 2);
    CHECK_EQ_U64(test, phase_of(KEY), NODEBOOK_STARTED);
    CHECK_EQ_U64(test, phase_of(KEY + 1), NODEBOOK_ORDERED);
    CHECK_EQ_U64(test, book.nodes[NODE].size.memory_bytes, MEMORY);
    CHECK_EQ_U64(test, book.nodes[NODE].boot, 9);
}

static void send_report(uint64_t starts, uint64_t number) {
    ev_head head = head_of(1000);
    nodework_report event = {.boot = 8, .starts = starts, .number = number, .node = NODE, .no_new_work = 1};
    nodebook_book_on_report(&book, &head, &event, (ev_bytes){.bytes = NULL, .len = 0});
}

static void t_an_older_report_changes_nothing(ctest_t *test) {
    open_book();
    list_try(0, KEY, NODEWORK_RUNNING);
    report(NODE, 7, 1);
    end_try(KEY, NODEWORK_CAUSE_EXIT);
    before = book;
    send_report(4, 6);
    send_report(4, 7);
    send_report(3, 8);
    CHECK(test, memcmp(&before, &book, sizeof book) == 0);
    send_report(5, 1);
    CHECK_EQ_U64(test, phase_of(KEY), NODEBOOK_FREE);
    CHECK_EQ_U64(test, book.nodes[NODE].starts, 5);
    CHECK_EQ_U64(test, book.nodes[NODE].no_new_work, 1);
    send_report(5, 2);
    CHECK_EQ_U64(test, book.nodes[NODE].number, 2);
}

static void t_an_ended_try_keeps_its_place_and_no_room_until_the_node_drops_it(ctest_t *test) {
    nodework_demand used;
    open_book();
    used = nodebook_room_used(&book, NODE);
    CHECK_EQ_U64(test, used.memory_bytes, MEMORY);
    CHECK_EQ_U64(test, used.disk_bytes, 2);
    CHECK_EQ_U64(test, used.network_bytes, 3);
    CHECK_EQ_U64(test, used.cpu_milli, CORES);
    CHECK_EQ_U64(test, used.disk_operations, 4);
    CHECK_EQ_U64(test, nodebook_room_used(&book, OTHER_NODE).memory_bytes, 0);
    end_try(KEY, NODEWORK_CAUSE_EXIT);
    CHECK_EQ_U64(test, nodebook_room_used(&book, NODE).memory_bytes, 0);
    CHECK_EQ_U64(test, nodebook_places_used(&book, NODE), 1);
    list_try(0, KEY, NODEWORK_ENDED);
    report(NODE, 1, 1);
    CHECK_EQ_U64(test, nodebook_places_used(&book, NODE), 1);
    report(NODE, 2, 0);
    CHECK_EQ_U64(test, nodebook_places_used(&book, NODE), 0);
}

static void t_a_start_of_the_head_makes_every_node_suspect(ctest_t *test) {
    ev_head head = head_of(1);
    ev_started started = {.starts = 2};
    nodework_node_changed changed = {.node = NODE, .health = NODEWORK_HEALTHY};
    open_book();
    nodebook_book_on_node_changed(&book, &head, &changed);
    CHECK_EQ_U64(test, book.nodes[NODE].health, NODEWORK_HEALTHY);
    CHECK_EQ_U64(test, book.nodes[OTHER_NODE].health, 0);
    report(NODE, 1, 0);
    CHECK_EQ_U64(test, book.nodes[NODE].health, NODEWORK_HEALTHY);
    nodebook_book_on_started(&book, &head, &started);
    for (uint32_t node = 0; node < NODEBOOK_NODES; node++) CHECK_EQ_U64(test, book.nodes[node].health, NODEWORK_SUSPECT);
}

static void t_a_job_row_is_free_only_without_try_rows(ctest_t *test) {
    open_book();
    place(KEY + 1, JOB, OTHER_NODE);
    end_try(KEY, NODEWORK_CAUSE_EXIT);
    report(NODE, 1, 0);
    CHECK_EQ_U64(test, phase_of(KEY), NODEBOOK_FREE);
    CHECK(test, nodebook_find_job(&book, JOB) != NULL);
    end_try(KEY + 1, NODEWORK_CAUSE_STOPPED);
    CHECK(test, nodebook_find_job(&book, JOB) != NULL);
    report(OTHER_NODE, 1, 0);
    CHECK(test, nodebook_find_job(&book, JOB) == NULL);
    open_book();
    end_try(KEY, NODEWORK_CAUSE_LOST);
    report(NODE, 1, 0);
    CHECK_EQ_U64(test, phase_of(KEY), NODEBOOK_FREE);
    CHECK(test, nodebook_find_job(&book, JOB) != NULL);
}

static void t_the_eighth_try_without_a_result_finishes_the_job(ctest_t *test) {
    memset(&book, 0, sizeof book);
    want_job(JOB);
    for (uint64_t seq = KEY; seq < KEY + NODEBOOK_FAILURES_MOST - 1u; seq++) {
        place(seq, JOB, (uint16_t)(seq - KEY));
        end_try(seq, NODEWORK_CAUSE_LOST);
        end_try(seq, NODEWORK_CAUSE_LOST);
        CHECK(test, waits());
    }
    place(KEY + NODEBOOK_FAILURES_MOST, JOB, OTHER_NODE);
    refuse_try(KEY + NODEBOOK_FAILURES_MOST, NODEWORK_STOPPED);
    CHECK(test, nodebook_find_job(&book, JOB) != NULL);
    CHECK(test, !waits());
}

static void t_a_refused_try_frees_its_row_unless_the_node_holds_other_work(ctest_t *test) {
    open_book();
    refuse_try(KEY, NODEWORK_NO_ROOM);
    CHECK_EQ_U64(test, phase_of(KEY), NODEBOOK_FREE);
    CHECK_EQ_U64(test, book.nodes[NODE].no_room, 1);
    CHECK_EQ_U64(test, book.nodes[OTHER_NODE].no_room, 0);
    CHECK_EQ_U64(test, nodebook_find_job(&book, JOB)->failures, 1);
    report(NODE, 1, 0);
    CHECK_EQ_U64(test, book.nodes[NODE].no_room, 0);
    place(KEY, JOB, NODE);
    refuse_try(KEY, NODEWORK_OTHER_WORK);
    CHECK_EQ_U64(test, phase_of(KEY), NODEBOOK_CLOSED);
    CHECK_EQ_U64(test, book.nodes[NODE].no_room, 0);
    report(NODE, 2, 0);
    CHECK_EQ_U64(test, phase_of(KEY), NODEBOOK_FREE);
}

static void t_a_try_seen_started_cannot_be_closed_as_not_started(ctest_t *test) {
    open_book();
    list_try(0, KEY, NODEWORK_RUNNING);
    report(NODE, 1, 1);
    before = book;
    refuse_try(KEY, NODEWORK_NO_ROOM);
    CHECK(test, memcmp(&before, &book, sizeof book) == 0);
}

static void t_only_a_stop_for_the_node_of_the_try_marks_it(ctest_t *test) {
    open_book();
    order(KEY, OTHER_NODE, NODEWORK_STOP);
    order(KEY, NODE, NODEWORK_RUN);
    order(KEY, NODE, NODEWORK_FORGET);
    CHECK_EQ_U64(test, phase_of(KEY), NODEBOOK_ORDERED);
    order(KEY, NODE, NODEWORK_STOP);
    CHECK_EQ_U64(test, phase_of(KEY), NODEBOOK_STOPPING);
    order(KEY, NODE, NODEWORK_STOP);
    CHECK_EQ_U64(test, phase_of(KEY), NODEBOOK_STOPPING);
    list_try(0, KEY, NODEWORK_RUNNING);
    report(NODE, 1, 1);
    CHECK_EQ_U64(test, phase_of(KEY), NODEBOOK_STOPPING_STARTED);
    CHECK_EQ_U64(test, nodebook_room_used(&book, NODE).memory_bytes, MEMORY);
    end_try(KEY, NODEWORK_CAUSE_STOPPED);
    order(KEY, NODE, NODEWORK_STOP);
    CHECK_EQ_U64(test, phase_of(KEY), NODEBOOK_CLOSED);
}

CTEST_SUITE("nodebook_fold",
            {"a_job_is_kept_under_the_number_of_its_record", t_a_job_is_kept_under_the_number_of_its_record},
            {"a_job_waits_while_it_has_no_open_try", t_a_job_waits_while_it_has_no_open_try},
            {"a_full_book_keeps_no_more_jobs", t_a_full_book_keeps_no_more_jobs},
            {"a_placed_try_carries_the_digest_of_its_job", t_a_placed_try_carries_the_digest_of_its_job},
            {"a_try_that_cannot_be_kept_changes_nothing", t_a_try_that_cannot_be_kept_changes_nothing},
            {"a_node_has_32_places_and_the_book_256", t_a_node_has_32_places_and_the_book_256},
            {"a_report_marks_the_tries_of_its_node_as_started", t_a_report_marks_the_tries_of_its_node_as_started},
            {"an_older_report_changes_nothing", t_an_older_report_changes_nothing},
            {"an_ended_try_keeps_its_place_and_no_room_until_the_node_drops_it",
             t_an_ended_try_keeps_its_place_and_no_room_until_the_node_drops_it},
            {"a_start_of_the_head_makes_every_node_suspect", t_a_start_of_the_head_makes_every_node_suspect},
            {"a_job_row_is_free_only_without_try_rows", t_a_job_row_is_free_only_without_try_rows},
            {"the_eighth_try_without_a_result_finishes_the_job", t_the_eighth_try_without_a_result_finishes_the_job},
            {"a_refused_try_frees_its_row_unless_the_node_holds_other_work",
             t_a_refused_try_frees_its_row_unless_the_node_holds_other_work},
            {"a_try_seen_started_cannot_be_closed_as_not_started", t_a_try_seen_started_cannot_be_closed_as_not_started},
            {"only_a_stop_for_the_node_of_the_try_marks_it", t_only_a_stop_for_the_node_of_the_try_marks_it})

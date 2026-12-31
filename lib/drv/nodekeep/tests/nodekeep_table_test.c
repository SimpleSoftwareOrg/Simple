#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/nodekeep/tests/nodekeep_kit.h"

enum { SEQ = 21, SHORT_MS = 10, OTHER_BOOT = 1 };

enum { SPEC = 1, STARTED = 2, OLD_STARTED = 4, END = 8, CLOSED = 16 };

typedef struct table_row {
    uint8_t files;
    nodekeep_box box;
    uint8_t phase;
    uint8_t cause;
} table_row;

static kit bench;

static bool comes_to(uint64_t milliseconds, uint8_t phase, uint8_t cause) {
    return kit_pass(&bench, milliseconds) && kit_shows(&bench, SEQ, phase, cause);
}

static bool order(uint8_t verb) {
    return kit_order(&bench, verb, SEQ);
}

static bool begin(void) {
    return nodekeep_kit_open(&bench) && order(NODEWORK_RUN);
}

static bool lay_files(uint8_t files) {
    world *place = &bench.place;
    const bool spec = (files & SPEC) == 0 || world_write_spec(place, SEQ);
    const bool started = (files & STARTED) == 0 || world_write_started(place, SEQ, place->machine.boot);
    const bool old = (files & OLD_STARTED) == 0 || world_write_started(place, SEQ, OTHER_BOOT);
    const bool end = (files & END) == 0 || world_write_end(place, SEQ, ATTEMPTFILE_CAUSE_EXIT, 3);
    return spec && started && old && end && ((files & CLOSED) == 0 || world_write_closed(place, SEQ));
}

static bool restart_and_run(void) {
    return nodekeep_kit_restart(&bench) && order(NODEWORK_RUN);
}

static bool comes_back(bool reboots, uint8_t phase, uint8_t cause) {
    return (reboots ? kit_reboot(&bench) : nodekeep_kit_restart(&bench)) && comes_to(0, phase, cause);
}

static void lay(ctest_t *test, const table_row *row) {
    world *place = &bench.place;
    CHECK(test, nodekeep_kit_open(&bench));
    place->endless = true;
    place->start_ms = row->box == NODEKEEP_BOX_STARTING ? 100000 : 0;
    if (row->box != NODEKEEP_BOX_GONE) CHECK(test, world_appear(place, SEQ));
    world_advance(place, SHORT_MS);
    if (row->box == NODEKEEP_BOX_ALIVE) CHECK(test, world_erase(place, SEQ, ATTEMPTFILE_STARTED));
    CHECK(test, lay_files(row->files) && nodekeep_kit_restart(&bench) && kit_pass(&bench, SHORT_MS));
}

static void t_files_and_box_decide_after_a_restart(ctest_t *test) {
    static const table_row rows[] = {
        {SPEC, NODEKEEP_BOX_GONE, NODEWORK_ACCEPTED, 0},
        {SPEC, NODEKEEP_BOX_STARTING, NODEWORK_ACCEPTED, 0},
        {SPEC, NODEKEEP_BOX_ALIVE, NODEWORK_ACCEPTED, 0},
        {SPEC | STARTED, NODEKEEP_BOX_ALIVE, NODEWORK_RUNNING, 0},
        {SPEC | STARTED | END, NODEKEEP_BOX_GONE, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT},
        {SPEC | STARTED | END, NODEKEEP_BOX_STARTING, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT},
        {SPEC | STARTED | END, NODEKEEP_BOX_ALIVE, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT},
        {SPEC | OLD_STARTED, NODEKEEP_BOX_GONE, NODEWORK_ENDED, NODEWORK_CAUSE_REBOOT},
        {SPEC | STARTED, NODEKEEP_BOX_GONE, NODEWORK_ENDED, NODEWORK_CAUSE_LOST},
        {0, NODEKEEP_BOX_ALIVE, NODEWORK_RUNNING, 0},
        {SPEC | CLOSED, NODEKEEP_BOX_GONE, 0, 0},
        {SPEC | CLOSED, NODEKEEP_BOX_STARTING, NODEWORK_ACCEPTED, 0},
        {SPEC | STARTED | END | CLOSED, NODEKEEP_BOX_GONE, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT},
        {STARTED | END | CLOSED, NODEKEEP_BOX_GONE, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT},
        {END | CLOSED, NODEKEEP_BOX_GONE, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT},
        {0, NODEKEEP_BOX_GONE, 0, 0},
    };
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        const table_row *row = &rows[index];
        lay(test, row);
        CHECK_EQ_U64(test, kit_seen(&bench, SEQ).phase * 1000u + index, row->phase * 1000u + index);
        CHECK_EQ_U64(test, kit_seen(&bench, SEQ).cause * 1000u + index, row->cause * 1000u + index);
        CHECK_EQ_U64(test, bench.head.count, row->phase == 0 ? 0 : 1);
        CHECK_EQ_U64(test, kit_seen(&bench, SEQ).spec_digest[0], (row->files & SPEC) != 0 && row->phase != 0 ? 1 : 0);
        CHECK(test, bench.place.stops == 0u && bench.refusals == 0u);
        CHECK(test, row->phase != 0 || !world_holds(&bench.place, SEQ, ATTEMPTFILE_SPEC));
    }
}

static void t_an_accepted_try_starts_with_the_next_run_after_a_restart(ctest_t *test) {
    lay(test, &(table_row){.files = SPEC});
    CHECK_EQ_U64(test, kit_begun(&bench, SEQ), 0);
    CHECK(test, kit_order(&bench, NODEWORK_RUN, SEQ) && kit_pass(&bench, SHORT_MS) && kit_shows(&bench, SEQ, NODEWORK_RUNNING, 0));
    lay(test, &(table_row){.files = SPEC});
    CHECK(test, kit_order(&bench, NODEWORK_STOP, SEQ) && kit_refused(&bench, 1, SEQ, NODEWORK_STOPPED));
    CHECK(test, kit_pass(&bench, SHORT_MS) && bench.head.count == 0u && !world_holds(&bench.place, SEQ, ATTEMPTFILE_SPEC));
}

static void t_an_alive_box_is_running_once_started_is_written(ctest_t *test) {
    lay(test, &(table_row){.files = SPEC, .box = NODEKEEP_BOX_ALIVE});
    CHECK(test, kit_pass(&bench, SHORT_MS) && kit_shows(&bench, SEQ, NODEWORK_ACCEPTED, 0));
    CHECK(test, lay_files(STARTED) && kit_pass(&bench, SHORT_MS) && kit_shows(&bench, SEQ, NODEWORK_RUNNING, 0));
}

static void t_a_box_taken_over_starts_no_second_time(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench));
    bench.place.start_ms = 500;
    CHECK(test, order(NODEWORK_RUN) && restart_and_run());
    CHECK(test, kit_pass(&bench, 700) && restart_and_run());
    CHECK(test, kit_pass(&bench, 2000) && restart_and_run());
    CHECK(test, comes_to(2000, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT));
    CHECK_EQ_U64(test, bench.place.starts, 1);
}

static void t_a_box_that_vanishes_ends_as_lost(ctest_t *test) {
    CHECK(test, begin() && kit_pass(&bench, SHORT_MS));
    boxsim_crash(&bench.place.boxes);
    CHECK(test, comes_to(SHORT_MS, NODEWORK_ENDED, NODEWORK_CAUSE_LOST) && world_holds(&bench.place, SEQ, ATTEMPTFILE_END));
    CHECK(test, kit_reboot(&bench) && comes_to(SHORT_MS, NODEWORK_ENDED, NODEWORK_CAUSE_LOST));
}

static void t_a_box_that_vanishes_after_a_stop_ends_as_stopped(ctest_t *test) {
    CHECK(test, begin());
    bench.place.holds_stops = true;
    CHECK(test, kit_pass(&bench, SHORT_MS) && order(NODEWORK_STOP));
    boxsim_crash(&bench.place.boxes);
    CHECK(test, comes_to(SHORT_MS, NODEWORK_ENDED, NODEWORK_CAUSE_STOPPED));
}

static void t_a_box_without_files_that_vanishes_ends_as_lost(ctest_t *test) {
    lay(test, &(table_row){.box = NODEKEEP_BOX_ALIVE});
    CHECK(test, kit_order(&bench, NODEWORK_RUN, SEQ) && kit_shows(&bench, SEQ, NODEWORK_RUNNING, 0));
    boxsim_crash(&bench.place.boxes);
    CHECK(test, kit_pass(&bench, SHORT_MS) && kit_shows(&bench, SEQ, NODEWORK_ENDED, NODEWORK_CAUSE_LOST));
    CHECK(test, kit_order(&bench, NODEWORK_RUN, SEQ) && kit_pass(&bench, SHORT_MS));
    CHECK_EQ_U64(test, kit_begun(&bench, SEQ), 1);
}

static void t_a_box_that_vanishes_before_started_is_accepted(ctest_t *test) {
    lay(test, &(table_row){.files = SPEC, .box = NODEKEEP_BOX_ALIVE});
    CHECK(test, kit_shows(&bench, SEQ, NODEWORK_ACCEPTED, 0));
    boxsim_crash(&bench.place.boxes);
    CHECK(test, comes_to(SHORT_MS, NODEWORK_ACCEPTED, 0) && !world_holds(&bench.place, SEQ, ATTEMPTFILE_END));
    CHECK_EQ_U64(test, bench.place.starts, 0);
    CHECK(test, order(NODEWORK_RUN) && comes_to(SHORT_MS, NODEWORK_RUNNING, 0));
    CHECK_EQ_U64(test, bench.place.starts, 1);
}

static void t_a_box_that_vanishes_before_started_after_a_stop_is_a_no(ctest_t *test) {
    lay(test, &(table_row){.files = SPEC, .box = NODEKEEP_BOX_ALIVE});
    bench.place.holds_stops = true;
    CHECK(test, order(NODEWORK_STOP) && kit_pass(&bench, SHORT_MS) && bench.refusals == 0u);
    boxsim_crash(&bench.place.boxes);
    CHECK(test, comes_to(SHORT_MS, 0, 0) && kit_refused(&bench, 1, SEQ, NODEWORK_STOPPED));
    CHECK(test, world_is_closed(&bench.place, SEQ) && !world_holds(&bench.place, SEQ, ATTEMPTFILE_SPEC));
}

static void t_a_run_after_a_stop_before_started_ends_as_lost_when_its_box_is_lost(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench));
    bench.place.start_ms = 5000;
    bench.place.holds_stops = true;
    CHECK(test, order(NODEWORK_RUN) && comes_to(SHORT_MS, NODEWORK_ACCEPTED, 0) && order(NODEWORK_STOP));
    boxsim_crash(&bench.place.boxes);
    CHECK(test, order(NODEWORK_RUN) && comes_to(5000, NODEWORK_RUNNING, 0) && bench.refusals == 0u);
    boxsim_crash(&bench.place.boxes);
    CHECK(test, comes_to(SHORT_MS, NODEWORK_ENDED, NODEWORK_CAUSE_LOST));
    CHECK_EQ_U64(test, kit_begun(&bench, SEQ), 1);
}

static void t_a_start_over_a_box_that_is_gone_works(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench));
    bench.place.start_ms = 1000;
    CHECK(test, order(NODEWORK_RUN) && comes_to(SHORT_MS, NODEWORK_ACCEPTED, 0));
    boxsim_crash(&bench.place.boxes);
    CHECK(test, comes_to(SHORT_MS, NODEWORK_ACCEPTED, 0) && bench.place.lives[SEQ].leftover);
    CHECK(test, order(NODEWORK_RUN) && comes_to(1000, NODEWORK_RUNNING, 0));
    CHECK_EQ_U64(test, bench.place.starts, 2);
    CHECK_EQ_U64(test, kit_begun(&bench, SEQ), 1);
}

static bool takes_all_room(uint64_t seq) {
    bench.want.demand.memory_bytes = KIT_MEMORY;
    return kit_order(&bench, NODEWORK_RUN, seq);
}

static void t_a_closed_key_gives_its_room_back_without_an_order(ctest_t *test) {
    lay(test, &(table_row){.files = SPEC | CLOSED, .box = NODEKEEP_BOX_STARTING});
    CHECK(test, takes_all_room(SEQ + 1) && kit_refused(&bench, 1, SEQ + 1, NODEWORK_NO_ROOM));
    bench.place.refuses_forget = true;
    boxsim_crash(&bench.place.boxes);
    CHECK(test, comes_to(SHORT_MS, NODEWORK_ACCEPTED, 0) && world_holds(&bench.place, SEQ, ATTEMPTFILE_SPEC));
    bench.place.refuses_forget = false;
    CHECK(test, comes_to(SHORT_MS, 0, 0) && !world_holds(&bench.place, SEQ, ATTEMPTFILE_SPEC));
    CHECK_EQ_U64(test, bench.head.count, 0);
    CHECK(test, takes_all_room(SEQ + 2) && bench.refusals == 1u);
    CHECK_EQ_U64(test, bench.place.starts, 1);
    CHECK_EQ_U64(test, kit_begun(&bench, SEQ), 0);
}

static bool a_late_box_ends_between_two_turns(void) {
    bench.place.refuses_forget = true;
    bench.place.run_ms = 100;
    if (!comes_back(false, NODEWORK_ACCEPTED, 0) || !world_appear(&bench.place, SEQ)) return false;
    world_advance(&bench.place, 900);
    bench.place.refuses_forget = false;
    return bench.place.lives[SEQ].over == 1u;
}

static void t_the_end_of_a_late_box_is_kept_when_its_key_is_closed(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench) && lay_files(SPEC | CLOSED));
    CHECK(test, a_late_box_ends_between_two_turns());
    CHECK(test, comes_to(0, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT) && world_holds(&bench.place, SEQ, ATTEMPTFILE_END));
    CHECK(test, order(NODEWORK_RUN) && comes_to(0, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT));
    CHECK_EQ_U64(test, bench.refusals, 0);
    CHECK(test, order(NODEWORK_FORGET) && comes_to(0, 0, 0));
}

static bool runs_to_its_end(void) {
    return order(NODEWORK_RUN) && comes_to(2000, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT);
}

static void t_files_of_another_cluster_or_epoch_are_left_alone(ctest_t *test) {
    static const char *const names[] = {"c4-e1-a21.spec", "c4-e1-a21.started", "c4-e1-a21.end",
                                        "c3-e2-a21.spec", "c3-e2-a21.started", "c3-e2-a21.end"};
    for (uint32_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, nodekeep_kit_open(&bench) && world_write_text(&bench.place, names[index], "of others"));
        CHECK(test, comes_back(false, 0, 0) && bench.head.count == 0u);
        CHECK(test, runs_to_its_end() && order(NODEWORK_FORGET));
        CHECK(test, comes_back(false, 0, 0) && world_holds_text(&bench.place, names[index], "of others"));
    }
}

static void t_boxes_of_another_cluster_or_epoch_are_left_alone(ctest_t *test) {
    static const attemptfile_key strangers[] = {{SEQ, WORLD_CLUSTER + 1, WORLD_EPOCH}, {SEQ, WORLD_CLUSTER, WORLD_EPOCH + 1}};
    for (uint32_t index = 0; index < sizeof strangers / sizeof strangers[0]; index++) {
        CHECK(test, nodekeep_kit_open(&bench) && kit_pass(&bench, 0));
        bench.place.stranger = strangers[index];
        CHECK(test, kit_pass(&bench, NODEKEEP_REPORT_MS) && bench.head.count == 0u);
        CHECK(test, comes_back(false, 0, 0) && bench.head.count == 0u);
        CHECK(test, runs_to_its_end());
        CHECK_EQ_U64(test, bench.head.count, 1);
        CHECK_EQ_U64(test, bench.place.stops, 0);
    }
}

static nodekeep_box ends_while_asked(void *context, const attemptfile_key *key) {
    world_advance(context, 2000);
    return world_box_state(context, key);
}

static const nodekeep_boxes_ops ends_while_asked_ops = {
    world_box_start, world_box_stop, ends_while_asked, world_box_list, world_box_forget};

static void t_a_box_that_ends_while_it_is_asked_keeps_its_end(ctest_t *test) {
    CHECK(test, begin() && comes_to(SHORT_MS, NODEWORK_RUNNING, 0));
    bench.node.setup.boxes.ops = &ends_while_asked_ops;
    CHECK(test, order(NODEWORK_RUN) && comes_to(0, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT));
}

static void t_each_cause_is_reported_as_the_file_says(ctest_t *test) {
    for (uint8_t cause = NODEWORK_CAUSE_EXIT; cause <= NODEWORK_CAUSE_LOST; cause++) {
        CHECK(test, nodekeep_kit_open(&bench) && world_write_end(&bench.place, SEQ, cause, 0));
        CHECK(test, comes_back(false, NODEWORK_ENDED, cause));
    }
}

static void t_an_end_is_reported_until_it_is_forgotten(ctest_t *test) {
    CHECK(test, begin() && kit_pass(&bench, 2000));
    for (uint32_t round = 0; round < 3u; round++) {
        CHECK(test, comes_to(NODEKEEP_REPORT_MS, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT));
        CHECK(test, comes_back(round == 1u, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT));
    }
    CHECK(test, order(NODEWORK_FORGET) && comes_to(0, 0, 0));
    CHECK(test, comes_back(false, 0, 0));
}

static void t_the_end_of_a_box_that_appeared_after_closed_survives_a_restart(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench));
    bench.place.late_seq = SEQ;
    bench.want.demand.memory_bytes = KIT_MEMORY + 1;
    CHECK(test, kit_order(&bench, NODEWORK_RUN, SEQ) && kit_pass(&bench, 2000));
    CHECK(test, kit_shows(&bench, SEQ, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT) && bench.refusals == 0u);
    CHECK(test, nodekeep_kit_restart(&bench) && kit_pass(&bench, 0) && kit_shows(&bench, SEQ, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT));
}

static void t_a_box_without_spec_that_ends_right_after_a_restart_is_reported(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench) && world_appear(&bench.place, SEQ) && nodekeep_kit_restart(&bench));
    CHECK(test, kit_pass(&bench, 2000) && kit_shows(&bench, SEQ, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT));
}

static void t_a_box_that_nobody_ordered_is_reported_as_running(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench) && kit_pass(&bench, 0));
    bench.place.endless = true;
    CHECK(test, world_appear(&bench.place, SEQ) && comes_to(SHORT_MS, NODEWORK_RUNNING, 0));
    CHECK_EQ_U64(test, kit_seen(&bench, SEQ).spec_digest[0], 0);
    CHECK_EQ_U64(test, bench.place.stops, 0);
}

static void t_a_box_port_that_counts_too_many_is_read_within_the_room(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench) && kit_pass(&bench, 0));
    bench.place.endless = true;
    bench.place.counts_too_many = true;
    CHECK(test, world_appear(&bench.place, SEQ) && comes_to(SHORT_MS, NODEWORK_RUNNING, 0));
    CHECK_EQ_U64(test, bench.head.count, 1);
}

static void t_the_list_is_read_beyond_its_first_page(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench) && world_write_text(&bench.place, "a-note", "not ours"));
    for (uint64_t seq = 1; seq <= NODEWORK_TRIES_MOST; seq++) CHECK(test, kit_order(&bench, NODEWORK_RUN, seq));
    CHECK(test, kit_pass(&bench, 2000) && kit_reboot(&bench) && kit_pass(&bench, 0));
    CHECK_EQ_U64(test, bench.head.count, NODEWORK_TRIES_MOST);
    CHECK_EQ_U64(test, kit_seen(&bench, NODEWORK_TRIES_MOST).phase, NODEWORK_ENDED);
}

static void t_a_damaged_file_keeps_the_node_from_starting(ctest_t *test) {
    static const char *const names[] = {"c3-e1-a21.spec", "c3-e1-a21.started", "c3-e1-a21.end", "closed", "starts"};
    for (uint32_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, nodekeep_kit_open(&bench) && world_write_text(&bench.place, names[index], "damaged"));
        CHECK(test, !nodekeep_kit_restart(&bench) && !kit_pass(&bench, SHORT_MS));
        CHECK_EQ_U64(test, bench.reports, 0);
    }
}

static void t_a_record_under_the_name_of_another_try_is_damaged(ctest_t *test) {
    for (attemptfile_kind kind = ATTEMPTFILE_SPEC; kind <= ATTEMPTFILE_END; kind++) {
        CHECK(test, nodekeep_kit_open(&bench) && world_write_under(&bench.place, SEQ, kind, SEQ + 1) && !nodekeep_kit_restart(&bench));
    }
}

static void t_a_node_that_cannot_write_stops_itself(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench) && kit_pass(&bench, 0));
    CHECK(test, simfs_fault(&bench.place.machine.disk, &(simfs_fault_t){SIMFS_FAULT_FSYNC_IO, 1}));
    CHECK(test, !order(NODEWORK_STOP) && !kit_order(&bench, NODEWORK_RUN, SEQ + 1) && !kit_pass(&bench, NODEKEEP_REPORT_MS));
    CHECK_EQ_U64(test, bench.reports, 1);
    CHECK_EQ_U64(test, bench.beats, 1);
    CHECK_EQ_U64(test, bench.refusals + bench.place.starts, 0);
    CHECK(test, nodekeep_kit_restart(&bench) && order(NODEWORK_STOP) && kit_refused(&bench, 1, SEQ, NODEWORK_STOPPED));
}

CTEST_SUITE("nodekeep_table",
            {"files_and_box_decide_after_a_restart", t_files_and_box_decide_after_a_restart},
            {"an_accepted_try_starts_with_the_next_run_after_a_restart", t_an_accepted_try_starts_with_the_next_run_after_a_restart},
            {"an_alive_box_is_running_once_started_is_written", t_an_alive_box_is_running_once_started_is_written},
            {"a_box_taken_over_starts_no_second_time", t_a_box_taken_over_starts_no_second_time},
            {"a_box_that_vanishes_ends_as_lost", t_a_box_that_vanishes_ends_as_lost},
            {"a_box_that_vanishes_after_a_stop_ends_as_stopped", t_a_box_that_vanishes_after_a_stop_ends_as_stopped},
            {"a_box_without_files_that_vanishes_ends_as_lost", t_a_box_without_files_that_vanishes_ends_as_lost},
            {"a_box_that_vanishes_before_started_is_accepted", t_a_box_that_vanishes_before_started_is_accepted},
            {"a_box_that_vanishes_before_started_after_a_stop_is_a_no", t_a_box_that_vanishes_before_started_after_a_stop_is_a_no},
            {"a_run_after_a_stop_before_started_ends_as_lost_with_its_box",
             t_a_run_after_a_stop_before_started_ends_as_lost_when_its_box_is_lost},
            {"a_start_over_a_box_that_is_gone_works", t_a_start_over_a_box_that_is_gone_works},
            {"a_closed_key_gives_its_room_back_without_an_order", t_a_closed_key_gives_its_room_back_without_an_order},
            {"the_end_of_a_late_box_is_kept_when_its_key_is_closed", t_the_end_of_a_late_box_is_kept_when_its_key_is_closed},
            {"files_of_another_cluster_or_epoch_are_left_alone", t_files_of_another_cluster_or_epoch_are_left_alone},
            {"boxes_of_another_cluster_or_epoch_are_left_alone", t_boxes_of_another_cluster_or_epoch_are_left_alone},
            {"a_box_that_ends_while_it_is_asked_keeps_its_end", t_a_box_that_ends_while_it_is_asked_keeps_its_end},
            {"each_cause_is_reported_as_the_file_says", t_each_cause_is_reported_as_the_file_says},
            {"an_end_is_reported_until_it_is_forgotten", t_an_end_is_reported_until_it_is_forgotten},
            {"the_end_of_a_box_that_appeared_after_closed_survives_a_restart", t_the_end_of_a_box_that_appeared_after_closed_survives_a_restart},
            {"a_box_without_spec_that_ends_right_after_a_restart_is_reported",
             t_a_box_without_spec_that_ends_right_after_a_restart_is_reported},
            {"a_box_that_nobody_ordered_is_reported_as_running", t_a_box_that_nobody_ordered_is_reported_as_running},
            {"a_box_port_that_counts_too_many_is_read_within_the_room", t_a_box_port_that_counts_too_many_is_read_within_the_room},
            {"the_list_is_read_beyond_its_first_page", t_the_list_is_read_beyond_its_first_page},
            {"a_damaged_file_keeps_the_node_from_starting", t_a_damaged_file_keeps_the_node_from_starting},
            {"a_record_under_the_name_of_another_try_is_damaged", t_a_record_under_the_name_of_another_try_is_damaged},
            {"a_node_that_cannot_write_stops_itself", t_a_node_that_cannot_write_stops_itself})

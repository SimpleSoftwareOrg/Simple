#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/exports/tests/desk.h"

enum { STREAM = 90, LEN = 300, EXPORT_STEPS = 10, ANSWERED_AFTER = 8, DROP_STEPS = 2 };

static void expect_clean_start(ctest_t *test) {
    desk_census census;
    CHECK(test, desk_restart());
    census = desk_count();
    CHECK_EQ_U64(test, census.files + census.stagings + census.unsound, 0);
    CHECK(test, desk_run());
    CHECK_EQ_U64(test, desk.waiting, 0);
    CHECK_EQ_U64(test, desk.usable, 0);
    CHECK(test, desk_export(STREAM + 1, DESK_CASE));
    CHECK_EQ_U64(test, desk.last.outcome, EXPORT_OK);
    CHECK(test, desk_holds(desk.last.hash, DESK_CASE, LEN));
}

static uint64_t clean_steps(ctest_t *test) {
    uint64_t before;
    desk_reset();
    CHECK(test, desk_start());
    before = simfs_steps(&desk_files);
    CHECK(test, desk_export(STREAM, DESK_CASE));
    CHECK_EQ_U64(test, desk.last.outcome, EXPORT_OK);
    return simfs_steps(&desk_files) - before;
}

static void die_at(ctest_t *test, uint64_t point) {
    uint8_t wanted = point > ANSWERED_AFTER ? EXPORT_OK : EXPORT_DISK;
    desk_reset();
    CHECK(test, desk_start());
    CHECK(test, desk_fault(SIMFS_FAULT_DIE, point));
    CHECK(test, desk_export(STREAM, DESK_CASE));
    CHECK_EQ_U64(test, desk.waiting, 0);
    CHECK_EQ_U64(test, desk.last.outcome, wanted);
    (void)simfs_revive(&desk_files);
    CHECK_EQ_U64(test, desk_count().unsound, 0);
    if (wanted == EXPORT_OK) CHECK(test, desk_holds(desk.last.hash, DESK_CASE, LEN));
    expect_clean_start(test);
}

static void t_a_crash_at_every_step_is_answered_truthfully(ctest_t *test) {
    CHECK_EQ_U64(test, clean_steps(test), EXPORT_STEPS);
    for (uint64_t point = 1; point <= EXPORT_STEPS + 1; point++) die_at(test, point);
}

static void t_a_stop_before_the_request_is_taken_ends_it_as_unknown(ctest_t *test) {
    desk_ask ask = {.stream = STREAM, .case_id = DESK_CASE};
    desk_reset();
    CHECK(test, desk_start());
    ask.starts = evhost_starts(&desk_host);
    desk_driver.ready = false;
    CHECK(test, desk_push(&ask));
    (void)desk_run();
    expect_clean_start(test);
    CHECK_EQ_U64(test, desk_made, 1);
}

static void t_a_stop_before_the_answer_is_saved_ends_it_as_unknown(ctest_t *test) {
    desk_reset();
    CHECK(test, desk_start());
    CHECK(test, desk_write(STREAM));
    CHECK_EQ_U64(test, desk_queued(), 1);
    CHECK_EQ_U64(test, desk_count().files, 1);
    expect_clean_start(test);
    CHECK_EQ_U64(test, desk.written, 1);
}

static void t_a_restart_expires_what_was_written(ctest_t *test) {
    desk_reset();
    CHECK(test, desk_start());
    CHECK(test, desk_export(STREAM, DESK_CASE));
    CHECK_EQ_U64(test, desk.usable, 1);
    expect_clean_start(test);
    CHECK_EQ_U64(test, desk.expired, 1);
}

static void t_a_crash_in_a_drop_is_finished_by_the_restart(ctest_t *test) {
    for (uint64_t point = 1; point <= DROP_STEPS + 1; point++) {
        uint8_t hash[EXPORT_HASH_BYTES];
        desk_reset();
        CHECK(test, desk_start());
        CHECK(test, desk_export(STREAM, DESK_CASE));
        desk_hash(DESK_CASE, LEN, hash);
        CHECK(test, desk_fault(SIMFS_FAULT_DIE, point));
        CHECK(test, desk_erase(hash));
        expect_clean_start(test);
    }
}

CTEST_SUITE("exports_crash",
            {"a_crash_at_every_step_is_answered_truthfully", t_a_crash_at_every_step_is_answered_truthfully},
            {"a_stop_before_the_request_is_taken_ends_it_as_unknown", t_a_stop_before_the_request_is_taken_ends_it_as_unknown},
            {"a_stop_before_the_answer_is_saved_ends_it_as_unknown", t_a_stop_before_the_answer_is_saved_ends_it_as_unknown},
            {"a_restart_expires_what_was_written", t_a_restart_expires_what_was_written},
            {"a_crash_in_a_drop_is_finished_by_the_restart", t_a_crash_in_a_drop_is_finished_by_the_restart})

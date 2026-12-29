#include "ctest/ctest.h"
#include "lib/sim/placesim/tests/placesim_moving_kit.h"

enum { LINK = 1000, SIZE = 5000, SMALL = 4000, KEEP_S = 60, LONG_S = 600, ROOM = 10000, SIZE_BYTES = 5120000 };

static placesim_result g_result;

static placesim_machine *begin(uint32_t keep_s) {
    placesim_machine *machine;
    (void)placesim_moving_begin();
    machine = placesim_moving_machine((placesim_pace){.link_kib_per_s = LINK, .keep_s = keep_s});
    placesim_moving_set(SIZE);
    return machine;
}

static void ends_are(ctest_t *test, const uint64_t *ended_ms, uint64_t moved_bytes) {
    CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_OK);
    for (uint32_t job = 0; job < placesim_kit_plan()->job_count; job++) CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[job], ended_ms[job]);
    CHECK_EQ_U64(test, placesim_moving_loads()->moved_bytes[0], moved_bytes);
}

static void two_jobs(uint32_t keep_s, uint64_t second_ms) {
    begin(keep_s);
    (void)placesim_moving_job(0, 1, 0);
    (void)placesim_moving_job(second_ms, 1, 0);
}

static void second_ends(ctest_t *test, uint64_t end_ms, uint64_t moved_bytes) {
    const uint64_t ended_ms[] = {6000, end_ms};
    ends_are(test, ended_ms, moved_bytes);
}

static void t_the_first_job_brings_its_files_before_it_runs(ctest_t *test) {
    static const uint64_t ended_ms[] = {6000};
    begin(0);
    (void)placesim_moving_job(0, 1, 0);
    ends_are(test, ended_ms, SIZE_BYTES);
    CHECK_EQ_U64(test, g_result.longest_wait_ms, 0);
}

static void t_the_second_job_with_the_same_files_does_not_wait_for_them(ctest_t *test) {
    two_jobs(KEEP_S, 7000);
    second_ends(test, 8000, SIZE_BYTES);
    two_jobs(0, 5500);
    second_ends(test, 6500, SIZE_BYTES);
}

static void t_a_job_waits_for_files_that_are_already_on_their_way(ctest_t *test) {
    two_jobs(0, 2000);
    second_ends(test, 6000, SIZE_BYTES);
}

static void t_files_stay_until_exactly_their_time_is_over(ctest_t *test) {
    two_jobs(KEEP_S, 65999);
    second_ends(test, 66999, SIZE_BYTES);
    two_jobs(KEEP_S, 66000);
    second_ends(test, 72000, 2 * SIZE_BYTES);
    two_jobs(0, 6000);
    second_ends(test, 12000, 2 * SIZE_BYTES);
}

static void t_each_use_starts_the_time_anew(ctest_t *test) {
    static const uint64_t ended_ms[] = {6000, 61000, 121000};
    begin(KEEP_S);
    for (uint32_t index = 0; index < 3; index++) (void)placesim_moving_job((uint64_t)index * 60000, 1, 0);
    ends_are(test, ended_ms, SIZE_BYTES);
}

static void t_two_moves_share_the_link(ctest_t *test) {
    static const uint64_t ended_ms[] = {11000, 11000};
    begin(0);
    placesim_moving_set(SIZE);
    (void)placesim_moving_job(0, 1, 0);
    (void)placesim_moving_job(0, 2, 0);
    ends_are(test, ended_ms, 2 * SIZE_BYTES);
}

static void t_a_move_slows_a_job_that_uses_the_link(ctest_t *test) {
    static const uint64_t ended_ms[] = {2000, 3000};
    begin(0);
    placesim_moving_set(LINK);
    placesim_moving_job(0, 0, 0)->network_kib = LINK;
    (void)placesim_moving_job(0, 2, 0);
    ends_are(test, ended_ms, 1024000);
    CHECK_EQ_U64(test, placesim_moving_loads()->disk_lost_ms, 0);
}

static void t_an_empty_set_and_a_link_without_limit_take_no_time(ctest_t *test) {
    static const uint64_t ended_ms[] = {1000};
    begin(0);
    placesim_moving_set(0);
    (void)placesim_moving_job(0, 2, 0);
    ends_are(test, ended_ms, 0);
    (void)placesim_moving_begin();
    (void)placesim_moving_machine((placesim_pace){0});
    placesim_moving_set(SIZE);
    (void)placesim_moving_job(0, 1, 0);
    ends_are(test, ended_ms, SIZE_BYTES);
}

static void room_for(uint32_t claim_kib, uint32_t held_s) {
    placesim_machine *machine = begin(LONG_S);
    machine->size.space_kib = ROOM;
    machine->held_s = held_s;
    placesim_moving_job(0, 1, 0)->space_kib = held_s == 0 ? 0 : 10;
    placesim_moving_job(7000, 0, 0)->space_kib = claim_kib;
    placesim_moving_job(9000, 1, 0)->space_kib = 10;
}

static void third_ends(ctest_t *test, uint64_t end_ms, uint64_t moved_bytes) {
    const uint64_t ended_ms[] = {6000, 8000, end_ms};
    ends_are(test, ended_ms, moved_bytes);
}

static void t_files_leave_when_their_space_is_needed(ctest_t *test) {
    room_for(SIZE, 0);
    third_ends(test, 10000, SIZE_BYTES);
    room_for(SIZE + 1, 0);
    third_ends(test, 15000, 2 * SIZE_BYTES);
    room_for(SIZE, 100);
    third_ends(test, 15000, 2 * SIZE_BYTES);
}

static void t_held_space_whose_time_is_over_drives_no_files_out(ctest_t *test) {
    static const uint64_t ended_ms[] = {1000, 14000, 16000};
    placesim_machine *machine = begin(LONG_S);
    machine->size.space_kib = ROOM;
    machine->held_s = 5;
    placesim_moving_job(0, 0, 0)->space_kib = 6000;
    placesim_moving_job(0, 1, 0)->run_ms = 9000;
    (void)placesim_moving_job(15000, 1, 0);
    ends_are(test, ended_ms, SIZE_BYTES);
}

static void t_without_a_held_time_an_ended_job_drives_no_files_out(ctest_t *test) {
    static const uint64_t ended_ms[] = {6000, 8000};
    begin(LONG_S)->size.space_kib = ROOM;
    placesim_moving_job(0, 1, 0)->space_kib = 6000;
    (void)placesim_moving_job(7000, 1, 0);
    ends_are(test, ended_ms, SIZE_BYTES);
}

static void t_the_files_used_longest_ago_leave_first(ctest_t *test) {
    static const uint64_t ended_ms[] = {5000, 10000, 13000, 15000, 25000};
    (void)placesim_moving_begin();
    placesim_moving_machine((placesim_pace){.link_kib_per_s = LINK, .keep_s = LONG_S})->size.space_kib = ROOM;
    placesim_moving_set(SMALL);
    placesim_moving_set(SMALL);
    (void)placesim_moving_job(0, 1, 0);
    (void)placesim_moving_job(5000, 2, 0);
    placesim_moving_job(12000, 0, 0)->space_kib = 3000;
    (void)placesim_moving_job(14000, 2, 0);
    (void)placesim_moving_job(20000, 1, 0);
    ends_are(test, ended_ms, 12288000);
}

static void t_files_in_use_never_leave(ctest_t *test) {
    static const uint64_t ended_ms[] = {14000, 7000, 9000};
    begin(0)->size.space_kib = ROOM;
    placesim_moving_job(0, 1, 0)->run_ms = 9000;
    placesim_moving_job(6000, 0, 0)->space_kib = 9000;
    (void)placesim_moving_job(8000, 1, 0);
    ends_are(test, ended_ms, SIZE_BYTES);
}

static void stopped_job(ctest_t *test, uint32_t keep_s, uint64_t end_ms, uint64_t moved_bytes) {
    const uint64_t ended_ms[] = {end_ms};
    begin(keep_s);
    placesim_kit_plan()->prognosis.expect = placesim_kit_expect_100;
    placesim_moving_job(0, 1, 0)->memory_kib = 150;
    ends_are(test, ended_ms, moved_bytes);
    CHECK_EQ_U64(test, g_result.stopped, 1);
}

static void t_a_stopped_job_finds_its_files_again(ctest_t *test) {
    stopped_job(test, KEEP_S, 6500, SIZE_BYTES);
    stopped_job(test, 0, 11500, 2 * SIZE_BYTES);
}

static void t_a_job_that_waits_for_files_uses_no_core(ctest_t *test) {
    static const uint64_t ended_ms[] = {6047, 6047};
    demand *truth;
    begin(0)->size.processor_milli = 1000;
    placesim_moving_job(0, 1, 0)->processor_ms = 400;
    truth = placesim_moving_job(0, 0, 0);
    truth->run_ms = 6000;
    truth->processor_ms = 4000;
    ends_are(test, ended_ms, SIZE_BYTES);
    CHECK_EQ_U64(test, g_result.processor_permille, 723);
}

CTEST_SUITE("placesim_files",
            {"the_first_job_brings_its_files_before_it_runs", t_the_first_job_brings_its_files_before_it_runs},
            {"the_second_job_with_the_same_files_does_not_wait_for_them", t_the_second_job_with_the_same_files_does_not_wait_for_them},
            {"a_job_waits_for_files_that_are_already_on_their_way", t_a_job_waits_for_files_that_are_already_on_their_way},
            {"files_stay_until_exactly_their_time_is_over", t_files_stay_until_exactly_their_time_is_over},
            {"each_use_starts_the_time_anew", t_each_use_starts_the_time_anew},
            {"two_moves_share_the_link", t_two_moves_share_the_link},
            {"a_move_slows_a_job_that_uses_the_link", t_a_move_slows_a_job_that_uses_the_link},
            {"an_empty_set_and_a_link_without_limit_take_no_time", t_an_empty_set_and_a_link_without_limit_take_no_time},
            {"files_leave_when_their_space_is_needed", t_files_leave_when_their_space_is_needed},
            {"held_space_whose_time_is_over_drives_no_files_out", t_held_space_whose_time_is_over_drives_no_files_out},
            {"without_a_held_time_an_ended_job_drives_no_files_out", t_without_a_held_time_an_ended_job_drives_no_files_out},
            {"the_files_used_longest_ago_leave_first", t_the_files_used_longest_ago_leave_first},
            {"files_in_use_never_leave", t_files_in_use_never_leave},
            {"a_stopped_job_finds_its_files_again", t_a_stopped_job_finds_its_files_again},
            {"a_job_that_waits_for_files_uses_no_core", t_a_job_that_waits_for_files_uses_no_core})

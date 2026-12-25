#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/straywork/straylook.h"
#include "tools/lake/straywork/tests/straykit.h"

static const int64_t test_start = INT64_C(1767225600000);
static const char test_group[] = "/user/shell";
static straylook test_look;
static straylist test_list;
static straylook_row test_ended_row;
static uint32_t test_ended;
static int64_t test_turn;
static straylook_result test_result;

static void straylook_test_ended(void *ctx, const straylook_row *row) {
    (void)ctx;
    test_ended_row = *row;
    test_ended++;
}

static bool straylook_test_no_list(void *ctx, uint32_t *into, uint32_t capacity, uint32_t *count) {
    (void)straykit_processes(ctx, into, capacity, count);
    *count = 0;
    return false;
}

static void straylook_test_begin(void) {
    straykit_clear();
    memset(&test_look, 0, sizeof test_look);
    (void)straylist_read(&test_list, core_str_from_cstr("cc1,ld,pytest"), core_str_from_cstr("/work/box"));
    test_look.list = &test_list;
    test_look.processes = straykit_processes;
    test_look.ended = straylook_test_ended;
    test_look.reader.ops = &straykit_reading;
    test_ended = 0;
    test_turn = 0;
}

static bool straylook_test_take(void) {
    test_turn++;
    return straylook_take(&test_look, test_start + test_turn * 1000, &test_result);
}

static void straylook_test_put(uint32_t process, const char *name, uint64_t ticks) {
    straykit_put(process, name, test_group)->ticks = ticks;
}

static void straylook_test_is(ctest_t *test, uint32_t begun, uint64_t stray_ticks, uint32_t ended) {
    CHECK(test, straylook_test_take());
    CHECK_EQ_U64(test, test_result.begun, begun);
    CHECK_EQ_U64(test, test_result.stray_ticks, stray_ticks);
    CHECK_EQ_U64(test, test_ended, ended);
}

static void t_a_compiler_outside_is_found_and_one_inside_is_not(ctest_t *test) {
    const straylook_row *row = &test_look.row[0];
    straylook_test_begin();
    straykit_put(100, "cc1", test_group)->peak_kib = 5000;
    (void)straykit_put(101, "cc1", "/work/box/job");
    (void)straykit_put(102, "bash", test_group);
    straylook_test_is(test, 1, 0, 0);
    CHECK_EQ_U64(test, test_result.running, 1);
    CHECK_EQ_U64(test, row->process, 100);
    CHECK_EQ_U64(test, row->name, 0);
    CHECK_EQ_U64(test, row->peak_kib, 5000);
    CHECK_EQ_MEM(test, row->group, row->group_bytes, test_group, sizeof test_group - 1u);
}

static void t_only_growth_counts(ctest_t *test) {
    straylook_test_begin();
    straylook_test_put(100, "cc1", 500);
    straylook_test_is(test, 1, 0, 0);
    CHECK_EQ_U64(test, test_result.all_ticks, 0);
    straylook_test_put(100, "cc1", 530);
    straylook_test_put(200, "ld", 7);
    straykit_busy(1600);
    straylook_test_is(test, 1, 37, 0);
    CHECK_EQ_U64(test, test_result.all_ticks, 600);
    CHECK_EQ_U64(test, test_result.running, 2);
    straykit_busy(1500);
    straylook_test_put(100, "cc1", 520);
    straylook_test_is(test, 0, 0, 0);
    CHECK_EQ_U64(test, test_result.all_ticks, 0);
}

static void t_the_first_look_counts_nothing_at_any_time(ctest_t *test) {
    straylook_test_begin();
    straylook_test_put(100, "cc1", 500);
    CHECK(test, straylook_take(&test_look, 1000, &test_result));
    CHECK_EQ_U64(test, test_result.begun, 1);
    CHECK_EQ_U64(test, test_result.stray_ticks, 0);
    CHECK_EQ_U64(test, test_result.all_ticks, 0);
}

static void t_a_program_that_changes_its_name_is_found(ctest_t *test) {
    straylook_test_begin();
    straylook_test_is(test, 0, 0, 0);
    straylook_test_put(103, "sh", 2);
    straylook_test_is(test, 0, 0, 0);
    straylook_test_put(103, "cc1", 9);
    straylook_test_is(test, 1, 9, 0);
}

static void t_an_old_program_is_looked_at_every_16_looks(ctest_t *test) {
    straylook_test_begin();
    straylook_test_put(160, "bash", 40);
    straylook_test_is(test, 0, 0, 0);
    for (uint64_t turn = 2; turn < 16u; turn++) {
        straylook_test_put(160, "cc1", 40u + turn);
        straylook_test_is(test, 0, 0, 0);
    }
    straylook_test_put(160, "cc1", 56);
    straylook_test_is(test, 1, 0, 0);
    straylook_test_put(160, "cc1", 57);
    straylook_test_is(test, 0, 1, 0);
}

static void t_a_process_that_vanishes_while_read_is_no_error(ctest_t *test) {
    static const char *const files[] = {"stat", "cgroup", "status"};
    for (uint32_t index = 0; index < 3u; index++) {
        uint32_t found = index == 2u ? 1u : 0u;
        straylook_test_begin();
        straylook_test_is(test, 0, 0, 0);
        straylook_test_put(100, "cc1", 5);
        straykit_find(100)->vanish = files[index];
        straykit_find(100)->peak_kib = 5000;
        straylook_test_is(test, found, found * 5u, 0);
        straylook_test_is(test, 0, 0, found);
    }
    CHECK_EQ_U64(test, test_ended_row.peak_kib, 0);
    CHECK_EQ_I64(test, test_ended_row.first_ms, test_start + 2000);
    CHECK_EQ_I64(test, test_ended_row.last_ms, test_start + 2000);
}

static void t_a_number_used_again_is_another_stray(ctest_t *test) {
    straylook_test_begin();
    straylook_test_put(100, "cc1", 40);
    straylook_test_is(test, 1, 0, 0);
    straylook_test_put(100, "cc1", 3);
    straykit_find(100)->start = 90;
    straylook_test_is(test, 1, 3, 1);
    CHECK_EQ_U64(test, test_result.running, 1);
}

static void t_another_name_is_another_stray(ctest_t *test) {
    straylook_test_begin();
    straylook_test_put(100, "cc1", 40);
    straylook_test_is(test, 1, 0, 0);
    straylook_test_put(100, "ld", 45);
    straylook_test_is(test, 1, 5, 1);
    straylook_test_put(100, "bash", 45);
    straylook_test_is(test, 0, 0, 2);
    CHECK_EQ_U64(test, test_result.running, 0);
}

static void t_a_stray_ends_when_it_is_booked_or_ends(ctest_t *test) {
    for (uint32_t turn = 0; turn < 2u; turn++) {
        straylook_test_begin();
        straylook_test_put(100, "cc1", 40);
        straylook_test_is(test, 1, 0, 0);
        straylook_test_put(100, "cc1", 45);
        if (turn == 0u) {
            straykit_find(100)->group = "/work/box/a";
        } else {
            straykit_find(100)->state = 'Z';
        }
        straylook_test_is(test, 0, 0, 1);
        CHECK_EQ_U64(test, test_result.running, 0);
        CHECK_EQ_U64(test, test_ended_row.ticks, 40);
    }
}

static void t_strays_that_end_together_all_end(ctest_t *test) {
    straylook_test_begin();
    for (uint32_t process = 100; process < 104u; process++) {
        straylook_test_put(process, "cc1", 1);
    }
    straylook_test_is(test, 4, 0, 0);
    straykit_drop(100);
    straykit_drop(101);
    straykit_drop(103);
    straylook_test_is(test, 0, 0, 3);
    CHECK_EQ_U64(test, test_look.row[0].process, 102);
    straylook_end(&test_look);
    CHECK_EQ_U64(test, test_ended, 4);
}

static void t_the_table_of_strays_has_an_end(ctest_t *test) {
    straylook_test_begin();
    for (uint32_t process = 1000; process <= 1000u + STRAYLOOK_STRAYS_MAX; process++) {
        straylook_test_put(process, "cc1", 1);
    }
    straylook_test_is(test, STRAYLOOK_STRAYS_MAX, 0, 0);
    CHECK_EQ_U64(test, test_result.running, STRAYLOOK_STRAYS_MAX);
}

static void t_a_look_that_sees_only_a_part_does_not_count(ctest_t *test) {
    straylook_test_begin();
    straylook_test_put(100, "cc1", 5);
    CHECK(test, straylook_test_take());
    straykit_drop(1);
    straykit_busy(1300);
    CHECK(test, !straylook_test_take());
    (void)straykit_put(1, "init", "/init.scope");
    straykit_busy(1500);
    test_look.processes = straylook_test_no_list;
    CHECK(test, !straylook_test_take());
    test_look.processes = straykit_processes;
    straykit_busy(1600);
    straylook_test_is(test, 0, 0, 0);
    CHECK_EQ_U64(test, test_result.all_ticks, 600);
    CHECK_EQ_U64(test, test_result.running, 1);
}

static void t_time_used_in_a_gap_is_left_out(ctest_t *test) {
    static const uint64_t busy[] = {1600, 1700, 1800, 1900};
    static const uint64_t strays[] = {0, 3, 3, 3 + 20};
    straylook_test_begin();
    straylook_test_put(100, "cc1", 500);
    straylook_test_put(101, "sh", 1);
    straylook_test_is(test, 1, 0, 0);
    test_turn += 10;
    for (uint32_t turn = 0; turn < 4u; turn++) {
        straykit_busy(busy[turn]);
        straylook_test_put(100, "cc1", 900u + 3u * turn);
        straylook_test_put(200, turn == 0u ? "sh" : "ld", 700);
        if (turn == 3u) {
            straylook_test_put(300, "ld", 20);
        }
        straylook_test_is(test, turn == 1u || turn == 3u ? 1u : 0u, strays[turn], 0);
        CHECK_EQ_U64(test, test_result.all_ticks, turn == 0u ? 0u : 100u);
    }
}

static void t_a_quiet_machine_is_read_only_in_part(ctest_t *test) {
    static const uint32_t quiet[] = {42, 45, 48, 51};
    static const uint32_t with_a_new_one[] = {42, 46, 50, 54, 58, 62};
    straylook_test_begin();
    for (uint32_t process = 101; process <= 140u; process++) {
        straylook_test_put(process, "bash", 1);
    }
    for (uint32_t turn = 0; turn < 4u; turn++) {
        CHECK(test, straylook_test_take());
        CHECK_EQ_U64(test, straykit_reads(), quiet[turn]);
    }
    straylook_test_begin();
    for (uint32_t process = 101; process <= 140u; process++) {
        straylook_test_put(process, "bash", 1);
    }
    for (uint32_t turn = 0; turn < 6u; turn++) {
        CHECK(test, straylook_test_take());
        CHECK_EQ_U64(test, straykit_reads(), with_a_new_one[turn]);
        straylook_test_put(200, "bash", 1);
    }
}

static void t_a_group_is_written_plain(ctest_t *test) {
    static char group[301];
    memset(group, 'g', sizeof group - 1u);
    group[0] = '/';
    straylook_test_begin();
    (void)straykit_put(100, "cc1", "/a,b \"c\x7f\xc3");
    (void)straykit_put(101, "cc1", group);
    straylook_test_is(test, 2, 0, 0);
    CHECK_EQ_MEM(test, test_look.row[0].group, test_look.row[0].group_bytes, "/a_b__c__", 9);
    CHECK_EQ_MEM(test, test_look.row[1].group, test_look.row[1].group_bytes, group, STRAYLOOK_GROUP_BYTES);
}

CTEST_SUITE("straylook",
            {"a_compiler_outside_is_found_and_one_inside_is_not", t_a_compiler_outside_is_found_and_one_inside_is_not},
            {"only_growth_counts", t_only_growth_counts},
            {"the_first_look_counts_nothing_at_any_time", t_the_first_look_counts_nothing_at_any_time},
            {"a_program_that_changes_its_name_is_found", t_a_program_that_changes_its_name_is_found},
            {"an_old_program_is_looked_at_every_16_looks", t_an_old_program_is_looked_at_every_16_looks},
            {"a_process_that_vanishes_while_read_is_no_error", t_a_process_that_vanishes_while_read_is_no_error},
            {"a_number_used_again_is_another_stray", t_a_number_used_again_is_another_stray},
            {"another_name_is_another_stray", t_another_name_is_another_stray},
            {"a_stray_ends_when_it_is_booked_or_ends", t_a_stray_ends_when_it_is_booked_or_ends},
            {"strays_that_end_together_all_end", t_strays_that_end_together_all_end},
            {"the_table_of_strays_has_an_end", t_the_table_of_strays_has_an_end},
            {"a_look_that_sees_only_a_part_does_not_count", t_a_look_that_sees_only_a_part_does_not_count},
            {"time_used_in_a_gap_is_left_out", t_time_used_in_a_gap_is_left_out},
            {"a_quiet_machine_is_read_only_in_part", t_a_quiet_machine_is_read_only_in_part},
            {"a_group_is_written_plain", t_a_group_is_written_plain})

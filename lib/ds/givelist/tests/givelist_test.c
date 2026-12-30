#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/givelist/givelist.h"

enum { ROWS = 16, SIZE = 100, VALUES = 6, RUNS = 10000, FEWEST = 1900, MOST = 2100, SEEDS = 4, SHOWN = 20, RUN_GETS = 1, RUN_CONTROL = 2 };

static const char *const g_bell = "lib/ds/bell";
static const char *const g_door = "apps/door";
static const char *const g_error = "bell.red";

static givelist_record g_rows[ROWS];
static givelist_book g_book = {.records = g_rows};
static core_str_t g_folders[2];

static givelist_record *put(uint64_t number, const char *key, givelist_kind kind, givelist_origin origin) {
    givelist_record *record = &g_rows[g_book.count++];
    *record = (givelist_record){
        .key = core_str_from_cstr(key), .number = number, .size = SIZE, .kind = kind, .state = GIVELIST_CHECKED, .origin = origin};
    return record;
}

static givelist_record *decision(uint64_t number, const char *key) {
    return put(number, key, GIVELIST_DECISION, GIVELIST_OWNER);
}

static givelist_record *cure(uint64_t number, const char *key) {
    return put(number, key, GIVELIST_CURE, GIVELIST_FACTORY);
}

static givelist_moment moment_of(givelist_when when) {
    g_folders[0] = core_str_from_cstr(g_bell);
    g_folders[1] = core_str_from_cstr(g_door);
    return (givelist_moment){
        .folders = g_folders, .error = core_str_from_cstr(g_error), .run = RUN_GETS, .folder_count = 2, .when = when};
}

static uint32_t gives(ctest_t *test, const givelist_moment *moment, const uint64_t *numbers, uint32_t count) {
    givelist_answer answer = givelist_choose(&g_book, moment);
    CHECK_EQ_U64(test, answer.group, GIVELIST_GETS);
    CHECK_EQ_U64(test, answer.count, count);
    for (uint32_t index = 0; index < count; index++) CHECK_EQ_U64(test, answer.numbers[index], numbers[index]);
    return answer.bytes;
}

static void gives_one(ctest_t *test, givelist_when when, uint64_t number, uint32_t bytes) {
    givelist_moment moment = moment_of(when);
    CHECK_EQ_U64(test, gives(test, &moment, &number, 1), bytes);
}

static void gives_nothing(ctest_t *test, givelist_when when) {
    givelist_moment moment = moment_of(when);
    CHECK_EQ_U64(test, gives(test, &moment, NULL, 0), 0);
}

static void t_at_most_three_after_a_failed_check(ctest_t *test) {
    givelist_moment moment = moment_of(GIVELIST_CHECK_FAILED);
    g_book.count = 0;
    cure(99, "door.red");
    decision(98, g_bell);
    decision(97, g_error);
    cure(10, g_error);
    cure(11, g_error);
    CHECK_EQ_U64(test, gives(test, &moment, (const uint64_t[]){11, 10}, 2), 200);
    cure(12, g_error);
    cure(13, g_error);
    cure(14, g_error);
    CHECK_EQ_U64(test, gives(test, &moment, (const uint64_t[]){14, 13, 12}, 3), 300);
}

static void t_a_cure_needs_exactly_this_error_key(ctest_t *test) {
    givelist_moment moment = moment_of(GIVELIST_CHECK_FAILED);
    g_book.count = 0;
    cure(1, "bell.re");
    cure(2, "bell.red/a");
    cure(3, "bell.redder");
    cure(4, "");
    CHECK_EQ_U64(test, gives(test, &moment, NULL, 0), 0);
    moment.error = core_str_from_cstr("");
    CHECK_EQ_U64(test, gives(test, &moment, NULL, 0), 0);
}

static void put_folders(void) {
    g_book.count = 0;
    decision(50, "lib");
    decision(20, g_bell);
    decision(60, "lib/ds/bell/src");
    decision(30, g_door);
    decision(70, "lib/ds/bellows");
    decision(40, "lib/ds");
    decision(75, "app");
    decision(76, "");
    cure(90, g_bell);
    put(80, g_door, GIVELIST_LESSON, GIVELIST_OWNER);
}

static void t_at_the_start_only_decisions_for_the_folders(ctest_t *test) {
    givelist_moment moment = moment_of(GIVELIST_AT_START);
    put_folders();
    CHECK_EQ_U64(test, gives(test, &moment, (const uint64_t[]){30, 20, 60, 50, 40}, 5), 500);
}

static void t_another_moment_or_no_folder_gives_nothing(ctest_t *test) {
    givelist_moment moment = moment_of(GIVELIST_AT_START);
    givelist_book empty = {.records = NULL, .count = 0};
    put_folders();
    gives_nothing(test, (givelist_when)0);
    gives_nothing(test, (givelist_when)3);
    CHECK_EQ_U64(test, givelist_choose(&empty, &moment).count, 0);
    CHECK_EQ_U64(test, givelist_choose(&empty, &moment).group, GIVELIST_GETS);
    moment.folders = NULL;
    moment.folder_count = 0;
    CHECK_EQ_U64(test, gives(test, &moment, NULL, 0), 0);
}

static void t_an_empty_folder_is_above_nothing(ctest_t *test) {
    givelist_moment moment = moment_of(GIVELIST_AT_START);
    g_folders[0] = core_str_from_cstr("");
    g_folders[1] = core_str_from_cstr("/apps");
    g_book.count = 0;
    decision(1, "");
    decision(2, "/lib");
    CHECK_EQ_U64(test, gives(test, &moment, NULL, 0), 0);
}

static uint32_t given_of_all(ctest_t *test, givelist_kind kind, givelist_when when, givelist_origin worst) {
    givelist_moment moment = moment_of(when);
    uint32_t given = 0;
    for (uint32_t cell = 0; cell < VALUES * VALUES; cell++) {
        uint32_t state = cell / VALUES;
        uint32_t origin = cell % VALUES;
        bool allowed = state == GIVELIST_CHECKED && origin != 0 && origin <= worst;
        g_book.count = 0;
        put(1, when == GIVELIST_AT_START ? g_bell : g_error, kind, (givelist_origin)origin)->state = (givelist_state)state;
        CHECK_EQ_U64(test, givelist_choose(&g_book, &moment).count, allowed ? 1 : 0);
        given += givelist_choose(&g_book, &moment).count;
    }
    return given;
}

static void t_an_unchecked_record_is_never_given(ctest_t *test) {
    CHECK_EQ_U64(test, given_of_all(test, GIVELIST_DECISION, GIVELIST_AT_START, GIVELIST_USER), 2);
    CHECK_EQ_U64(test, given_of_all(test, GIVELIST_CURE, GIVELIST_CHECK_FAILED, GIVELIST_FACTORY), 3);
}

static void t_a_lesson_is_never_given(ctest_t *test) {
    CHECK_EQ_U64(test, given_of_all(test, GIVELIST_LESSON, GIVELIST_AT_START, (givelist_origin)0), 0);
    CHECK_EQ_U64(test, given_of_all(test, GIVELIST_LESSON, GIVELIST_CHECK_FAILED, (givelist_origin)0), 0);
}

static void t_a_contradicted_or_harmful_record_is_not_given(ctest_t *test) {
    givelist_record *record = NULL;
    g_book.count = 0;
    record = decision(1, g_bell);
    record->contradicted = true;
    gives_nothing(test, GIVELIST_AT_START);
    record->contradicted = false;
    record->helped = 3;
    record->harmed = 4;
    gives_nothing(test, GIVELIST_AT_START);
    record->harmed = 3;
    gives_one(test, GIVELIST_AT_START, 1, SIZE);
    record->helped = 0;
    record->harmed = 1;
    gives_nothing(test, GIVELIST_AT_START);
}

static void t_nothing_is_cut_in_the_middle(ctest_t *test) {
    givelist_moment moment = moment_of(GIVELIST_AT_START);
    g_book.count = 0;
    for (uint64_t number = 11; number <= 17; number++) decision(number, g_bell)->size = 1000;
    decision(10, g_bell)->size = 144;
    decision(9, g_bell)->size = 1;
    CHECK_EQ_U64(test, gives(test, &moment, (const uint64_t[]){17, 16, 15, 14, 13, 12, 10}, 7), GIVELIST_BYTES_MOST);
    g_book.count = 0;
    decision(5, g_bell)->size = GIVELIST_BYTES_MOST;
    gives_one(test, GIVELIST_AT_START, 5, GIVELIST_BYTES_MOST);
    g_rows[0].size = GIVELIST_BYTES_MOST + 1;
    gives_nothing(test, GIVELIST_AT_START);
    decision(4, g_bell)->size = 10;
    gives_one(test, GIVELIST_AT_START, 4, 10);
    g_rows[1].size = 0;
    gives_nothing(test, GIVELIST_AT_START);
}

static void t_the_bytes_are_limited_after_a_failed_check_too(ctest_t *test) {
    givelist_moment moment = moment_of(GIVELIST_CHECK_FAILED);
    g_book.count = 0;
    cure(3, g_error)->size = 4000;
    cure(2, g_error)->size = 4000;
    cure(1, g_error)->size = 2144;
    CHECK_EQ_U64(test, gives(test, &moment, (const uint64_t[]){3, 1}, 2), GIVELIST_BYTES_MOST);
}

static void t_at_most_eight_at_the_start(ctest_t *test) {
    static const uint64_t numbers[] = {9, 8, 7, 6, 5, 4, 3, 2};
    givelist_moment moment = moment_of(GIVELIST_AT_START);
    g_book.count = 0;
    for (uint64_t number = 1; number <= 9; number++) decision(number, g_bell)->size = 768;
    CHECK_EQ_U64(test, gives(test, &moment, numbers, GIVELIST_RECORDS_MOST), GIVELIST_BYTES_MOST);
    for (uint32_t index = 0; index < g_book.count; index++) g_rows[index].size = 1;
    CHECK_EQ_U64(test, gives(test, &moment, numbers, GIVELIST_RECORDS_MOST), GIVELIST_RECORDS_MOST);
}

static void t_a_record_for_two_folders_is_given_once(ctest_t *test) {
    givelist_moment moment = moment_of(GIVELIST_AT_START);
    g_book.count = 0;
    decision(7, "lib/ds");
    decision(7, g_bell);
    decision(7, g_door);
    decision(3, g_door);
    decision(0, g_bell);
    CHECK_EQ_U64(test, gives(test, &moment, (const uint64_t[]){7, 3}, 2), 200);
}

static void t_the_control_group_gets_nothing(ctest_t *test) {
    g_book.count = 0;
    decision(1, g_bell);
    cure(2, g_error);
    gives_one(test, GIVELIST_AT_START, 1, SIZE);
    gives_one(test, GIVELIST_CHECK_FAILED, 2, SIZE);
    for (uint32_t when = GIVELIST_AT_START; when <= GIVELIST_CHECK_FAILED; when++) {
        givelist_moment moment = moment_of((givelist_when)when);
        moment.run = RUN_CONTROL;
        CHECK_EQ_U64(test, givelist_choose(&g_book, &moment).group, GIVELIST_CONTROL);
        CHECK_EQ_U64(test, givelist_choose(&g_book, &moment).count, 0);
        CHECK_EQ_U64(test, givelist_choose(&g_book, &moment).bytes, 0);
    }
}

static void t_the_same_run_is_always_in_the_same_group(ctest_t *test) {
    static const uint64_t control[] = {2, 8, 12, 16};
    uint32_t found = 0;
    for (uint64_t run = 1; run <= SHOWN; run++) {
        givelist_group group = givelist_group_of(run, 0);
        CHECK_EQ_U64(test, givelist_group_of(run, 0), group);
        if (group != GIVELIST_CONTROL) continue;
        CHECK(test, found < 4 && control[found] == run);
        found++;
    }
    CHECK_EQ_U64(test, found, 4);
}

static void t_one_run_in_five_is_in_the_control_group(ctest_t *test) {
    static const uint64_t seeds[SEEDS] = {0, 1, 7, 1105};
    static const uint32_t expected[SEEDS] = {2054, 2018, 1957, 1943};
    for (uint32_t index = 0; index < SEEDS; index++) {
        uint32_t control = 0;
        for (uint64_t run = 1; run <= RUNS; run++) control += givelist_group_of(run, seeds[index]) == GIVELIST_CONTROL ? 1u : 0u;
        CHECK_EQ_U64(test, control, expected[index]);
        CHECK(test, control >= FEWEST && control <= MOST);
    }
}

CTEST_SUITE("givelist", {"at_most_three_after_a_failed_check", t_at_most_three_after_a_failed_check},
            {"a_cure_needs_exactly_this_error_key", t_a_cure_needs_exactly_this_error_key},
            {"at_the_start_only_decisions_for_the_folders", t_at_the_start_only_decisions_for_the_folders},
            {"another_moment_or_no_folder_gives_nothing", t_another_moment_or_no_folder_gives_nothing},
            {"an_empty_folder_is_above_nothing", t_an_empty_folder_is_above_nothing},
            {"an_unchecked_record_is_never_given", t_an_unchecked_record_is_never_given},
            {"a_lesson_is_never_given", t_a_lesson_is_never_given},
            {"a_contradicted_or_harmful_record_is_not_given", t_a_contradicted_or_harmful_record_is_not_given},
            {"nothing_is_cut_in_the_middle", t_nothing_is_cut_in_the_middle},
            {"the_bytes_are_limited_after_a_failed_check_too", t_the_bytes_are_limited_after_a_failed_check_too},
            {"at_most_eight_at_the_start", t_at_most_eight_at_the_start},
            {"a_record_for_two_folders_is_given_once", t_a_record_for_two_folders_is_given_once},
            {"the_control_group_gets_nothing", t_the_control_group_gets_nothing},
            {"the_same_run_is_always_in_the_same_group", t_the_same_run_is_always_in_the_same_group},
            {"one_run_in_five_is_in_the_control_group", t_one_run_in_five_is_in_the_control_group})

#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/straywork/straykeep.h"
#include "tools/lake/straywork/tests/straykit.h"

enum { TEST_DAY = 20454 };

static const int64_t test_start = INT64_C(1767225600000);
static straykeep test_keep;
static char test_line[STRAYDAY_LINE_MAX];
static char test_name[STRAYKEEP_NAME_MAX];

static void straykeep_test_file(int32_t date, int64_t watched_ms, uint64_t strays) {
    strayday day = strayday_begin(date);
    core_buf_t line;
    core_buf_t name;
    day.watched_ms = watched_ms;
    day.strays = strays;
    (void)core_buf_init(&line, test_line, sizeof test_line);
    (void)core_buf_init(&name, test_name, sizeof test_name);
    (void)strayday_write(&line, &day);
    (void)straykeep_put_name(&name, STRAYKEEP_DAY, date);
    straykit_write(test_name, test_line);
}

static void straykeep_test_days(int32_t first, int32_t last) {
    straykeep_open(&test_keep, straykit_folder());
    for (int32_t date = first; date <= last; date++) {
        straykeep_test_file(date, STRAYDAY_LEAST_MS, 0);
    }
}

static void straykeep_test_row(void) {
    straylook_row row = {.process = 300, .ticks = 44, .first_ms = test_start + 3000, .last_ms = test_start + 7000, .group_bytes = 2, .group = "/u"};
    straykeep_row(&test_keep, &row, core_str_from_cstr("cc1"));
}

static void t_names_are_exact(ctest_t *test) {
    static const char *const wrong[] = {"stray-20260230.csv",      "stray-2026010.csv",      "stray-20260101.csv.old",
                                        "xstray-20260101.csv",     "strayday-20260101.csv",  "stray-20260101.csv ",
                                        "stray-20260101.csv.csv", "stray-20260101", ""};
    int32_t day = 7;
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK(test, !straykeep_take_name(core_str_from_cstr(wrong[index]), STRAYKEEP_STRAYS, &day));
    }
    CHECK(test, straykeep_take_name(core_str_from_cstr("stray-20260101.csv"), STRAYKEEP_STRAYS, &day));
    CHECK_EQ_I64(test, day, TEST_DAY);
    CHECK(test, straykeep_take_name(core_str_from_cstr("strayday-20260101.csv"), STRAYKEEP_DAY, &day));
    CHECK(test, !straykeep_take_name(core_str_from_cstr("stray-20260101.csv"), STRAYKEEP_DAY, &day));
}

static uint32_t straykeep_test_kept(const char *const *names, uint32_t count) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < count; index++) {
        kept += straykit_has(names[index]) ? 1u : 0u;
    }
    return kept;
}

static void t_old_files_go_and_others_stay(ctest_t *test) {
    static const char *const others[] = {"stray-notes.txt", "strayday-2025.csv", "hw1s-20260101T000000000.csv"};
    static const char *const older[] = {"strayday-20251223.csv", "strayday-20251231.csv"};
    static const char *const old[] = {"stray-20260101.csv", "strayday-20260101.csv"};
    straykeep_test_days(TEST_DAY - 9, TEST_DAY);
    straykit_write(old[0], "text\n");
    straykit_write(others[0], "text\n");
    straykit_write(others[1], "text\n");
    straykit_write(others[2], "text\n");
    CHECK_EQ_U64(test, straykeep_test_kept(older, 2), 2);
    CHECK(test, straykeep_begin(&test_keep, TEST_DAY + STRAYKEEP_DAYS));
    CHECK_EQ_U64(test, straykeep_test_kept(older, 2), 0);
    CHECK_EQ_U64(test, straykeep_test_kept(old, 2), 2);
    CHECK(test, straykeep_begin(&test_keep, TEST_DAY + STRAYKEEP_DAYS + 1));
    CHECK_EQ_U64(test, straykeep_test_kept(old, 2), 0);
    CHECK_EQ_U64(test, straykeep_test_kept(others, 3), 3);
}

static void t_the_day_goes_on_after_a_restart(ctest_t *test) {
    straykeep_open(&test_keep, straykit_folder());
    CHECK(test, straykeep_begin(&test_keep, TEST_DAY));
    strayday_watch(&test_keep.day, test_start + 1000, test_start + 9000);
    strayday_add(&test_keep.day, 2, 150, 30000);
    CHECK(test, straykeep_save(&test_keep));
    straykeep_open(&test_keep, straykit_again());
    CHECK(test, straykeep_begin(&test_keep, TEST_DAY));
    CHECK_EQ_I64(test, test_keep.day.day, TEST_DAY);
    CHECK_EQ_I64(test, test_keep.day.until_ms, test_start + 9000);
    CHECK_EQ_I64(test, test_keep.day.watched_ms, 8000);
    CHECK_EQ_U64(test, test_keep.day.strays, 2);
    CHECK_EQ_U64(test, test_keep.day.stray_ticks, 150);
    CHECK_EQ_U64(test, test_keep.day.all_ticks, 30000);
    CHECK(test, test_keep.marked);
}

static void t_a_broken_file_is_never_overwritten(ctest_t *test) {
    straykeep_open(&test_keep, straykit_folder());
    straykit_write("strayday-20260101.csv", "day,x");
    CHECK(test, !straykeep_begin(&test_keep, TEST_DAY));
    CHECK_EQ_STR(test, straykit_text("strayday-20260101.csv"), "day,x");
    straykeep_test_file(TEST_DAY - 1, 0, 0);
    straykit_write("strayday-20260101.csv", test_line);
    CHECK(test, !straykeep_begin(&test_keep, TEST_DAY));
}

static void t_a_full_disk_keeps_the_lines(ctest_t *test) {
    straykeep_open(&test_keep, straykit_folder());
    CHECK(test, straykeep_begin(&test_keep, TEST_DAY));
    straykeep_test_row();
    straykit_full(true);
    CHECK(test, !straykeep_save(&test_keep));
    straykit_full(false);
    CHECK(test, straykeep_save(&test_keep));
    CHECK(test, straykeep_save(&test_keep));
    CHECK_EQ_STR(test, straykit_text("stray-20260101.csv"), "stray,1767225603000,1767225607000,cc1,/u,440,\n");
}

static void t_lines_that_find_no_room_are_lost_whole(ctest_t *test) {
    straykeep_open(&test_keep, straykit_folder());
    for (uint32_t turn = 0; turn < 20000u; turn++) {
        straykeep_test_row();
    }
    CHECK(test, !core_buf_overflow(&test_keep.text));
    CHECK(test, core_buf_len(&test_keep.text) > STRAYKEEP_TEXT_MAX - 2 * STRAYKEEP_ROW_MAX);
    CHECK_EQ_U64(test, core_buf_len(&test_keep.text) % strlen("stray,1767225603000,1767225607000,cc1,/u,440,\n"), 0);
}

static void t_clean_days_in_a_row(ctest_t *test) {
    straykeep_test_days(TEST_DAY - 4, TEST_DAY - 1);
    CHECK_EQ_U64(test, straykeep_clean_days(&test_keep, TEST_DAY), 4);
    straykeep_test_file(TEST_DAY, STRAYDAY_LEAST_MS, 1);
    CHECK_EQ_U64(test, straykeep_clean_days(&test_keep, TEST_DAY), 4);
    straykeep_test_file(TEST_DAY - 2, STRAYDAY_LEAST_MS, 1);
    CHECK_EQ_U64(test, straykeep_clean_days(&test_keep, TEST_DAY), 1);
    straykeep_test_file(TEST_DAY - 1, STRAYDAY_LEAST_MS - 1, 0);
    CHECK_EQ_U64(test, straykeep_clean_days(&test_keep, TEST_DAY), 0);
    straykeep_test_days(TEST_DAY - 4, TEST_DAY - 1);
    straykit_remove("strayday-20251230.csv");
    CHECK_EQ_U64(test, straykeep_clean_days(&test_keep, TEST_DAY), 1);
}

static void t_the_row_of_days_has_an_end(ctest_t *test) {
    straykeep_test_days(TEST_DAY - 95, TEST_DAY - 1);
    CHECK_EQ_U64(test, straykeep_clean_days(&test_keep, TEST_DAY), STRAYKEEP_DAYS);
}

CTEST_SUITE("straykeep",
            {"names_are_exact", t_names_are_exact},
            {"old_files_go_and_others_stay", t_old_files_go_and_others_stay},
            {"the_day_goes_on_after_a_restart", t_the_day_goes_on_after_a_restart},
            {"a_broken_file_is_never_overwritten", t_a_broken_file_is_never_overwritten},
            {"a_full_disk_keeps_the_lines", t_a_full_disk_keeps_the_lines},
            {"lines_that_find_no_room_are_lost_whole", t_lines_that_find_no_room_are_lost_whole},
            {"clean_days_in_a_row", t_clean_days_in_a_row},
            {"the_row_of_days_has_an_end", t_the_row_of_days_has_an_end})

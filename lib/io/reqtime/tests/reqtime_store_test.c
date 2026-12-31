#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/reqtime/tests/reqtime_kit.h"

static const char TODAY[] = "times-2027-01-15.rows";
static const char TOMORROW[] = "times-2027-01-16.rows";
static const char LATER[] = "times-2027-01-17.rows";

static void put_file(ctest_t *test, const char *name, size_t len) {
    static const unsigned char zeros[4096];
    CHECK(test, posix_fs_ops.append_sync(&reqtime_kit_folder, core_str_from_cstr(name), zeros, len) == PORTS_KFS_OK);
}

static void t_rows_of_two_days_go_to_two_files(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_kit_row();
    reqtime_kit_day();
    reqtime_kit_row();
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times) == REQTIME_KEPT);
    CHECK_EQ_U64(test, reqtime_kit_size(TODAY), TIMEROW_BYTES);
    CHECK_EQ_U64(test, reqtime_kit_size(TOMORROW), 2 * TIMEROW_BYTES);
    CHECK_EQ_U64(test, reqtime_kit_count(), 2);
    CHECK_EQ_U64(test, reqtime_kit_times.store.held, 0);
    CHECK(test, reqtime_kit_end());
}

static void t_a_flush_is_due_after_ten_seconds_or_at_half_full(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK(test, !reqtime_flush_due(&reqtime_kit_times));
    reqtime_kit_row();
    CHECK(test, !reqtime_flush_due(&reqtime_kit_times));
    reqtime_kit_pass(REQTIME_FLUSH_US);
    reqtime_turn_begin(&reqtime_kit_times);
    CHECK(test, reqtime_flush_due(&reqtime_kit_times));
    CHECK_EQ_I64(test, reqtime_flush(&reqtime_kit_times), REQTIME_KEPT);
    CHECK(test, !reqtime_flush_due(&reqtime_kit_times));
    for (uint32_t row = 0; row < REQTIME_ROWS / 2; row++) {
        reqtime_kit_times.flushed_us = reqtime_kit_times.book.sums.at_us;
        CHECK(test, !reqtime_flush_due(&reqtime_kit_times));
        reqtime_kit_row();
    }
    reqtime_kit_times.flushed_us = reqtime_kit_times.book.sums.at_us;
    CHECK(test, reqtime_flush_due(&reqtime_kit_times));
    CHECK(test, reqtime_kit_end());
}

static void t_a_full_buffer_and_a_full_disk_only_lose_rows(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    for (uint32_t row = 0; row < REQTIME_ROWS + 3; row++) reqtime_kit_row();
    CHECK_EQ_U64(test, reqtime_kit_times.store.held, REQTIME_ROWS);
    CHECK_EQ_U64(test, reqtime_kit_times.store.lost, 3);
    reqtime_kit_disk_full = true;
    CHECK(test, reqtime_flush(&reqtime_kit_times) == REQTIME_NOT_WRITTEN);
    CHECK_EQ_U64(test, reqtime_kit_times.store.held, 0);
    CHECK_EQ_U64(test, reqtime_kit_times.store.lost, REQTIME_ROWS + 3);
    reqtime_kit_disk_full = false;
    reqtime_kit_row();
    CHECK_EQ_U64(test, reqtime_kit_times.store.rows[0].lost, REQTIME_ROWS + 3);
    CHECK(test, reqtime_flush(&reqtime_kit_times) == REQTIME_KEPT);
    CHECK_EQ_U64(test, reqtime_kit_size(TODAY), TIMEROW_BYTES);
    CHECK(test, reqtime_kit_end());
}

static void t_a_day_stops_at_its_limit(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK(test, reqtime_kit_limits(2 * TIMEROW_BYTES, 100 * TIMEROW_BYTES));
    for (uint32_t row = 0; row < 2; row++) {
        reqtime_kit_row();
        CHECK(test, reqtime_flush(&reqtime_kit_times) == REQTIME_KEPT);
    }
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times) == REQTIME_DAY_FULL);
    CHECK_EQ_U64(test, reqtime_kit_size(TODAY), 2 * TIMEROW_BYTES);
    CHECK_EQ_U64(test, reqtime_kit_times.store.lost, 1);
    reqtime_kit_day();
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times) == REQTIME_KEPT);
    CHECK_EQ_U64(test, reqtime_kit_size(TOMORROW), TIMEROW_BYTES);
    CHECK(test, reqtime_kit_end());
}

static void t_the_oldest_day_goes_when_the_folder_is_full(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK(test, reqtime_kit_limits(3 * TIMEROW_BYTES, 3 * TIMEROW_BYTES));
    put_file(test, "notes", 4096);
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times) == REQTIME_KEPT);
    reqtime_kit_day();
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times) == REQTIME_KEPT);
    reqtime_kit_day();
    reqtime_kit_row();
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times) == REQTIME_KEPT);
    CHECK_EQ_U64(test, reqtime_kit_size(TODAY), 0);
    CHECK_EQ_U64(test, reqtime_kit_size(TOMORROW), TIMEROW_BYTES);
    CHECK_EQ_U64(test, reqtime_kit_size(LATER), 2 * TIMEROW_BYTES);
    CHECK_EQ_U64(test, reqtime_kit_size("notes"), 4096);
    CHECK(test, reqtime_kit_end());
}

static void t_two_programs_write_one_file_one_after_the_other(ctest_t *test) {
    static reqtime second;
    unsigned char bytes[2 * TIMEROW_BYTES];
    timerow row;
    size_t got = 0;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    second = reqtime_kit_times;
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times) == REQTIME_KEPT);
    reqtime_turn_begin(&second);
    reqtime_kit_pass(2 * REQTIME_SLOW_TURN_US);
    reqtime_turn_part(&second, 0);
    reqtime_turn_end(&second, core_str_from_cstr("run"));
    CHECK(test, reqtime_flush(&second) == REQTIME_KEPT);
    CHECK(test, posix_fs_ops.read_all(&reqtime_kit_folder, core_str_from_cstr(TODAY), (ports_room_t){bytes, sizeof bytes}, &got) == PORTS_KFS_OK);
    CHECK_EQ_U64(test, got, sizeof bytes);
    CHECK(test, timerow_read(bytes, &row) && row.whole_us == REQTIME_SLOW_TURN_US + 1);
    CHECK(test, timerow_read(bytes + TIMEROW_BYTES, &row) && row.whole_us == 2 * REQTIME_SLOW_TURN_US);
    CHECK(test, reqtime_kit_end());
}

static void row_kept(ctest_t *test, reqtime_kept kept) {
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times) == kept);
}

static void t_only_whole_names_of_a_day_are_ours(ctest_t *test) {
    static const char *const foreign[] = {"times-2026-11-01.csv", "times-2026-11-01.rows.gz", "times-2026-02-30.rows",
                                          "times-1.rows",         "Times-2026-11-01.rows",    "times-"};
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK(test, reqtime_kit_limits(2 * TIMEROW_BYTES, 2 * TIMEROW_BYTES));
    for (size_t index = 0; index < sizeof foreign / sizeof foreign[0]; index++) put_file(test, foreign[index], 4096);
    put_file(test, "times-2026-11-01.rows", 2 * TIMEROW_BYTES);
    row_kept(test, REQTIME_KEPT);
    for (size_t index = 0; index < sizeof foreign / sizeof foreign[0]; index++) CHECK_EQ_U64(test, reqtime_kit_size(foreign[index]), 4096);
    CHECK_EQ_U64(test, reqtime_kit_count(), sizeof foreign / sizeof foreign[0] + 1u);
    CHECK_EQ_U64(test, reqtime_kit_size(TODAY), TIMEROW_BYTES);
    CHECK(test, reqtime_kit_end());
}

static void t_a_folder_is_left_alone_and_stops_nothing(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK(test, reqtime_kit_limits(TIMEROW_BYTES, TIMEROW_BYTES));
    CHECK(test, reqtime_kit_subfolder("times-0") && reqtime_kit_subfolder("times-2026-11-01.rows"));
    row_kept(test, REQTIME_KEPT);
    CHECK_EQ_U64(test, reqtime_kit_size(TODAY), TIMEROW_BYTES);
    CHECK_EQ_U64(test, reqtime_kit_count(), 3);
    CHECK(test, reqtime_kit_subfolder(TOMORROW));
    reqtime_kit_day();
    row_kept(test, REQTIME_NOT_WRITTEN);
    reqtime_kit_day();
    row_kept(test, REQTIME_KEPT);
    CHECK_EQ_U64(test, reqtime_kit_size(LATER), TIMEROW_BYTES);
    CHECK_EQ_U64(test, reqtime_kit_count(), 4);
    CHECK(test, reqtime_kit_end());
}

static void t_sixty_days_are_kept(ctest_t *test) {
    enum { MONTHS = 3, DAYS = 28 };
    char name[sizeof TODAY];
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    for (uint32_t index = 0; index < MONTHS * DAYS; index++) {
        int len = snprintf(name, sizeof name, "times-2026-%02u-%02u.rows", index / DAYS + 1u, index % DAYS + 1u);
        CHECK(test, len == sizeof TODAY - 1);
        put_file(test, name, TIMEROW_BYTES);
    }
    row_kept(test, REQTIME_KEPT);
    CHECK_EQ_U64(test, reqtime_kit_count(), MONTHS * DAYS + 1 - 16);
    row_kept(test, REQTIME_KEPT);
    row_kept(test, REQTIME_KEPT);
    CHECK_EQ_U64(test, reqtime_kit_count(), REQTIME_DAYS_MOST);
    CHECK_EQ_U64(test, reqtime_kit_size(TODAY), 3 * TIMEROW_BYTES);
    CHECK_EQ_U64(test, reqtime_kit_size("times-2026-01-25.rows"), 0);
    CHECK_EQ_U64(test, reqtime_kit_size("times-2026-01-26.rows"), TIMEROW_BYTES);
    CHECK(test, reqtime_kit_end());
}

static void t_a_folder_that_today_fills_alone_is_told_apart(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK(test, reqtime_kit_limits(4 * TIMEROW_BYTES, TIMEROW_BYTES));
    row_kept(test, REQTIME_KEPT);
    row_kept(test, REQTIME_FOLDER_FULL);
    CHECK_EQ_U64(test, reqtime_kit_size(TODAY), TIMEROW_BYTES);
    CHECK(test, reqtime_kit_end());
}

CTEST_SUITE("reqtime_store",
            {"only_whole_names_of_a_day_are_ours", t_only_whole_names_of_a_day_are_ours},
            {"a_folder_is_left_alone_and_stops_nothing", t_a_folder_is_left_alone_and_stops_nothing},
            {"sixty_days_are_kept", t_sixty_days_are_kept},
            {"a_folder_that_today_fills_alone_is_told_apart", t_a_folder_that_today_fills_alone_is_told_apart},
            {"rows_of_two_days_go_to_two_files", t_rows_of_two_days_go_to_two_files},
            {"a_flush_is_due_after_ten_seconds_or_at_half_full", t_a_flush_is_due_after_ten_seconds_or_at_half_full},
            {"a_full_buffer_and_a_full_disk_only_lose_rows", t_a_full_buffer_and_a_full_disk_only_lose_rows},
            {"a_day_stops_at_its_limit", t_a_day_stops_at_its_limit},
            {"the_oldest_day_goes_when_the_folder_is_full", t_the_oldest_day_goes_when_the_folder_is_full},
            {"two_programs_write_one_file_one_after_the_other", t_two_programs_write_one_file_one_after_the_other})

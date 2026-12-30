#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/reqtime/tests/reqtime_kit.h"

static const char TODAY[] = "times-2027-01-15.rows";
static const char TOMORROW[] = "times-2027-01-16.rows";
static const char LATER[] = "times-2027-01-17.rows";

static void put_file(ctest_t *test, const char *name, size_t len) {
    static const unsigned char zeros[4096];
    ports_kfs_t files = simfs_port(&reqtime_kit_disk);
    CHECK(test, files.ops->append_sync(files.ctx, core_str_from_cstr(name), zeros, len) == PORTS_KFS_OK);
}

static void t_rows_of_two_days_go_to_two_files(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_kit_row();
    reqtime_kit_day(1);
    reqtime_kit_row();
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times));
    CHECK_EQ_U64(test, reqtime_kit_size(TODAY), TIMEROW_BYTES);
    CHECK_EQ_U64(test, reqtime_kit_size(TOMORROW), 2 * TIMEROW_BYTES);
    CHECK_EQ_U64(test, reqtime_kit_count(), 2);
    CHECK_EQ_U64(test, reqtime_kit_times.store.held, 0);
}

static void t_a_flush_is_due_after_ten_seconds_or_at_half_full(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK(test, !reqtime_flush_due(&reqtime_kit_times));
    reqtime_kit_row();
    CHECK(test, !reqtime_flush_due(&reqtime_kit_times));
    reqtime_kit_pass(REQTIME_FLUSH_US);
    reqtime_turn_begin(&reqtime_kit_times);
    CHECK(test, reqtime_flush_due(&reqtime_kit_times));
    CHECK(test, reqtime_flush(&reqtime_kit_times));
    CHECK(test, !reqtime_flush_due(&reqtime_kit_times));
    for (uint32_t row = 0; row < REQTIME_ROWS / 2; row++) {
        reqtime_kit_times.flushed_us = reqtime_kit_times.book.sums.at_us;
        CHECK(test, !reqtime_flush_due(&reqtime_kit_times));
        reqtime_kit_row();
    }
    reqtime_kit_times.flushed_us = reqtime_kit_times.book.sums.at_us;
    CHECK(test, reqtime_flush_due(&reqtime_kit_times));
}

static void t_a_full_buffer_and_a_full_disk_only_lose_rows(ctest_t *test) {
    const simfs_fault_t full = {.kind = SIMFS_FAULT_NO_SPACE, .arg = REQTIME_KIT_BYTES};
    const simfs_fault_t none = {.kind = SIMFS_FAULT_NONE};
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    for (uint32_t row = 0; row < REQTIME_ROWS + 3; row++) reqtime_kit_row();
    CHECK_EQ_U64(test, reqtime_kit_times.store.held, REQTIME_ROWS);
    CHECK_EQ_U64(test, reqtime_kit_times.store.lost, 3);
    CHECK(test, simfs_fault(&reqtime_kit_disk, &full));
    CHECK(test, !reqtime_flush(&reqtime_kit_times));
    CHECK_EQ_U64(test, reqtime_kit_times.store.held, 0);
    CHECK_EQ_U64(test, reqtime_kit_times.store.lost, REQTIME_ROWS + 3);
    CHECK(test, simfs_fault(&reqtime_kit_disk, &none));
    reqtime_kit_row();
    CHECK_EQ_U64(test, reqtime_kit_times.store.rows[0].lost, REQTIME_ROWS + 3);
    CHECK(test, reqtime_flush(&reqtime_kit_times));
    CHECK_EQ_U64(test, reqtime_kit_size(TODAY), TIMEROW_BYTES);
}

static void t_a_day_stops_at_its_limit(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK(test, reqtime_kit_limits(2 * TIMEROW_BYTES, 100 * TIMEROW_BYTES));
    for (uint32_t row = 0; row < 2; row++) {
        reqtime_kit_row();
        CHECK(test, reqtime_flush(&reqtime_kit_times));
    }
    reqtime_kit_row();
    CHECK(test, !reqtime_flush(&reqtime_kit_times));
    CHECK_EQ_U64(test, reqtime_kit_size(TODAY), 2 * TIMEROW_BYTES);
    CHECK_EQ_U64(test, reqtime_kit_times.store.lost, 1);
    reqtime_kit_day(1);
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times));
    CHECK_EQ_U64(test, reqtime_kit_size(TOMORROW), TIMEROW_BYTES);
}

static void t_the_oldest_day_goes_when_the_folder_is_full(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK(test, reqtime_kit_limits(3 * TIMEROW_BYTES, 3 * TIMEROW_BYTES));
    put_file(test, "notes", 4096);
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times));
    reqtime_kit_day(1);
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times));
    reqtime_kit_day(1);
    reqtime_kit_row();
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times));
    CHECK_EQ_U64(test, reqtime_kit_size(TODAY), 0);
    CHECK_EQ_U64(test, reqtime_kit_size(TOMORROW), TIMEROW_BYTES);
    CHECK_EQ_U64(test, reqtime_kit_size(LATER), 2 * TIMEROW_BYTES);
    CHECK_EQ_U64(test, reqtime_kit_size("notes"), 4096);
}

static void t_two_programs_write_one_file_one_after_the_other(ctest_t *test) {
    static reqtime second;
    unsigned char bytes[2 * TIMEROW_BYTES];
    ports_kfs_t files;
    timerow row;
    size_t got = 0;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    second = reqtime_kit_times;
    reqtime_kit_row();
    CHECK(test, reqtime_flush(&reqtime_kit_times));
    reqtime_turn_begin(&second);
    reqtime_kit_pass(2 * REQTIME_SLOW_TURN_US);
    reqtime_turn_end(&second, core_str_from_cstr("run"));
    CHECK(test, reqtime_flush(&second));
    files = simfs_port(&reqtime_kit_disk);
    CHECK(test, files.ops->read_all(files.ctx, core_str_from_cstr(TODAY), bytes, sizeof bytes, &got) == PORTS_KFS_OK);
    CHECK_EQ_U64(test, got, sizeof bytes);
    CHECK(test, timerow_read(bytes, &row) && row.whole_us == REQTIME_SLOW_TURN_US + 1);
    CHECK(test, timerow_read(bytes + TIMEROW_BYTES, &row) && row.whole_us == 2 * REQTIME_SLOW_TURN_US);
}

CTEST_SUITE("reqtime_store",
            {"rows_of_two_days_go_to_two_files", t_rows_of_two_days_go_to_two_files},
            {"a_flush_is_due_after_ten_seconds_or_at_half_full", t_a_flush_is_due_after_ten_seconds_or_at_half_full},
            {"a_full_buffer_and_a_full_disk_only_lose_rows", t_a_full_buffer_and_a_full_disk_only_lose_rows},
            {"a_day_stops_at_its_limit", t_a_day_stops_at_its_limit},
            {"the_oldest_day_goes_when_the_folder_is_full", t_the_oldest_day_goes_when_the_folder_is_full},
            {"two_programs_write_one_file_one_after_the_other", t_two_programs_write_one_file_one_after_the_other})

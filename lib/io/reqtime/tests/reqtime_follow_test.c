#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/reqtime/tests/reqtime_kit.h"

enum { MANY = 700, TURNS = 32, TORN = 50, TODAY = REQTIME_KIT_WALL_S / 86400 };

static const char FILE_TODAY[] = "times-2027-01-15.rows";

static timesums first;

static const timesums *seen(void) { return &reqtime_kit_times.follow.sums; }

static void catch_up(void) {
    for (uint32_t turn = 0; turn < TURNS; turn++) reqtime_catch_up(&reqtime_kit_times);
}

static void rows(uint32_t count) {
    for (uint32_t row = 0; row < count; row++) reqtime_kit_row();
}

static uint32_t counted(int64_t day) {
    const timesums_day *held = timesums_day_of(seen(), day);
    return held == NULL ? 0 : held->totals[0].count;
}

static bool flushed(void) {
    bool kept = reqtime_flush(&reqtime_kit_times) == REQTIME_KEPT;
    catch_up();
    return kept;
}

static bool written(uint32_t count) {
    bool kept = true;
    for (uint32_t left = count; kept && left > 0; left -= left < REQTIME_ROWS ? left : REQTIME_ROWS) {
        rows(left < REQTIME_ROWS ? left : REQTIME_ROWS);
        kept = reqtime_flush(&reqtime_kit_times) == REQTIME_KEPT;
    }
    return kept;
}

static bool again(void) { return reqtime_kit_limits(REQTIME_DAY_BYTES, REQTIME_FOLDER_BYTES); }

static void live(timelife_kind kind) {
    timelife life = {.kind = kind & UINT8_MAX, .ended = TIMEROW_WHOLE, .log_bytes = 77};
    reqtime_live(&reqtime_kit_times, &life);
}

static void t_a_row_is_counted_once_when_it_is_in_the_file(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    catch_up();
    rows(3);
    catch_up();
    CHECK_EQ_U64(test, counted(TODAY), 0);
    CHECK(test, flushed());
    CHECK_EQ_U64(test, counted(TODAY), 3);
    catch_up();
    rows(1);
    CHECK(test, flushed());
    CHECK_EQ_U64(test, counted(TODAY), 4);
    reqtime_kit_end();
}

static void t_the_next_program_has_the_same_sums(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    live(TIMELIFE_START);
    rows(5);
    CHECK(test, flushed());
    reqtime_kit_day();
    rows(2);
    live(TIMELIFE_STOP);
    CHECK(test, flushed());
    first = *seen();
    CHECK(test, again());
    catch_up();
    CHECK(test, memcmp(&first, seen(), sizeof first) == 0);
    CHECK(test, counted(TODAY) == 5 && counted(TODAY + 1) == 2);
    reqtime_kit_pass(4000000);
    live(TIMELIFE_START);
    CHECK(test, flushed());
    CHECK_EQ_I64(test, seen()->life.offline_us, 4000000);
    CHECK_EQ_U64(test, seen()->life.row.log_bytes, 77);
    CHECK_EQ_U64(test, seen()->life.row.whole_us, 4000000);
    CHECK_EQ_U64(test, counted(TODAY + 1), 2);
    reqtime_kit_end();
}

static void t_a_long_file_is_read_in_pieces(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK(test, written(MANY));
    CHECK(test, again());
    for (uint32_t day = 0; day < TIMESUMS_DAYS; day++) reqtime_catch_up(&reqtime_kit_times);
    CHECK_EQ_U64(test, counted(TODAY), REQTIME_READ_ROWS);
    reqtime_catch_up(&reqtime_kit_times);
    CHECK_EQ_U64(test, counted(TODAY), 2 * REQTIME_READ_ROWS);
    catch_up();
    CHECK_EQ_U64(test, counted(TODAY), MANY);
    reqtime_kit_end();
}

static bool appended(size_t len) {
    static unsigned char bytes[2 * TIMEROW_BYTES];
    timerow other = {.kind = 1, .ended = TIMEROW_WHOLE, .layout = 9, .began_us = 1};
    memset(bytes, 0x53, sizeof bytes);
    timerow_seal(&other);
    if (len == TIMEROW_BYTES) memcpy(bytes, &other, sizeof other);
    return posix_fs_ops.append_sync(&reqtime_kit_folder, core_str_from_cstr(FILE_TODAY), bytes, len) == PORTS_KFS_OK;
}

static void t_a_tap_is_in_the_file_and_in_no_sum(ctest_t *test) {
    static const timetap tap = {.kind = TIMETAP_GO, .ended = TIMETAP_DRAWN, .numbers = {1, 0}, .drawn_ms = 9000};
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    rows(2);
    CHECK(test, flushed());
    first = *seen();
    reqtime_tap(reqtime_kit_line, &tap);
    CHECK_EQ_U64(test, reqtime_kit_times.store.held, 1);
    CHECK(test, flushed());
    CHECK(test, memcmp(&first, seen(), sizeof first) == 0);
    rows(1);
    CHECK(test, flushed());
    CHECK_EQ_U64(test, counted(TODAY), 3);
    reqtime_kit_end();
}

static void t_a_torn_row_and_a_row_of_another_kind_are_passed_over(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    rows(1);
    CHECK(test, flushed());
    CHECK(test, appended(TORN));
    rows(2);
    CHECK(test, flushed());
    CHECK_EQ_U64(test, counted(TODAY), 3);
    CHECK(test, appended(TIMEROW_BYTES));
    rows(1);
    CHECK(test, flushed());
    CHECK_EQ_U64(test, counted(TODAY), 4);
    reqtime_kit_end();
}

static void t_a_row_of_yesterday_that_comes_late_is_counted(ctest_t *test) {
    timerow late = {.kind = TIMEROW_CALL, .ended = TIMEROW_WHOLE, .began_us = INT64_C(1800000000000000)};
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_kit_day();
    rows(1);
    CHECK(test, flushed());
    timerow_seal(&late);
    CHECK(test, posix_fs_ops.append_sync(&reqtime_kit_folder, core_str_from_cstr(FILE_TODAY), &late, sizeof late) == PORTS_KFS_OK);
    rows(1);
    CHECK(test, flushed());
    CHECK_EQ_U64(test, counted(TODAY + 1), 2);
    CHECK_EQ_U64(test, seen()->requests, 1);
    reqtime_kit_end();
}

CTEST_SUITE("reqtime_follow", {"a_row_is_counted_once_when_it_is_in_the_file", t_a_row_is_counted_once_when_it_is_in_the_file},
            {"the_next_program_has_the_same_sums", t_the_next_program_has_the_same_sums},
            {"a_long_file_is_read_in_pieces", t_a_long_file_is_read_in_pieces},
            {"a_tap_is_in_the_file_and_in_no_sum", t_a_tap_is_in_the_file_and_in_no_sum},
            {"a_torn_row_and_a_row_of_another_kind_are_passed_over", t_a_torn_row_and_a_row_of_another_kind_are_passed_over},
            {"a_row_of_yesterday_that_comes_late_is_counted", t_a_row_of_yesterday_that_comes_late_is_counted})

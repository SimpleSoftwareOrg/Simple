#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/reqtime/tests/reqtime_kit.h"

enum { MANY = 700, TURNS = 32, TORN = 50, TODAY = REQTIME_KIT_WALL_S / 86400 };

static const char FILE_TODAY[] = "times-2027-01-15.rows";
static const char FILE_YESTERDAY[] = "times-2027-01-14.rows";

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
    CHECK(test, reqtime_kit_end());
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
    CHECK(test, reqtime_kit_end());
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
    CHECK(test, reqtime_kit_end());
}

static bool known(void) { return reqtime_sums_known(&reqtime_kit_times); }

static void read_all_days_but_one(void) {
    for (uint32_t day = 0; day + 1 < TIMESUMS_DAYS; day++) reqtime_catch_up(&reqtime_kit_times);
}

static void t_the_sums_are_known_once_every_day_was_read(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL) && !known());
    read_all_days_but_one();
    CHECK(test, !known());
    reqtime_catch_up(&reqtime_kit_times);
    CHECK(test, known());
    CHECK(test, written(1) && known());
    CHECK(test, again() && !known());
    CHECK(test, reqtime_kit_end());
}

static bool readable_again(void) {
    return posix_fs_ops.remove(&reqtime_kit_folder, core_str_from_cstr(FILE_YESTERDAY)) == PORTS_KFS_OK;
}

static bool names(const char *file) {
    char room[PORTS_KFS_NAME_MAX];
    core_buf_t name;
    CORE_BUF_START(&name, room);
    return reqtime_unread_name(&reqtime_kit_times, &name) && core_str_eq(core_buf_str(&name), core_str_from_cstr(file));
}

static void t_the_day_that_cannot_be_read_is_told(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL) && written(1));
    catch_up();
    CHECK(test, reqtime_days_unread(&reqtime_kit_times) == 0 && !names(FILE_YESTERDAY));
    CHECK(test, reqtime_kit_unreadable(FILE_YESTERDAY) && written(1));
    catch_up();
    CHECK_EQ_U64(test, reqtime_days_unread(&reqtime_kit_times), timesums_day_bit(TODAY - 1));
    CHECK(test, names(FILE_YESTERDAY));
    reqtime_catch_up(&reqtime_kit_times);
    CHECK_EQ_U64(test, reqtime_days_unread(&reqtime_kit_times), timesums_day_bit(TODAY - 1));
    CHECK(test, readable_again());
    catch_up();
    CHECK_EQ_U64(test, reqtime_days_unread(&reqtime_kit_times), 0);
    CHECK(test, reqtime_kit_end());
}

static void t_a_day_that_cannot_be_read_at_the_start_leaves_the_sums_not_known(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL) && written(2));
    CHECK(test, reqtime_kit_unreadable(FILE_YESTERDAY) && again());
    catch_up();
    CHECK(test, !known());
    CHECK(test, readable_again());
    catch_up();
    CHECK(test, known());
    CHECK_EQ_U64(test, counted(TODAY), 2);
    CHECK(test, reqtime_kit_end());
}

static void t_sums_that_were_known_are_not_while_a_day_cannot_be_read(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL) && written(1));
    catch_up();
    CHECK(test, known() && reqtime_kit_unreadable(FILE_YESTERDAY));
    CHECK(test, written(1));
    catch_up();
    CHECK(test, !known() && readable_again());
    catch_up();
    CHECK(test, known());
    CHECK_EQ_U64(test, counted(TODAY), 2);
    CHECK(test, reqtime_kit_end());
}

static bool appended(size_t len) {
    static unsigned char bytes[2 * TIMEROW_BYTES];
    timerow other = {.kind = 1, .ended = TIMEROW_WHOLE, .began_us = 1};
    memset(bytes, 0x53, sizeof bytes);
    timerow_seal_as(&other, 9);
    if (len == TIMEROW_BYTES) memcpy(bytes, &other, sizeof other);
    return posix_fs_ops.append_sync(&reqtime_kit_folder, core_str_from_cstr(FILE_TODAY), bytes, len) == PORTS_KFS_OK;
}

static const timesums_taps *taps_of(int64_t day) {
    static const timesums_taps none;
    const timesums_day *held = timesums_day_of(seen(), day);
    return held == NULL ? &none : &held->taps;
}

static int64_t looked(void) {
    int64_t number;
    reqtime_accepted(reqtime_kit_line, 0);
    reqtime_kit_take(0, "GET /look?at=/ HTTP/1.1\r\n\r\n");
    number = reqtime_number(reqtime_kit_line, 0);
    reqtime_kit_pass(2000);
    reqtime_kit_send(0, "HTTP/1.1 200 OK\r\n\r\n");
    return reqtime_kit_close(0) == NULL ? 0 : number;
}

static void tapped(int64_t number) {
    const timetap tap = {.kind = TIMETAP_GO, .ended = TIMETAP_DRAWN, .numbers = {number, 0}, .answered_ms = {9, 0}, .drawn_ms = 9000};
    reqtime_tap(reqtime_kit_line, &tap);
}

static void t_a_tap_is_counted_as_a_tap_and_as_no_request(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_PAGE));
    tapped(looked());
    CHECK_EQ_U64(test, reqtime_kit_times.store.held, 2);
    CHECK_EQ_U64(test, taps_of(TODAY)->count, 0);
    CHECK(test, flushed());
    CHECK(test, taps_of(TODAY)->count == 1 && taps_of(TODAY)->unknown == 0 && taps_of(TODAY)->slow == 1);
    CHECK(test, taps_of(TODAY)->known_us == 9000000 && taps_of(TODAY)->server_us == 2000);
    CHECK_EQ_U64(test, seen()->requests, 1);
    CHECK_EQ_U64(test, counted(TODAY), 1);
    CHECK(test, reqtime_kit_end());
}

static bool taps_around_midnight(void) {
    int64_t before = looked();
    int64_t late;
    tapped(before);
    if (!flushed()) return false;
    reqtime_accepted(reqtime_kit_line, 1);
    reqtime_kit_take(1, "GET /look?at=/ HTTP/1.1\r\n\r\n");
    late = reqtime_number(reqtime_kit_line, 1);
    reqtime_kit_day();
    tapped(looked());
    tapped(before);
    if (!flushed()) return false;
    reqtime_kit_send(1, "HTTP/1.1 200 OK\r\n\r\n");
    if (reqtime_kit_close(1) == NULL) return false;
    tapped(late);
    tapped(looked());
    return flushed();
}

static void t_the_next_program_has_the_same_taps(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_PAGE) && taps_around_midnight());
    first = *seen();
    CHECK(test, taps_of(TODAY)->count == 1 && taps_of(TODAY)->unknown == 0);
    CHECK(test, taps_of(TODAY + 1)->count == 4 && taps_of(TODAY + 1)->unknown == 2);
    CHECK(test, again());
    catch_up();
    CHECK_EQ_I64(test, memcmp(first.days, seen()->days, sizeof first.days), 0);
    CHECK_EQ_I64(test, memcmp(first.answers, seen()->answers, sizeof first.answers), 0);
    CHECK(test, reqtime_kit_end());
}

static uint32_t taps_until_full(uint32_t most) {
    static const timetap tap = {.kind = TIMETAP_GO, .ended = TIMETAP_DRAWN};
    uint32_t taken = 0;
    while (taken < most) {
        uint32_t held = reqtime_kit_times.store.held;
        reqtime_tap(reqtime_kit_line, &tap);
        if (reqtime_kit_times.store.held == held) return taken;
        taken++;
        if (reqtime_kit_times.store.held == REQTIME_FLUSH_ROWS && !flushed()) return 0;
    }
    return taken;
}

static bool share_of(uint32_t taps) {
    if (!reqtime_kit_limits((uint64_t)taps * TIMEROW_BYTES * REQTIME_TAPS_SHARE, REQTIME_FOLDER_BYTES)) return false;
    reqtime_kit_line = reqtime_listen(&reqtime_kit_times, TIMEROW_CALL);
    return reqtime_kit_line != NULL;
}

static void t_taps_have_an_eighth_of_a_day_and_requests_the_rest(ctest_t *test) {
    const uint32_t share = 1000;
    uint32_t lost;
    uint64_t size;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL) && share_of(share));
    CHECK(test, taps_until_full(MANY * TURNS) <= share);
    CHECK_EQ_U64(test, taps_until_full(1), 0);
    CHECK(test, flushed());
    size = reqtime_kit_size(FILE_TODAY) / TIMEROW_BYTES;
    CHECK(test, size > share / 2 && size <= share);
    lost = reqtime_kit_times.store.lost;
    CHECK(test, lost > 0 && written(MANY));
    CHECK_EQ_U64(test, reqtime_kit_times.store.lost, lost);
    CHECK(test, reqtime_kit_end());
}

static void t_the_next_program_knows_the_taps_of_the_day(ctest_t *test) {
    const uint32_t share = 1000;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL) && share_of(share));
    CHECK(test, taps_until_full(MANY * TURNS) <= share);
    CHECK(test, flushed() && share_of(share));
    catch_up();
    CHECK_EQ_U64(test, taps_until_full(1), 0);
    reqtime_kit_day();
    CHECK_EQ_U64(test, taps_until_full(1), 1);
    CHECK(test, reqtime_kit_end());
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
    CHECK(test, reqtime_kit_end());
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
    CHECK(test, reqtime_kit_end());
}

CTEST_SUITE("reqtime_follow", {"a_row_is_counted_once_when_it_is_in_the_file", t_a_row_is_counted_once_when_it_is_in_the_file},
            {"the_next_program_has_the_same_sums", t_the_next_program_has_the_same_sums},
            {"a_long_file_is_read_in_pieces", t_a_long_file_is_read_in_pieces},
            {"the_sums_are_known_once_every_day_was_read", t_the_sums_are_known_once_every_day_was_read},
            {"a_day_that_cannot_be_read_at_the_start_leaves_the_sums_not_known", t_a_day_that_cannot_be_read_at_the_start_leaves_the_sums_not_known},
            {"the_day_that_cannot_be_read_is_told", t_the_day_that_cannot_be_read_is_told},
            {"sums_that_were_known_are_not_while_a_day_cannot_be_read", t_sums_that_were_known_are_not_while_a_day_cannot_be_read},
            {"a_tap_is_counted_as_a_tap_and_as_no_request", t_a_tap_is_counted_as_a_tap_and_as_no_request},
            {"the_next_program_has_the_same_taps", t_the_next_program_has_the_same_taps},
            {"taps_have_an_eighth_of_a_day_and_requests_the_rest", t_taps_have_an_eighth_of_a_day_and_requests_the_rest},
            {"the_next_program_knows_the_taps_of_the_day", t_the_next_program_knows_the_taps_of_the_day},
            {"a_torn_row_and_a_row_of_another_kind_are_passed_over", t_a_torn_row_and_a_row_of_another_kind_are_passed_over},
            {"a_row_of_yesterday_that_comes_late_is_counted", t_a_row_of_yesterday_that_comes_late_is_counted})

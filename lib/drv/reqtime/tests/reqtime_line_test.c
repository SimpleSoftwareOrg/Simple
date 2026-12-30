#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/reqtime/tests/reqtime_kit.h"

static const char ASKED[] = "POST /mcp HTTP/1.1\r\nHost: a\r\n\r\n{}";
static const char ANSWER[] = "HTTP/1.1 200 OK\r\ncontent-length: 5\r\n\r\nabcde";
static const char ANSWER_HEAD[] = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\n";

static uint64_t parts_of(const timerow *row) {
    return (uint64_t)row->wait_us + row->own_us + row->sync_us + row->outside_us + row->still_us + row->send_us;
}

static void spend(reqtime_class spent_in, uint64_t micros) {
    reqtime_class was = reqtime_enter(&reqtime_kit_times.book, spent_in);
    reqtime_kit_pass(micros);
    reqtime_leave(&reqtime_kit_times.book, was);
}

static const timerow *a_call_with_every_part(ctest_t *test) {
    uint32_t conn = reqtime_kit_connect();
    reqtime_mark begun;
    CHECK(test, reqtime_kit_take(conn, ASKED));
    reqtime_kit_pass(30);
    begun = reqtime_look(&reqtime_kit_times.book);
    reqtime_kit_pass(400);
    spend(REQTIME_SYNC, 5000);
    spend(REQTIME_OUTSIDE, 60000);
    reqtime_begun(reqtime_kit_line(), conn, &begun);
    reqtime_named(reqtime_kit_line(), conn, core_str_from_cstr("calendar.upcoming"));
    CHECK_EQ_I64(test, plis_wait(&reqtime_kit_listener, 7), PLIS_AGAIN);
    reqtime_kit_wire.send_us = 11;
    CHECK(test, reqtime_kit_send(conn, ANSWER));
    reqtime_kit_pass(900);
    return reqtime_kit_close(conn);
}

static void t_every_microsecond_of_a_call_is_in_one_part(ctest_t *test) {
    const timerow *row;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    row = a_call_with_every_part(test);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->wait_us, 30);
    CHECK_EQ_U64(test, row->own_us, 400);
    CHECK_EQ_U64(test, row->sync_us, 5000);
    CHECK_EQ_U64(test, row->outside_us, 60000);
    CHECK_EQ_U64(test, row->still_us, 7000);
    CHECK_EQ_U64(test, row->send_us, 11);
    CHECK_EQ_U64(test, row->whole_us, parts_of(row));
    CHECK_EQ_U64(test, row->syncs, 1);
    CHECK_EQ_U64(test, row->calls, 1);
    CHECK_EQ_MEM(test, row->name, row->name_bytes, "calendar.upcoming", 17);
}

static void t_a_call_tells_its_result_bytes_and_time(ctest_t *test) {
    const timerow *row;
    uint32_t conn;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    conn = reqtime_kit_connect();
    CHECK(test, reqtime_kit_take(conn, ASKED));
    CHECK(test, reqtime_kit_send(conn, ANSWER));
    row = reqtime_kit_close(conn);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->kind, TIMEROW_CALL);
    CHECK_EQ_U64(test, row->ended, TIMEROW_WHOLE);
    CHECK_EQ_U64(test, row->status, 200);
    CHECK_EQ_U64(test, row->failed, 0);
    CHECK_EQ_U64(test, row->bytes_in, sizeof ASKED - 1u);
    CHECK_EQ_U64(test, row->bytes_out, sizeof ANSWER - 1u);
    CHECK_EQ_I64(test, row->began_us, (REQTIME_KIT_WALL_S + INT64_C(5)) * 1000000);
}

static void t_a_failed_tool_is_told_and_only_for_calls(ctest_t *test) {
    static const char FAILED[] = "HTTP/1.1 200 OK\r\ncontent-length: 40\r\n\r\n{\"result\":{\"content\":[],\"isError\":true}}";
    static const timerow_kind kinds[] = {TIMEROW_CALL, TIMEROW_PAGE};
    for (uint32_t index = 0; index < 2; index++) {
        const timerow *row;
        uint32_t conn;
        CHECK(test, reqtime_kit_start(kinds[index]));
        conn = reqtime_kit_connect();
        CHECK(test, reqtime_kit_take(conn, ASKED));
        CHECK(test, reqtime_kit_send(conn, FAILED));
        row = reqtime_kit_close(conn);
        CHECK(test, row != NULL && row->failed == (index == 0 ? 1 : 0));
        CHECK(test, row != NULL && row->ended == TIMEROW_WHOLE);
    }
}

static timerow row_after(ctest_t *test, const char *answer) {
    static const timerow NONE;
    const timerow *row;
    uint32_t conn = reqtime_kit_connect();
    CHECK(test, reqtime_kit_take(conn, ASKED));
    reqtime_kit_pass(70);
    if (answer != NULL) CHECK(test, reqtime_kit_send(conn, answer) == (reqtime_kit_wire.takes >= 0));
    row = reqtime_kit_close(conn);
    CHECK(test, row != NULL);
    return row == NULL ? NONE : *row;
}

static void t_an_answer_cut_short_or_never_begun_is_told(ctest_t *test) {
    timerow row;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    row = row_after(test, ANSWER_HEAD);
    CHECK_EQ_U64(test, row.ended, TIMEROW_CUT);
    CHECK_EQ_U64(test, row.status, 200);
    row = row_after(test, NULL);
    CHECK_EQ_U64(test, row.ended, TIMEROW_UNANSWERED);
    CHECK_EQ_U64(test, row.status, 0);
    CHECK_EQ_U64(test, row.whole_us, 70);
    reqtime_kit_wire.takes = -EPIPE;
    row = row_after(test, ANSWER);
    CHECK_EQ_U64(test, row.ended, TIMEROW_UNANSWERED);
    CHECK_EQ_U64(test, row.bytes_out, 0);
}

static void t_a_connection_that_asks_nothing_leaves_no_row(ctest_t *test) {
    uint32_t conn;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    conn = reqtime_kit_connect();
    CHECK(test, reqtime_kit_close(conn) == NULL);
    CHECK_EQ_U64(test, reqtime_kit_times.store.held, 0);
    CHECK_EQ_U64(test, reqtime_kit_wire.closed, 1);
}

static void t_the_time_a_request_can_have_lain_unseen_is_told(ctest_t *test) {
    const timerow *row;
    uint32_t none = 0;
    uint32_t conn;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK_EQ_I64(test, plis_accept(&reqtime_kit_listener, &none), PLIS_AGAIN);
    reqtime_kit_pass(250000);
    conn = reqtime_kit_connect();
    CHECK(test, reqtime_kit_take(conn, ASKED));
    row = reqtime_kit_close(conn);
    CHECK(test, row != NULL && row->longest_us == 250000);
}

static void t_the_path_of_a_page_request_gives_its_kind(ctest_t *test) {
    static const struct {
        const char *asked;
        timerow_kind kind;
    } rows[] = {{"GET /look?at=/someone@example.org HTTP/1.1\r\n", TIMEROW_PAGE}, {"POST /press HTTP/1.1\r\n", TIMEROW_PRESS},
                {"GET /pic/12 HTTP/1.1\r\n", TIMEROW_PICTURE},   {"POST /receipt HTTP/1.1\r\n", TIMEROW_MEASUREMENT},
                {"GET /pic-ok?1 HTTP/1.1\r\n", TIMEROW_MEASUREMENT}, {"GET /app/0/club.js HTTP/1.1\r\n", TIMEROW_FILE},
                {"GET / HTTP/1.1\r\n", TIMEROW_FILE},           {"nothing", TIMEROW_FILE}};
    CHECK(test, reqtime_kit_start(TIMEROW_PAGE));
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        const timerow *row;
        uint32_t conn = reqtime_kit_connect();
        CHECK(test, reqtime_kit_take(conn, rows[index].asked));
        CHECK(test, reqtime_kit_send(conn, ANSWER));
        row = reqtime_kit_close(conn);
        CHECK(test, row != NULL && row->kind == rows[index].kind);
        CHECK(test, row != NULL && row->name_bytes == 0);
    }
}

static void closed_with(ctest_t *test, uint32_t conn, uint32_t whole_us, uint8_t name_bytes) {
    const timerow *row;
    CHECK(test, reqtime_kit_send(conn, ANSWER));
    row = reqtime_kit_close(conn);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->whole_us, whole_us);
    CHECK_EQ_U64(test, row->name_bytes, name_bytes);
}

static void t_two_connections_at_once_keep_their_own_times(ctest_t *test) {
    uint32_t first;
    uint32_t second;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    first = reqtime_kit_connect();
    second = reqtime_kit_connect();
    CHECK(test, first != second);
    CHECK(test, reqtime_kit_take(first, ASKED));
    reqtime_kit_pass(100);
    CHECK(test, reqtime_kit_take(second, ASKED));
    reqtime_named(reqtime_kit_line(), second, core_str_from_cstr("second"));
    reqtime_kit_pass(10);
    closed_with(test, second, 10, 6);
    closed_with(test, first, 110, 0);
}

static void t_the_listener_gets_its_own_seam_back(ctest_t *test) {
    const plis_sys_t *ours;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    ours = reqtime_kit_listener.sys;
    reqtime_unlisten(&reqtime_kit_times);
    CHECK(test, reqtime_kit_listener.sys == ours);
    CHECK_EQ_I64(test, plis_close(&reqtime_kit_listener), PLIS_OK);
    CHECK(test, reqtime_kit_limits(REQTIME_DAY_BYTES, REQTIME_FOLDER_BYTES));
    CHECK(test, reqtime_listen(&reqtime_kit_times, &reqtime_kit_listener, TIMEROW_CALL) != NULL);
    reqtime_unlisten(&reqtime_kit_times);
    CHECK(test, reqtime_kit_listener.sys == ours);
    CHECK(test, reqtime_listen(&reqtime_kit_times, NULL, TIMEROW_CALL) == NULL);
}

CTEST_SUITE("reqtime_line",
            {"every_microsecond_of_a_call_is_in_one_part", t_every_microsecond_of_a_call_is_in_one_part},
            {"a_call_tells_its_result_bytes_and_time", t_a_call_tells_its_result_bytes_and_time},
            {"a_failed_tool_is_told_and_only_for_calls", t_a_failed_tool_is_told_and_only_for_calls},
            {"an_answer_cut_short_or_never_begun_is_told", t_an_answer_cut_short_or_never_begun_is_told},
            {"a_connection_that_asks_nothing_leaves_no_row", t_a_connection_that_asks_nothing_leaves_no_row},
            {"the_time_a_request_can_have_lain_unseen_is_told", t_the_time_a_request_can_have_lain_unseen_is_told},
            {"the_path_of_a_page_request_gives_its_kind", t_the_path_of_a_page_request_gives_its_kind},
            {"two_connections_at_once_keep_their_own_times", t_two_connections_at_once_keep_their_own_times},
            {"the_listener_gets_its_own_seam_back", t_the_listener_gets_its_own_seam_back})

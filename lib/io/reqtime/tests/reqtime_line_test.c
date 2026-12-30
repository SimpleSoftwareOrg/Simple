#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/reqtime/tests/reqtime_kit.h"

enum { REFUSAL_BYTES = 256 };

static const char ASKED[] = "POST /mcp HTTP/1.1\r\nHost: a\r\n\r\n{}", ANSWER[] = "HTTP/1.1 200 OK\r\ncontent-length: 5\r\n\r\nabcde";
static const char ANSWER_HEAD[] = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\n";
static const char REFUSAL[] = "HTTP/1.1 200 OK\r\ncontent-length: 9\r\n\r\n{\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"%s\"}],\"isError\":true}}";

static uint64_t parts_of(const timerow *row) {
    return (uint64_t)row->wait_us + row->own_us + row->sync_us + row->outside_us + row->still_us + row->send_us + row->reader_us;
}

static void spend(reqtime_class spent_in, uint32_t micros) {
    reqtime_class was = reqtime_enter(&reqtime_kit_times.book, spent_in);
    reqtime_kit_pass(micros);
    reqtime_leave(&reqtime_kit_times.book, was);
}

static const timerow *a_call_with_every_part(void) {
    const uint32_t conn = 3;
    reqtime_mark begun;
    reqtime_accepted(reqtime_kit_line, conn);
    reqtime_kit_take(conn, ASKED);
    reqtime_kit_pass(30);
    begun = reqtime_look(&reqtime_kit_times.book);
    reqtime_kit_pass(400);
    spend(REQTIME_SYNC, 5000);
    spend(REQTIME_OUTSIDE, 60000);
    reqtime_begun(reqtime_kit_line, conn, &begun);
    reqtime_named(reqtime_kit_line, conn, core_str_from_cstr("calendar.upcoming"));
    reqtime_waiting(reqtime_kit_line);
    reqtime_kit_pass(7000);
    reqtime_waited(reqtime_kit_line);
    reqtime_sending(reqtime_kit_line, conn, core_str_from_cstr(ANSWER));
    reqtime_kit_pass(11);
    reqtime_sent(reqtime_kit_line, conn, core_str_from_cstr(ANSWER));
    reqtime_kit_pass(900);
    return reqtime_kit_close(conn);
}

static void t_somebody_waits_from_the_first_byte_to_the_last(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK(test, reqtime_nobody_waits(&reqtime_kit_times));
    reqtime_accepted(reqtime_kit_line, 0);
    reqtime_accepted(reqtime_kit_line, REQTIME_CONNS - 1);
    CHECK(test, reqtime_nobody_waits(&reqtime_kit_times));
    reqtime_kit_take(REQTIME_CONNS - 1, ASKED);
    CHECK(test, !reqtime_nobody_waits(&reqtime_kit_times));
    reqtime_sending(reqtime_kit_line, REQTIME_CONNS - 1, core_str_from_cstr(ANSWER));
    reqtime_sent(reqtime_kit_line, REQTIME_CONNS - 1, core_str_from_cstr(ANSWER_HEAD));
    CHECK(test, !reqtime_nobody_waits(&reqtime_kit_times));
    reqtime_sent(reqtime_kit_line, REQTIME_CONNS - 1, core_str_from_cstr("abcde"));
    CHECK(test, reqtime_nobody_waits(&reqtime_kit_times));
    reqtime_kit_take(0, ASKED);
    CHECK(test, !reqtime_nobody_waits(&reqtime_kit_times));
    reqtime_closing(reqtime_kit_line, 0);
    CHECK(test, reqtime_nobody_waits(&reqtime_kit_times));
    CHECK(test, reqtime_kit_end());
}

static void t_every_microsecond_of_a_call_is_in_one_part(ctest_t *test) {
    const timerow *row;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    row = a_call_with_every_part();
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
    CHECK(test, reqtime_kit_end());
}

static void t_a_call_tells_its_result_bytes_and_time(ctest_t *test) {
    const timerow *row;
    const uint32_t conn = 0;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_accepted(reqtime_kit_line, conn);
    reqtime_kit_take(conn, ASKED);
    reqtime_kit_send(conn, ANSWER);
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
    CHECK(test, reqtime_kit_end());
}

static void t_a_failed_tool_is_told_and_only_for_calls(ctest_t *test) {
    static const char FAILED[] = "HTTP/1.1 200 OK\r\ncontent-length: 40\r\n\r\n{\"result\":{\"content\":[],\"isError\":true}}";
    static const timerow_kind kinds[] = {TIMEROW_CALL, TIMEROW_PAGE};
    for (uint32_t index = 0; index < 2; index++) {
        const timerow *row;
        const uint32_t conn = 0;
        CHECK(test, reqtime_kit_start(kinds[index]));
        reqtime_accepted(reqtime_kit_line, conn);
        reqtime_kit_take(conn, ASKED);
        reqtime_kit_send(conn, FAILED);
        row = reqtime_kit_close(conn);
        CHECK(test, row != NULL && row->failed == (index == 0 ? 1 : 0));
        CHECK(test, row != NULL && row->ended == TIMEROW_WHOLE);
        CHECK(test, reqtime_kit_end());
    }
}

static void offer(const char *bytes, size_t taken) {
    core_str_t offered = core_str_from_cstr(bytes);
    reqtime_sending(reqtime_kit_line, 0, offered);
    if (taken > 0) reqtime_sent(reqtime_kit_line, 0, (core_str_t){offered.ptr, taken});
}

static void t_a_failed_tool_is_told_however_the_answer_is_cut(ctest_t *test) {
    static const char WHOLE[] = "HTTP/1.1 200 OK\r\ncontent-length: 40\r\n\r\n{\"result\":{\"content\":[],\"isError\":true}}";
    static char first[sizeof WHOLE];
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    for (size_t cut = 1; cut < sizeof WHOLE - 1u; cut++) {
        const timerow *row;
        const bool in_two_buffers = cut % 2 == 0;
        reqtime_kit_times.store.held = 0;
        memcpy(first, WHOLE, sizeof first);
        if (in_two_buffers) first[cut] = '\0';
        reqtime_accepted(reqtime_kit_line, 0);
        reqtime_kit_take(0, ASKED);
        offer(first, cut);
        offer(WHOLE + cut, 0);
        offer(WHOLE + cut, sizeof WHOLE - 1u - cut);
        row = reqtime_kit_close(0);
        CHECK(test, row != NULL && row->failed == 1);
    }
    CHECK(test, reqtime_kit_end());
}

static uint8_t failed_with(ctest_t *test, const char *words, bool in_two_buffers) {
    char answer[REFUSAL_BYTES];
    const timerow *row;
    const int bytes = snprintf(answer, sizeof answer, REFUSAL, words);
    const size_t cut = in_two_buffers && bytes > 16 ? (size_t)bytes - 16u : (size_t)(bytes > 0 ? bytes : 0);
    CHECK(test, bytes > 0 && (size_t)bytes < sizeof answer);
    reqtime_kit_times.store.held = 0;
    reqtime_accepted(reqtime_kit_line, 0);
    reqtime_kit_take(0, ASKED);
    reqtime_sending(reqtime_kit_line, 0, (core_str_t){answer, cut});
    reqtime_sent(reqtime_kit_line, 0, (core_str_t){answer, cut});
    if (cut < (size_t)bytes) offer(answer + cut, (size_t)bytes - cut);
    row = reqtime_kit_close(0);
    CHECK(test, row != NULL && row->status == 200);
    return row == NULL ? UINT8_MAX : row->failed;
}

static void t_the_fault_of_the_caller_is_no_failure(ctest_t *test) {
    static const char *const words[] = {
        "Invalid: malformed JSON arguments.", "Bad argument system: it must be a string.", "Not found: there is no case 7.", "Refused: caller not permitted.",
        "Refused: only owners can open a case; nothing was changed.", "Refused: you may not do this; nothing was shown or changed.",
        "Refused: the sign-in has expired or is not valid yet."};
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        CHECK_EQ_U64(test, failed_with(test, words[index], false), 0);
        CHECK_EQ_U64(test, failed_with(test, words[index], true), 0);
    }
    CHECK(test, reqtime_kit_end());
}

static void t_our_own_fault_and_words_nobody_knows_are_failures(ctest_t *test) {
    static const char *const words[] = {
        "The server did not finish this call in time. Whether it took effect is unknown; check before trying again.",
        "Refused: the list of payment requests is full (2048); nothing changed.", "the change could not be recorded", "the bank tools are not available.",
        "Refused: the figures could not be computed; nothing changed.", "Refused: the server cannot check sign-ins right now. Try again in a minute.",
        "Refused: this service token may not use this action.", "Refused: this service token is not allowed here.",
        "the note says: Not found: there is no case 7.", "", "Not"};
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        CHECK_EQ_U64(test, failed_with(test, words[index], false), 1);
        CHECK_EQ_U64(test, failed_with(test, words[index], true), 1);
    }
    CHECK(test, reqtime_kit_end());
}

static void t_a_tool_that_speaks_of_an_error_and_goes_on_did_not_fail(ctest_t *test) {
    static const char AFTER[] = "0123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789";
    const timerow *row;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_accepted(reqtime_kit_line, 0);
    reqtime_kit_take(0, ASKED);
    reqtime_kit_send(0, "HTTP/1.1 200 OK\r\ncontent-length: 114\r\n\r\n\"isError\":true");
    reqtime_kit_send(0, AFTER);
    row = reqtime_kit_close(0);
    CHECK(test, row != NULL && row->failed == 0);
    CHECK(test, reqtime_kit_end());
}

static void t_a_slow_reader_is_told_apart_from_a_slow_program(ctest_t *test) {
    const timerow *row;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_accepted(reqtime_kit_line, 0);
    reqtime_kit_take(0, ASKED);
    offer(ANSWER, 5);
    reqtime_kit_pass(300);
    spend(REQTIME_OUTSIDE, 20);
    reqtime_waiting(reqtime_kit_line);
    reqtime_kit_pass(5000000);
    reqtime_waited(reqtime_kit_line);
    offer(ANSWER + 5, sizeof ANSWER - 6u);
    spend(REQTIME_STILL, 70);
    row = reqtime_kit_close(0);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->reader_us, 5000000);
    CHECK_EQ_U64(test, row->send_us, 320);
    CHECK_EQ_U64(test, row->still_us, 0);
    CHECK_EQ_U64(test, row->whole_us, parts_of(row));
    CHECK(test, reqtime_kit_end());
}

static void t_nothing_after_the_answer_began_changes_the_request(ctest_t *test) {
    const timerow *row;
    reqtime_mark late;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_accepted(reqtime_kit_line, 0);
    reqtime_kit_take(0, ASKED);
    reqtime_kit_pass(40);
    offer(ANSWER, 5);
    reqtime_kit_pass(900);
    reqtime_kit_take(0, ASKED);
    late = reqtime_look(&reqtime_kit_times.book);
    reqtime_begun(reqtime_kit_line, 0, &late);
    reqtime_begins(reqtime_kit_line, 0);
    offer(ANSWER + 5, sizeof ANSWER - 6u);
    row = reqtime_kit_close(0);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->bytes_in, sizeof ASKED - 1u);
    CHECK_EQ_U64(test, row->whole_us, 940);
    CHECK_EQ_U64(test, row->wait_us, 0);
    CHECK_EQ_U64(test, row->own_us, 40);
    CHECK(test, reqtime_kit_end());
}

static void t_a_run_that_began_before_the_request_is_not_its_begin(ctest_t *test) {
    const timerow *row;
    reqtime_mark early;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_accepted(reqtime_kit_line, 0);
    early = reqtime_look(&reqtime_kit_times.book);
    reqtime_kit_pass(500);
    reqtime_kit_take(0, ASKED);
    reqtime_kit_pass(60);
    reqtime_begun(reqtime_kit_line, 0, &early);
    reqtime_kit_send(0, ANSWER);
    row = reqtime_kit_close(0);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->own_us, 60);
    CHECK_EQ_U64(test, row->whole_us, parts_of(row));
    CHECK(test, reqtime_kit_end());
}

static timerow row_after(ctest_t *test, const char *answer) {
    static const timerow NONE;
    const timerow *row;
    reqtime_accepted(reqtime_kit_line, 0);
    reqtime_kit_take(0, ASKED);
    reqtime_kit_pass(70);
    if (answer != NULL) reqtime_kit_send(0, answer);
    row = reqtime_kit_close(0);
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
    row = row_after(test, "HTTP/1.1 200 OK\r\n\r\nab");
    CHECK_EQ_U64(test, row.ended, TIMEROW_UNKNOWN);
    CHECK_EQ_U64(test, row.bytes_out, 21);
    CHECK(test, reqtime_kit_end());
}

static void t_a_send_that_fails_is_no_answer(ctest_t *test) {
    const timerow *row;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_accepted(reqtime_kit_line, 0);
    reqtime_kit_take(0, ASKED);
    reqtime_sending(reqtime_kit_line, 0, core_str_from_cstr(ANSWER));
    row = reqtime_kit_close(0);
    CHECK(test, row != NULL && row->ended == TIMEROW_UNANSWERED && row->bytes_out == 0);
    CHECK(test, reqtime_kit_end());
}

static void t_a_connection_that_asks_nothing_leaves_no_row(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_accepted(reqtime_kit_line, 0);
    CHECK(test, reqtime_kit_close(0) == NULL);
    CHECK(test, reqtime_kit_close(REQTIME_CONNS) == NULL);
    CHECK_EQ_U64(test, reqtime_kit_times.store.held, 0);
    CHECK(test, reqtime_kit_end());
}

static void t_the_time_a_request_can_have_lain_unseen_is_told(ctest_t *test) {
    const timerow *row;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_nobody(reqtime_kit_line);
    reqtime_kit_pass(250000);
    reqtime_accepted(reqtime_kit_line, 0);
    reqtime_kit_take(0, ASKED);
    row = reqtime_kit_close(0);
    CHECK(test, row != NULL && row->longest_us == 250000);
    CHECK(test, reqtime_kit_end());
}

static void t_the_path_of_a_page_request_gives_its_kind(ctest_t *test) {
    static const struct {
        const char *asked;
        timerow_kind kind;
    } rows[] = {{"GET /look?at=/someone@example.org HTTP/1.1\r\n", TIMEROW_PAGE}, {"POST /press HTTP/1.1\r\n", TIMEROW_PRESS},
                {"GET /pic/12 HTTP/1.1\r\n", TIMEROW_PICTURE},   {"POST /receipt HTTP/1.1\r\n", TIMEROW_MEASUREMENT},
                {"GET /pic-ok?1 HTTP/1.1\r\n", TIMEROW_MEASUREMENT}, {"GET /app/0/club.js HTTP/1.1\r\n", TIMEROW_FILE},
                {"GET /look?mark HTTP/1.1\r\n", TIMEROW_MEASUREMENT}, {"GET /look?marks HTTP/1.1\r\n", TIMEROW_PAGE},
                {"GET /look?again=1&at=/system HTTP/1.1\r\n", TIMEROW_MEASUREMENT}, {"GET /look?again=2&at=/ HTTP/1.1\r\n", TIMEROW_PAGE},
                {"GET / HTTP/1.1\r\n", TIMEROW_FILE},           {"nothing", TIMEROW_FILE}};
    CHECK(test, reqtime_kit_start(TIMEROW_PAGE));
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        const timerow *row;
        const uint32_t conn = 0;
        reqtime_accepted(reqtime_kit_line, conn);
        reqtime_kit_take(conn, rows[index].asked);
        reqtime_kit_send(conn, ANSWER);
        row = reqtime_kit_close(conn);
        CHECK(test, row != NULL && row->kind == rows[index].kind);
        CHECK(test, row != NULL && row->name_bytes == 0);
    }
    CHECK(test, reqtime_kit_end());
}

static void closed_with(ctest_t *test, uint32_t conn, uint32_t whole_us, uint8_t name_bytes) {
    const timerow *row;
    reqtime_kit_send(conn, ANSWER);
    row = reqtime_kit_close(conn);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->whole_us, whole_us);
    CHECK_EQ_U64(test, row->name_bytes, name_bytes);
}

static void t_two_connections_at_once_keep_their_own_times(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_accepted(reqtime_kit_line, 0);
    reqtime_accepted(reqtime_kit_line, 1);
    reqtime_kit_take(0, ASKED);
    reqtime_kit_pass(100);
    reqtime_kit_take(1, ASKED);
    reqtime_named(reqtime_kit_line, 1, core_str_from_cstr("second"));
    reqtime_kit_pass(10);
    closed_with(test, 1, 10, 6);
    closed_with(test, 0, 110, 0);
    CHECK(test, reqtime_kit_end());
}

static void t_a_listener_without_a_line_is_not_measured(ctest_t *test) {
    const reqtime_mark none = {.at_us = 0};
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_nobody(NULL);
    reqtime_accepted(NULL, 0);
    reqtime_taken(NULL, 0, core_str_from_cstr(ASKED));
    reqtime_sending(NULL, 0, core_str_from_cstr(ANSWER));
    reqtime_sent(NULL, 0, core_str_from_cstr("x"));
    reqtime_waiting(NULL);
    reqtime_waited(NULL);
    reqtime_begun(NULL, 0, &none);
    reqtime_begins(NULL, 0);
    reqtime_named(NULL, 0, core_str_from_cstr("x"));
    reqtime_closing(NULL, 0);
    CHECK_EQ_U64(test, reqtime_kit_times.store.held, 0);
    CHECK(test, reqtime_kit_end());
}

static void t_there_is_a_line_for_each_listener_and_no_more(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    for (uint32_t line = 1; line < REQTIME_LINES; line++) CHECK(test, reqtime_listen(&reqtime_kit_times, TIMEROW_CALL) != NULL);
    CHECK(test, reqtime_listen(&reqtime_kit_times, TIMEROW_CALL) == NULL);
    CHECK(test, reqtime_kit_end());
}

static int64_t number_taken(uint32_t conn) {
    reqtime_accepted(reqtime_kit_line, conn);
    reqtime_kit_take(conn, ASKED);
    return reqtime_number(reqtime_kit_line, conn);
}

static void t_the_number_is_the_first_byte_and_the_row_has_it(ctest_t *test) {
    const timerow *row;
    int64_t number;
    CHECK(test, reqtime_kit_start(TIMEROW_PAGE));
    reqtime_accepted(reqtime_kit_line, 2);
    CHECK_EQ_I64(test, reqtime_number(reqtime_kit_line, 2), 0);
    reqtime_kit_take(2, "GET /look HT");
    number = reqtime_number(reqtime_kit_line, 2);
    CHECK_EQ_I64(test, number, (REQTIME_KIT_WALL_S + INT64_C(5)) * 1000000);
    reqtime_kit_pass(700);
    reqtime_kit_take(2, "TP/1.1\r\n\r\n");
    CHECK_EQ_I64(test, reqtime_number(reqtime_kit_line, 2), number);
    reqtime_kit_send(2, ANSWER);
    row = reqtime_kit_close(2);
    CHECK(test, row != NULL && row->began_us == number);
    CHECK_EQ_I64(test, reqtime_number(reqtime_kit_line, 2), 0);
    CHECK_EQ_I64(test, reqtime_number(NULL, 0), 0);
    CHECK_EQ_I64(test, reqtime_number(reqtime_kit_line, REQTIME_CONNS), 0);
    CHECK(test, reqtime_kit_end());
}

static void t_no_two_requests_have_one_number(ctest_t *test) {
    int64_t last = 0;
    CHECK(test, reqtime_kit_start(TIMEROW_PAGE));
    for (uint32_t round = 0; round < 40; round++) {
        int64_t number = number_taken(round % 8);
        CHECK(test, number > last);
        last = number;
        if (round == 20) reqtime_kit_pass(5000);
        if (round == 30) reqtime_kit_wall_back(3000000);
        CHECK(test, reqtime_kit_close(round % 8) != NULL);
    }
    CHECK(test, reqtime_kit_end());
}

static void t_a_clock_set_back_is_waited_for(ctest_t *test) {
    int64_t first;
    CHECK(test, reqtime_kit_start(TIMEROW_PAGE));
    first = number_taken(0);
    reqtime_kit_wall_back(3000000);
    CHECK_EQ_I64(test, number_taken(1), first + 1);
    reqtime_kit_pass(4000000);
    CHECK_EQ_I64(test, number_taken(2), first + 1000000);
    CHECK(test, reqtime_kit_end());
}

static void t_a_tap_is_kept_with_the_time_at_which_it_was_told(ctest_t *test) {
    const timetap told = {.kind = TIMETAP_GO, .ended = TIMETAP_DRAWN, .numbers = {77, 0}, .drawn_ms = 171};
    const timerow *held = reqtime_kit_times.store.rows;
    unsigned char bytes[TIMEROW_BYTES];
    timetap found;
    CHECK(test, reqtime_kit_start(TIMEROW_PAGE));
    reqtime_kit_pass(9000);
    reqtime_tap(NULL, &told);
    reqtime_tap(reqtime_kit_line, &told);
    CHECK_EQ_U64(test, reqtime_kit_times.store.held, 1);
    memcpy(bytes, held, sizeof bytes);
    CHECK(test, timetap_read(bytes, &found));
    CHECK_EQ_I64(test, found.told_us, (REQTIME_KIT_WALL_S + INT64_C(5)) * 1000000 + 9000);
    CHECK(test, found.numbers[0] == 77 && found.drawn_ms == 171 && found.kind == TIMETAP_GO);
    CHECK_EQ_U64(test, reqtime_flush(&reqtime_kit_times), REQTIME_KEPT);
    CHECK_EQ_U64(test, reqtime_kit_size("times-2027-01-15.rows"), TIMEROW_BYTES);
    CHECK(test, reqtime_kit_end());
}

CTEST_SUITE("reqtime_line",
            {"somebody_waits_from_the_first_byte_to_the_last", t_somebody_waits_from_the_first_byte_to_the_last},
            {"the_number_is_the_first_byte_and_the_row_has_it", t_the_number_is_the_first_byte_and_the_row_has_it},
            {"no_two_requests_have_one_number", t_no_two_requests_have_one_number},
            {"a_clock_set_back_is_waited_for", t_a_clock_set_back_is_waited_for},
            {"a_tap_is_kept_with_the_time_at_which_it_was_told", t_a_tap_is_kept_with_the_time_at_which_it_was_told},
            {"a_failed_tool_is_told_however_the_answer_is_cut", t_a_failed_tool_is_told_however_the_answer_is_cut},
            {"a_tool_that_speaks_of_an_error_and_goes_on_did_not_fail", t_a_tool_that_speaks_of_an_error_and_goes_on_did_not_fail},
            {"the_fault_of_the_caller_is_no_failure", t_the_fault_of_the_caller_is_no_failure},
            {"our_own_fault_and_words_nobody_knows_are_failures", t_our_own_fault_and_words_nobody_knows_are_failures},
            {"a_slow_reader_is_told_apart_from_a_slow_program", t_a_slow_reader_is_told_apart_from_a_slow_program},
            {"nothing_after_the_answer_began_changes_the_request", t_nothing_after_the_answer_began_changes_the_request},
            {"a_run_that_began_before_the_request_is_not_its_begin", t_a_run_that_began_before_the_request_is_not_its_begin},
            {"every_microsecond_of_a_call_is_in_one_part", t_every_microsecond_of_a_call_is_in_one_part},
            {"a_call_tells_its_result_bytes_and_time", t_a_call_tells_its_result_bytes_and_time},
            {"a_failed_tool_is_told_and_only_for_calls", t_a_failed_tool_is_told_and_only_for_calls},
            {"an_answer_cut_short_or_never_begun_is_told", t_an_answer_cut_short_or_never_begun_is_told},
            {"a_connection_that_asks_nothing_leaves_no_row", t_a_connection_that_asks_nothing_leaves_no_row},
            {"the_time_a_request_can_have_lain_unseen_is_told", t_the_time_a_request_can_have_lain_unseen_is_told},
            {"the_path_of_a_page_request_gives_its_kind", t_the_path_of_a_page_request_gives_its_kind},
            {"two_connections_at_once_keep_their_own_times", t_two_connections_at_once_keep_their_own_times},
            {"a_send_that_fails_is_no_answer", t_a_send_that_fails_is_no_answer},
            {"a_listener_without_a_line_is_not_measured", t_a_listener_without_a_line_is_not_measured},
            {"there_is_a_line_for_each_listener_and_no_more", t_there_is_a_line_for_each_listener_and_no_more})

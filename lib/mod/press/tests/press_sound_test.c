#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/press/tests/press_bench.h"
#include "lib/view/rows/rows.h"

static unsigned char press_args_buf[4097];
static press_settings press_sound_settings;
static press_state press_sound_state;

static void press_check_silent(ctest_t *test, const press_asked *event, uint32_t tail_bytes, bool stored) {
    CHECK_EQ_I64(test, press_bench_send_asked(event, press_args_buf, tail_bytes, stored), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&press_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, press_bench_book()->used_count, 0);
}

static void press_check_refused(ctest_t *test, const press_asked *event, uint16_t req_kind) {
    ev_head head;
    const unsigned char *payload = NULL;
    press_answered answer;
    CHECK_EQ_I64(test, press_bench_send_asked(event, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_count_kind(req_kind), 0);
    CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_ANSWERED), 1);
    CHECK(test, press_bench_get_output(PRESS_BENCH_ANSWERED, 0, &head, &payload));
    memcpy(&answer, payload, sizeof answer);
    CHECK_EQ_U64(test, answer.outcome, 2);
    CHECK_EQ_U64(test, answer.conn, event->conn);
    CHECK_EQ_MEM(test, answer.number, 16, event->number, 16);
}

static void press_check_unsound_meta(ctest_t *test) {
    press_asked bad = press_bench_asked(6, 3, 7, 0);
    press_check_silent(test, &bad, 0, true);
    bad = press_bench_asked(7, 3, 7, 10);
    bad.family = 0;
    press_check_silent(test, &bad, 0, true);
    bad = press_bench_asked(8, 3, 7, 10);
    bad.action = 1024;
    press_check_silent(test, &bad, 0, true);
    bad = press_bench_asked(9, 3, 7, 10);
    bad.kind = 3;
    press_check_silent(test, &bad, 0, true);
    bad = press_bench_asked(10, 3, 7, 10);
    bad.signin = 1;
    press_check_silent(test, &bad, 0, true);
}

static void t_press_unsound_event_passed_over(ctest_t *test) {
    press_asked bad;
    press_bench_default_settings(&press_sound_settings);
    CHECK(test, press_bench_open(&press_sound_settings));
    memset(press_args_buf, 'z', sizeof press_args_buf);
    bad = press_bench_asked(1, 3, 7, 10);
    memset(bad.number, 0, 16);
    press_check_silent(test, &bad, 0, false);
    bad = press_bench_asked(2, 3, 7, 10);
    bad.conn &= ~(UINT64_C(1) << 63);
    press_check_silent(test, &bad, 0, false);
    bad = press_bench_asked(3, 3, 7, 10);
    bad.starts = 4;
    press_check_silent(test, &bad, 0, false);
    bad = press_bench_asked(4, 3, 7, 10);
    bad.args_bytes = 4097;
    press_check_silent(test, &bad, 4097, false);
    bad = press_bench_asked(5, 3, 7, 10);
    bad.args_bytes = 8;
    CHECK(test, press_state_init(&press_sound_state, &press_sound_settings));
    press_bench_direct_asked(&press_sound_state, &bad, press_args_buf, 7);
    CHECK_EQ_U64(test, press_bench_direct_result()->reserves, 0);
    press_check_unsound_meta(test);
}

static void t_press_connection_is_never_a_look(ctest_t *test) {
    const uint64_t ends[2] = {1, 1073741823};
    for (uint32_t index = 0; index < 2; index++) {
        press_asked event = press_bench_asked(1, ends[index], UINT32_MAX, 10);
        CHECK(test, press_conn_valid(event.conn, ends[index]) && !rows_looked(event.conn));
        CHECK(test, !press_conn_valid(event.conn | (UINT64_C(1) << 62), ends[index]));
        CHECK(test, rows_looked(event.conn | (UINT64_C(1) << 62)));
    }
    CHECK(test, !press_conn_valid((UINT64_C(1) << 63) | (UINT64_C(1073741824) << 32), 1073741824));
    CHECK(test, !press_conn_valid(UINT64_C(1) << 63, 0));
}

static void t_press_starts_end_at_their_border(ctest_t *test) {
    press_asked last = press_bench_asked(1, 1073741823, UINT32_MAX, 10);
    press_asked beyond = press_bench_asked(2, 1073741823, 1, 10);
    beyond.starts = 1073741824;
    beyond.conn = (UINT64_C(1) << 63) | (UINT64_C(1073741824) << 32) | 1u;
    press_bench_default_settings(&press_sound_settings);
    CHECK(test, press_bench_open(&press_sound_settings));
    press_check_silent(test, &beyond, 0, true);
    CHECK_EQ_I64(test, press_bench_send_asked(&last, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_REQUEST_1), 1);
    CHECK_EQ_I64(test, press_lookup(press_bench_book(), last.number, 10), PRESS_STATUS_OPEN);
}

static void t_press_missing_row_calls_nothing(ctest_t *test) {
    press_asked event = press_bench_asked(10, 1, 1, 5);
    press_bench_default_settings(&press_sound_settings);
    CHECK(test, press_bench_open(&press_sound_settings));
    event.family = 99;
    event.action = 99;
    press_check_refused(test, &event, PRESS_BENCH_REQUEST_1);
    CHECK_EQ_I64(test, press_lookup(press_bench_book(), event.number, 5), PRESS_STATUS_REFUSED);
    event = press_bench_asked(11, 1, 2, 5);
    event.family = PRESS_BENCH_FAM_NOTE;
    event.action = PRESS_BENCH_ACT_BAD_SYSTEM;
    press_check_refused(test, &event, PRESS_BENCH_REQUEST_1);
}

static void t_press_at_once_needs_flag(ctest_t *test) {
    press_asked event = press_bench_asked(20, 1, 1, 5);
    press_bench_default_settings(&press_sound_settings);
    CHECK(test, press_bench_open(&press_sound_settings));
    event.kind = PRESS_KIND_AT_ONCE;
    press_check_refused(test, &event, PRESS_BENCH_REQUEST_1);
    event = press_bench_asked(21, 1, 2, 5);
    event.action = PRESS_BENCH_ACT_READ;
    event.kind = PRESS_KIND_AT_ONCE;
    CHECK_EQ_I64(test, press_bench_send_asked(&event, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_REQUEST_1), 1);
    CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_ANSWERED), 0);
}

static void press_check_args_length(ctest_t *test, uint32_t number_val, uint32_t len) {
    press_asked event = press_bench_asked(number_val, 2, number_val, 8);
    ev_head head;
    const unsigned char *payload = NULL;
    call_request req;
    event.args_bytes = len;
    for (uint32_t index = 0; index < len; index++) press_args_buf[index] = (unsigned char)((index * 37u + number_val) & 0xFFu);
    CHECK_EQ_I64(test, press_bench_send_asked(&event, press_args_buf, len, false), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_REQUEST_1), 1);
    CHECK(test, press_bench_get_output(PRESS_BENCH_REQUEST_1, 0, &head, &payload));
    CHECK_EQ_U64(test, head.len, 32u + len);
    memcpy(&req, payload, sizeof req);
    CHECK_EQ_U64(test, req.ticket.conn, event.conn);
    CHECK_EQ_U64(test, req.ticket.person, 8);
    CHECK_EQ_U64(test, req.ticket.tool, 5);
    CHECK_EQ_U64(test, req.ticket.caller, 1);
    CHECK_EQ_U64(test, req.starts, 2);
    CHECK_EQ_U64(test, req.args_bytes, len);
    CHECK_EQ_MEM(test, payload + 32, len, press_args_buf, len);
}

static void t_press_arguments_byte_for_byte(ctest_t *test) {
    press_bench_default_settings(&press_sound_settings);
    CHECK(test, press_bench_open(&press_sound_settings));
    press_check_args_length(test, 30, 0);
    press_check_args_length(test, 31, 1);
    press_check_args_length(test, 32, 4096);
}

static void t_press_table_numbers_fixed(ctest_t *test) {
    const uint16_t families[4] = {10, 10, 20, 20};
    const uint16_t actions[4] = {101, 102, 201, 202};
    press_bench_default_settings(&press_sound_settings);
    CHECK_EQ_U64(test, press_sound_settings.row_count, 4);
    for (uint32_t index = 0; index < 4; index++) {
        CHECK_EQ_U64(test, press_sound_settings.rows[index].family, families[index]);
        CHECK_EQ_U64(test, press_sound_settings.rows[index].action, actions[index]);
        for (uint32_t earlier = 0; earlier < index; earlier++) {
            bool same = press_sound_settings.rows[index].family == press_sound_settings.rows[earlier].family &&
                        press_sound_settings.rows[index].action == press_sound_settings.rows[earlier].action;
            CHECK(test, !same);
        }
    }
    CHECK(test, !press_settings_add(&press_sound_settings, &press_sound_settings.rows[0]));
}

CTEST_SUITE("press_sound",
            {"an_event_that_is_not_sound_is_passed_over", t_press_unsound_event_passed_over},
            {"the_connection_of_a_press_is_never_a_look", t_press_connection_is_never_a_look},
            {"starts_end_at_their_border", t_press_starts_end_at_their_border},
            {"a_row_that_is_not_in_the_table_calls_nothing", t_press_missing_row_calls_nothing},
            {"at_once_needs_its_flag", t_press_at_once_needs_flag},
            {"the_arguments_arrive_byte_for_byte", t_press_arguments_byte_for_byte},
            {"family_and_action_numbers_stay_fixed", t_press_table_numbers_fixed})

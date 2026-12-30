#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/press/tests/press_bench.h"

static press_settings press_book_settings;

static void press_open_many(ctest_t *test, uint32_t count, uint64_t starts) {
    for (uint32_t index = 1; index <= count; index++) {
        press_asked event = press_bench_asked(index, starts, index, 10);
        CHECK_EQ_I64(test, press_bench_send_asked(&event, NULL, 0, false), EVTEST_OK);
        CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_REQUEST_1), 1);
    }
}

static void press_send_waits(ctest_t *test, uint32_t number_val, uint64_t starts, uint32_t counter) {
    press_asked event = press_bench_asked(number_val, starts, counter, 10);
    press_answered waits;
    memset(&waits, 0, sizeof waits);
    memcpy(waits.number, event.number, 16);
    waits.conn = event.conn;
    waits.outcome = 4;
    CHECK_EQ_I64(test, press_bench_send_asked(&event, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_fold_answered(&waits), EVTEST_OK);
}

static void t_press_one_number_one_call(ctest_t *test) {
    press_asked event = press_bench_asked(1, 1, 1, 10);
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    CHECK_EQ_I64(test, press_bench_send_asked(&event, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_REQUEST_1), 1);
    for (uint32_t step = 2; step <= 50; step++) {
        CHECK_EQ_I64(test, press_bench_start(step), EVTEST_OK);
        CHECK_EQ_I64(test, press_bench_send_asked(&event, NULL, 0, false), EVTEST_OK);
        CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_REQUEST_1), 0);
        CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_ANSWERED), 0);
    }
    CHECK_EQ_I64(test, press_bench_status(&event, 10), PRESS_STATUS_NOT_KNOWN);
}

static void t_press_connection_of_another_press(ctest_t *test) {
    press_asked first = press_bench_asked(1, 1, 7, 10);
    press_asked second = press_bench_asked(2, 1, 7, 10);
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    CHECK_EQ_I64(test, press_bench_send_asked(&first, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_send_asked(&second, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_REQUEST_1), 0);
    CHECK_EQ_I64(test, press_bench_status(&second, 10), PRESS_STATUS_UNKNOWN);
    CHECK_EQ_I64(test, press_bench_send_reply(first.conn, 0, false), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_status(&first, 10), PRESS_STATUS_DONE);
}

static void t_press_number_belongs_to_person(ctest_t *test) {
    press_asked event = press_bench_asked(1, 1, 1, 42);
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    CHECK_EQ_I64(test, press_bench_send_asked(&event, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_status(&event, 42), PRESS_STATUS_OPEN);
    CHECK_EQ_I64(test, press_bench_status(&event, 43), PRESS_STATUS_UNKNOWN);
    CHECK_EQ_I64(test, press_bench_status(&event, 0), PRESS_STATUS_UNKNOWN);
    CHECK_EQ_I64(test, press_bench_send_reply(event.conn, 0, false), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_status(&event, 42), PRESS_STATUS_DONE);
    CHECK_EQ_I64(test, press_bench_status(&event, 43), PRESS_STATUS_UNKNOWN);
}

static const unsigned char press_seven[] = "{\"article\":7}";
static const unsigned char press_eight[] = "{\"article\":8}";
static const uint8_t press_never_shown[PRESS_SHOWN_BYTES] = {1};

static void press_check_others(ctest_t *test, const press_wanted *own) {
    press_wanted others[4] = {*own, *own, *own, *own};
    press_wanted stranger = *own;
    others[0].action = PRESS_BENCH_ACT_READ;
    others[1].family = PRESS_BENCH_FAM_NOTE;
    others[2].args = press_eight;
    others[3].shown = press_never_shown;
    stranger.person++;
    for (uint32_t index = 0; index < 4; index++) {
        CHECK_EQ_I64(test, press_lookup(press_bench_book(), &others[index]), PRESS_STATUS_REFUSED);
    }
    CHECK_EQ_I64(test, press_lookup(press_bench_book(), &stranger), PRESS_STATUS_UNKNOWN);
}

static void t_press_number_belongs_to_its_action(ctest_t *test) {
    press_asked event = press_bench_asked(1, 1, 1, 10);
    const press_wanted own = {.number = event.number, .shown = event.shown, .args = press_seven,
                              .args_bytes = sizeof press_seven - 1u, .person = 10, .family = event.family, .action = event.action};
    event.args_bytes = own.args_bytes;
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    CHECK_EQ_I64(test, press_bench_send_asked(&event, press_seven, own.args_bytes, false), EVTEST_OK);
    CHECK_EQ_I64(test, press_lookup(press_bench_book(), &own), PRESS_STATUS_OPEN);
    press_check_others(test, &own);
    CHECK_EQ_I64(test, press_bench_send_reply(event.conn, 0, false), EVTEST_OK);
    CHECK_EQ_I64(test, press_lookup(press_bench_book(), &own), PRESS_STATUS_DONE);
    press_check_others(test, &own);
}

static void t_press_late_answer_never_done(ctest_t *test) {
    press_asked event = press_bench_asked(1, 1, 1, 10);
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    CHECK_EQ_I64(test, press_bench_send_asked(&event, NULL, 0, false), EVTEST_OK);
    for (uint32_t tick = 0; tick < 59; tick++) {
        CHECK_EQ_I64(test, press_bench_tick(0), EVTEST_OK);
        CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_ANSWERED), 0);
    }
    CHECK_EQ_I64(test, press_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_ANSWERED), 1);
    CHECK_EQ_I64(test, press_bench_status(&event, 10), PRESS_STATUS_NOT_KNOWN);
    CHECK_EQ_I64(test, press_bench_send_reply(event.conn, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_ANSWERED), 0);
    CHECK_EQ_I64(test, press_bench_status(&event, 10), PRESS_STATUS_NOT_KNOWN);
}

static void t_press_quiet_house_ends_the_wait(ctest_t *test) {
    press_asked first = press_bench_asked(1, 1, 1, 10);
    press_asked second = press_bench_asked(2, 1, 2, 10);
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    CHECK_EQ_I64(test, press_bench_send_asked(&first, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_book()->wake_s, 60);
    CHECK_EQ_I64(test, press_bench_tick(9), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_book()->wake_s, 50);
    CHECK_EQ_I64(test, press_bench_send_asked(&second, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_book()->wake_s, 50);
    CHECK_EQ_I64(test, press_bench_tick(49), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_status(&first, 10), PRESS_STATUS_NOT_KNOWN);
    CHECK_EQ_I64(test, press_bench_status(&second, 10), PRESS_STATUS_OPEN);
    CHECK_EQ_U64(test, press_bench_book()->wake_s, 10);
    CHECK_EQ_I64(test, press_bench_tick(9), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_status(&second, 10), PRESS_STATUS_NOT_KNOWN);
    CHECK_EQ_U64(test, press_bench_book()->wake_s, 0);
}

static void t_press_without_a_clock_the_wait_goes_on(ctest_t *test) {
    press_asked event = press_bench_asked(1, 1, 1, 10);
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    CHECK_EQ_I64(test, press_bench_send_asked(&event, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_tick_at(INT64_MIN, 100), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_status(&event, 10), PRESS_STATUS_OPEN);
    CHECK_EQ_U64(test, press_bench_book()->wake_s, 60);
    CHECK_EQ_I64(test, press_bench_tick(59), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_status(&event, 10), PRESS_STATUS_NOT_KNOWN);
}

static void t_press_restart_sends_nothing_again(ctest_t *test) {
    const uint32_t counts[3] = {0, 1, 64};
    press_bench_default_settings(&press_book_settings);
    for (uint32_t idx = 0; idx < 3; idx++) {
        CHECK(test, press_bench_open(&press_book_settings));
        press_open_many(test, counts[idx], 1);
        CHECK_EQ_U64(test, press_bench_book()->open_count, counts[idx]);
        CHECK_EQ_I64(test, press_bench_start(2), EVTEST_OK);
        CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_ANSWERED), counts[idx]);
        CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_REQUEST_1), 0);
        CHECK_EQ_U64(test, press_bench_book()->open_count, 0);
    }
}

static void t_press_65th_open_refused(ctest_t *test) {
    press_asked extra = press_bench_asked(65, 1, 65, 10);
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    press_open_many(test, 64, 1);
    CHECK(test, !press_has_room(press_bench_book()));
    CHECK_EQ_STR(test, press_full_message(), "Too many presses are still open. Wait a moment and try again.");
    CHECK_EQ_I64(test, press_bench_send_asked(&extra, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&press_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, press_bench_status(&extra, 10), PRESS_STATUS_UNKNOWN);
    CHECK_EQ_U64(test, press_bench_book()->open_count, 64);
}

static void t_press_waits_do_not_fill_book(ctest_t *test) {
    press_asked last = press_bench_asked(301, 1, 301, 10);
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    for (uint32_t index = 1; index <= 300; index++) press_send_waits(test, index, 1, index);
    CHECK_EQ_U64(test, press_bench_book()->open_count, 0);
    CHECK_EQ_U64(test, press_bench_book()->used_count, 256);
    CHECK(test, press_has_room(press_bench_book()));
    CHECK_EQ_I64(test, press_bench_send_asked(&last, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_REQUEST_1), 1);
    CHECK_EQ_I64(test, press_bench_send_reply(last.conn, 0, false), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_status(&last, 10), PRESS_STATUS_DONE);
}

static void t_press_waits_stay_waits(ctest_t *test) {
    press_asked event = press_bench_asked(1, 1, 1, 10);
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    press_send_waits(test, 1, 1, 1);
    CHECK_EQ_I64(test, press_bench_status(&event, 10), PRESS_STATUS_WAITS);
    CHECK_EQ_I64(test, press_bench_send_asked(&event, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&press_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, press_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_ANSWERED), 0);
    CHECK_EQ_I64(test, press_bench_status(&event, 10), PRESS_STATUS_WAITS);
    CHECK_EQ_I64(test, press_bench_send_reply(event.conn, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_ANSWERED), 0);
    CHECK_EQ_I64(test, press_bench_status(&event, 10), PRESS_STATUS_WAITS);
}

static void t_press_oldest_answered_leaves_first(ctest_t *test) {
    press_asked first = press_bench_asked(1, 1, 1, 10);
    press_asked second = press_bench_asked(2, 1, 2, 10);
    press_asked extra = press_bench_asked(257, 1, 257, 10);
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    for (uint32_t index = 1; index <= 256; index++) {
        press_asked event = press_bench_asked(index, 1, index, 10);
        CHECK_EQ_I64(test, press_bench_send_asked(&event, NULL, 0, false), EVTEST_OK);
        CHECK_EQ_I64(test, press_bench_send_reply(event.conn, 0, false), EVTEST_OK);
    }
    CHECK_EQ_I64(test, press_bench_status(&first, 10), PRESS_STATUS_DONE);
    CHECK_EQ_I64(test, press_bench_send_asked(&extra, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_status(&first, 10), PRESS_STATUS_UNKNOWN);
    CHECK_EQ_I64(test, press_bench_status(&second, 10), PRESS_STATUS_DONE);
    CHECK_EQ_I64(test, press_bench_status(&extra, 10), PRESS_STATUS_OPEN);
}

static void t_press_old_log_has_empty_book(ctest_t *test) {
    press_asked never = press_bench_asked(9, 1, 9, 10);
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    CHECK_EQ_I64(test, press_bench_start(1), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_tick(5), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_book()->used_count, 0);
    CHECK_EQ_U64(test, press_bench_book()->open_count, 0);
    CHECK(test, press_has_room(press_bench_book()));
    CHECK_EQ_I64(test, press_bench_status(&never, 10), PRESS_STATUS_UNKNOWN);
}

static void t_press_foreign_reply_changes_nothing(ctest_t *test) {
    press_asked event = press_bench_asked(1, 1, 1, 10);
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    CHECK_EQ_I64(test, press_bench_send_asked(&event, NULL, 0, false), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_send_reply(press_bench_conn(1, 999), 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&press_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, press_bench_status(&event, 10), PRESS_STATUS_OPEN);
    CHECK_EQ_I64(test, press_bench_send_reply(event.conn, 1, false), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_status(&event, 10), PRESS_STATUS_REFUSED);
    CHECK_EQ_I64(test, press_bench_send_reply(event.conn, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&press_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, press_bench_status(&event, 10), PRESS_STATUS_REFUSED);
}

static void t_press_person_waits_until_the_answer(ctest_t *test) {
    press_asked event = press_bench_asked(1, 1, 1, 10);
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    CHECK(test, !press_person_waits(press_bench_book(), 10));
    CHECK_EQ_I64(test, press_bench_send_asked(&event, NULL, 0, false), EVTEST_OK);
    CHECK(test, press_person_waits(press_bench_book(), 10));
    CHECK(test, !press_person_waits(press_bench_book(), 11));
    CHECK(test, !press_person_waits(press_bench_book(), 0));
    CHECK_EQ_I64(test, press_bench_send_reply(event.conn, 0, false), EVTEST_OK);
    CHECK(test, !press_person_waits(press_bench_book(), 10));
}

static void t_press_book_same_after_replay(ctest_t *test) {
    static press_book before;
    press_bench_default_settings(&press_book_settings);
    CHECK(test, press_bench_open(&press_book_settings));
    for (uint32_t index = 1; index <= 270; index++) {
        press_asked event = press_bench_asked(index, 1, index, 10 + (index % 3u));
        CHECK_EQ_I64(test, press_bench_send_asked(&event, NULL, 0, false), EVTEST_OK);
        if (index % 4u == 0u) press_send_waits(test, index + 500, 1, index + 500);
        else CHECK_EQ_I64(test, press_bench_send_reply(event.conn, (uint8_t)(index % 2u), false), EVTEST_OK);
    }
    memcpy(&before, press_bench_book(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(press_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &before, sizeof before, press_bench_book(), sizeof before);
}

static void t_press_limits_and_settings_checked(ctest_t *test) {
    CHECK(test, !press_settings_init(&press_book_settings, 256, 0, 60));
    CHECK(test, !press_settings_init(&press_book_settings, 256, 65, 60));
    CHECK(test, !press_settings_init(&press_book_settings, 257, 64, 60));
    CHECK(test, !press_settings_init(&press_book_settings, 10, 11, 60));
    CHECK(test, !press_settings_init(&press_book_settings, 64, 64, 0));
    CHECK(test, press_settings_init(&press_book_settings, 64, 64, 1));
    CHECK(test, press_settings_init(&press_book_settings, 256, 64, 60));
}

CTEST_SUITE("press_book",
            {"one_number_one_call", t_press_one_number_one_call},
            {"a_connection_of_another_press_is_not_taken", t_press_connection_of_another_press},
            {"a_number_belongs_to_its_person", t_press_number_belongs_to_person},
            {"a_number_belongs_to_its_action_and_its_thing", t_press_number_belongs_to_its_action},
            {"a_late_answer_is_never_done", t_press_late_answer_never_done},
            {"a_quiet_house_ends_the_wait_after_sixty_seconds", t_press_quiet_house_ends_the_wait},
            {"without_a_clock_the_wait_goes_on", t_press_without_a_clock_the_wait_goes_on},
            {"a_restart_sends_nothing_again", t_press_restart_sends_nothing_again},
            {"the_65th_open_press_is_refused", t_press_65th_open_refused},
            {"waits_do_not_fill_the_book", t_press_waits_do_not_fill_book},
            {"waits_stay_waits", t_press_waits_stay_waits},
            {"the_oldest_answered_leaves_first", t_press_oldest_answered_leaves_first},
            {"an_old_log_has_an_empty_book", t_press_old_log_has_empty_book},
            {"a_foreign_reply_changes_nothing", t_press_foreign_reply_changes_nothing},
            {"a_person_waits_until_the_answer", t_press_person_waits_until_the_answer},
            {"the_book_is_the_same_after_a_replay", t_press_book_same_after_replay},
            {"limits_and_settings_are_checked", t_press_limits_and_settings_checked})

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/trade/mix/mix_sold/mix_sold.h"
#include "systems/trade/mix/mix_sold/src/mix_sold_part.h"

enum { NIGHT = 20462, MICROS = 1000000 };

static mix_sold_book book;

static int64_t final_s(int32_t night) {
    return eutime_night_start_utc(night + 1, MIX_SALES_UTC_OFFSET_S);
}

static void lines_at(int32_t night, int64_t time_s) {
    ev_head head = {.len = sizeof(mix_put_receipt_lines), .kind = MIX_PUT_RECEIPT_LINES, .time_us = time_s * MICROS};
    mix_put_receipt_lines event = {.receipt = 7, .night = night, .parts = 1};
    mix_sold_book_on_lines(&book, &head, &event, (ev_bytes){0});
}

static void sent_at(int32_t night, uint8_t final, int64_t time_s) {
    ev_head head = {.len = sizeof(mix_night_sold), .kind = MIX_NIGHT_SOLD, .time_us = time_s * MICROS};
    mix_night_sold event = {.night = night, .final = final};
    mix_sold_book_on_night_sold(&book, &head, &event, (ev_bytes){0});
}

static void t_new_lines_are_due_at_once(ctest_t *test) {
    mix_sold_pick pick = {0};
    int64_t now = final_s(NIGHT) - 7200;
    memset(&book, 0, sizeof book);
    lines_at(NIGHT, now);
    CHECK(test, mix_sold_pick_due(&book, now, &pick));
    CHECK_EQ_I64(test, pick.night, NIGHT);
    CHECK_EQ_U64(test, pick.final, 0);
    CHECK_EQ_U64(test, mix_sold_need(&book, now * MICROS).seconds, 1);
}

static void t_a_sent_night_waits_a_quiet_minute(ctest_t *test) {
    mix_sold_pick pick = {0};
    int64_t now = final_s(NIGHT) - 7200;
    memset(&book, 0, sizeof book);
    lines_at(NIGHT, now);
    sent_at(NIGHT, 0, now);
    lines_at(NIGHT, now + 5);
    CHECK(test, !mix_sold_pick_due(&book, now + 59, &pick));
    CHECK_EQ_U64(test, mix_sold_need(&book, (now + 5) * MICROS).seconds, 55);
    CHECK(test, mix_sold_pick_due(&book, now + 60, &pick));
    CHECK_EQ_U64(test, book.sent, 1);
}

static void t_a_night_turns_final_once(ctest_t *test) {
    mix_sold_pick pick = {0};
    int64_t end = final_s(NIGHT);
    memset(&book, 0, sizeof book);
    lines_at(NIGHT, end - 7200);
    sent_at(NIGHT, 0, end - 7200);
    CHECK(test, !mix_sold_pick_due(&book, end - 1, &pick));
    CHECK_EQ_U64(test, mix_sold_need(&book, (end - 600) * MICROS).seconds, 600);
    CHECK(test, mix_sold_pick_due(&book, end, &pick));
    CHECK_EQ_U64(test, pick.final, 1);
    sent_at(NIGHT, 1, end);
    CHECK(test, !mix_sold_pick_due(&book, end + 86400, &pick));
    CHECK_EQ_U64(test, mix_sold_need(&book, end * MICROS).seconds, 0);
    lines_at(NIGHT, end + 100);
    CHECK(test, mix_sold_pick_due(&book, end + 100, &pick));
    CHECK_EQ_U64(test, pick.final, 1);
}

static void t_the_earliest_due_night_goes_first(ctest_t *test) {
    mix_sold_pick pick = {0};
    int64_t now = final_s(NIGHT + 1) - 60;
    memset(&book, 0, sizeof book);
    lines_at(NIGHT + 1, now);
    lines_at(NIGHT, now);
    sent_at(NIGHT + 1, 0, now - 100);
    lines_at(NIGHT + 1, now);
    CHECK(test, mix_sold_pick_due(&book, now, &pick));
    CHECK_EQ_I64(test, pick.night, NIGHT);
    CHECK_EQ_U64(test, pick.final, 1);
}

static void t_a_night_in_a_taken_slot_drops_the_pending_one(ctest_t *test) {
    memset(&book, 0, sizeof book);
    lines_at(NIGHT, 1000);
    lines_at(NIGHT + MIX_SOLD_NIGHTS, 1000);
    CHECK_EQ_U64(test, book.dropped, 1);
    CHECK(test, mix_sold_night_of(&book, NIGHT) == NULL);
    CHECK(test, mix_sold_night_of(&book, NIGHT + MIX_SOLD_NIGHTS)->pending == 1);
    sent_at(NIGHT, 0, 1000);
    CHECK_EQ_U64(test, book.sent, 0);
}

static void t_the_wake_folds_like_every_clock_user(ctest_t *test) {
    ev_head head = {.kind = MIX_CLOCK_WAKE};
    clock_wake wake = {.after_s = 30};
    clock_tick tick = {.missed = 0};
    ev_started started = {.starts = 1};
    memset(&book, 0, sizeof book);
    mix_sold_book_on_clock_wake(&book, &head, &wake);
    CHECK_EQ_U64(test, book.wake_s, 30);
    mix_sold_book_on_clock_tick(&book, &head, &tick);
    CHECK_EQ_U64(test, book.wake_s, 0);
    mix_sold_book_on_clock_wake(&book, &head, &wake);
    mix_sold_book_on_started(&book, &head, &started);
    CHECK_EQ_U64(test, book.wake_s, 0);
    CHECK(test, mix_sold_clock_probe.need == mix_sold_need_view);
    CHECK_EQ_U64(test, mix_sold_clock_probe.wake_offset, offsetof(mix_sold_book, wake_s));
}

CTEST_SUITE("mix_sold_book",
            {"new_lines_are_due_at_once", t_new_lines_are_due_at_once},
            {"a_sent_night_waits_a_quiet_minute", t_a_sent_night_waits_a_quiet_minute},
            {"a_night_turns_final_once", t_a_night_turns_final_once},
            {"the_earliest_due_night_goes_first", t_the_earliest_due_night_goes_first},
            {"a_night_in_a_taken_slot_drops_the_pending_one", t_a_night_in_a_taken_slot_drops_the_pending_one},
            {"the_wake_folds_like_every_clock_user", t_the_wake_folds_like_every_clock_user})

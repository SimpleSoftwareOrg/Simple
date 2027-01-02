#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_bench.h"

enum { HOUR_S = 3600, MINUTE_S = 60, MICROS = 1000000, WAITING_MOST = 32, READS = 10, TITLE_BYTES = 8 };

static world_raise raise;

static uint32_t tick(const char *day) {
    return world_tick(world_utc(day, WORLD_NOON), &raise);
}

static bool raise_is(uint16_t kind, const char *title) {
    return raise.kind == kind && strcmp(raise.title, title) == 0;
}

static bool waive(uint8_t item) {
    return world_mark(&(world_mark_spec){.month = "2026-11-01", .item = item, .action = BOOKS_MARK_WAIVE,
                                         .decided_s = world_utc("2026-12-02", WORLD_NOON)});
}

static void t_the_first_month_of_the_books_is_watched(ctest_t *test) {
    world_reset();
    CHECK(test, world_account("2026-11-20", NULL) == 1);
    CHECK_EQ_U64(test, tick("2026-12-03"), 1);
    CHECK(test, raise_is(BOOKS_NOTIFY_STATEMENT_MISSING, "Statement 1 2026-11"));
}

static void t_an_account_number_of_two_digits_is_written_whole(ctest_t *test) {
    world_reset();
    for (uint8_t account = 1; account <= 9; account++) {
        CHECK(test, world_account("2026-09-01", "2026-10-31") == account);
    }
    CHECK(test, world_account("2026-10-01", NULL) == 10);
    CHECK_EQ_U64(test, tick("2026-12-03"), 1);
    CHECK(test, raise_is(BOOKS_NOTIFY_STATEMENT_MISSING, "Statement 10 2026-11"));
}

static bool second_account_and_device(void) {
    return world_clean_month() && world_account("2026-10-01", NULL) == 2 &&
           world_device(BOOKS_REGISTER_DOOR, BOOKS_MIRROR_POS, "2026-01-01") == 2;
}

static void t_waived_statements_stop_no_fiscal_raise(ctest_t *test) {
    CHECK(test, second_account_and_device());
    CHECK(test, waive(BOOKS_ITEM_STATEMENTS));
    CHECK_EQ_U64(test, tick("2026-12-07"), 0);
    CHECK_EQ_U64(test, tick("2026-12-08"), 1);
    CHECK(test, raise_is(BOOKS_NOTIFY_FISCAL_MISSING, "Fiscal 2 2026-11"));
}

static void t_waived_fiscal_reports_stop_no_statement_raise(ctest_t *test) {
    CHECK(test, second_account_and_device());
    CHECK(test, waive(BOOKS_ITEM_FISCAL));
    CHECK_EQ_U64(test, tick("2026-12-08"), 1);
    CHECK(test, raise_is(BOOKS_NOTIFY_STATEMENT_MISSING, "Statement 2 2026-11"));
    CHECK_EQ_U64(test, tick("2026-12-08"), 0);
}

static bool waive_statement_of(uint8_t account) {
    return world_mark(&(world_mark_spec){.month = "2026-11-01", .item = BOOKS_ITEM_STATEMENTS, .subject = account,
                                         .action = BOOKS_MARK_WAIVE, .decided_s = world_utc("2026-12-02", WORLD_NOON)});
}

static void t_a_waived_statement_of_one_account_stops_only_that_account(ctest_t *test) {
    world_reset();
    CHECK(test, world_account("2026-10-01", NULL) == 1 && world_account("2026-10-01", NULL) == 2);
    CHECK(test, waive_statement_of(1));
    CHECK_EQ_U64(test, tick("2026-12-03"), 1);
    CHECK(test, raise_is(BOOKS_NOTIFY_STATEMENT_MISSING, "Statement 2 2026-11"));
    CHECK(test, waive_statement_of(2));
    CHECK_EQ_U64(test, tick("2026-12-03"), 0);
}

static void t_bank_lines_alone_are_unmatched_money(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, monthcheck_world_line(1, 1, "2026-11-25", -3000) != 0);
    CHECK(test, waive(BOOKS_ITEM_STATEMENTS));
    CHECK_EQ_U64(test, tick("2026-12-08"), 0);
    CHECK_EQ_U64(test, tick("2026-12-09"), 1);
    CHECK(test, raise_is(BOOKS_NOTIFY_UNMATCHED, "Unmatched money 2026-11"));
    CHECK_EQ_I64(test, raise.amount_cents, 3000);
}

static void t_books_without_an_account_have_no_unmatched_money(ctest_t *test) {
    world_reset();
    CHECK(test, world_count("2026-11-30"));
    CHECK_EQ_U64(test, tick("2026-12-09"), 0);
    CHECK_EQ_U64(test, tick("2026-12-11"), 1);
    CHECK(test, raise_is(BOOKS_NOTIFY_MONTH_OPEN, "Month 2026-11 not closed"));
}

static clockwake_need need_at(int64_t time_us) {
    monthcheck_world world = {.raises = &world_now()->mine.raises, .inputs = monthcheck_world_inputs()};
    return monthcheck_need(&world, time_us);
}

static void t_there_is_a_need_only_at_a_time_that_can_be_counted(ctest_t *test) {
    world_reset();
    CHECK_EQ_U64(test, need_at(MICROS - 1).seconds, 0);
    CHECK_EQ_U64(test, need_at(MICROS).seconds, HOUR_S);
    CHECK_EQ_U64(test, need_at(INT64_C(4294967295) * MICROS).seconds != 0, 1);
    CHECK_EQ_U64(test, need_at(INT64_C(4294967296) * MICROS).seconds, 0);
    CHECK_EQ_U64(test, need_at(INT64_MIN).seconds, MINUTE_S);
}

static void t_without_the_facts_of_a_module_there_is_no_need(ctest_t *test) {
    monthcheck_world world = {.raises = NULL};
    int64_t noon_us = world_utc("2026-12-09", WORLD_NOON) * MICROS;
    world_reset();
    world.inputs = monthcheck_world_inputs();
    CHECK_EQ_U64(test, monthcheck_need(&world, noon_us).seconds, 0);
    world.raises = &world_now()->mine.raises;
    CHECK_EQ_U64(test, monthcheck_need(&world, noon_us).seconds, 1);
    world.inputs.venue = NULL;
    CHECK_EQ_U64(test, monthcheck_need(&world, noon_us).seconds, 0);
    world.inputs = monthcheck_world_inputs();
    world.inputs.till_days = NULL;
    CHECK_EQ_U64(test, monthcheck_need(&world, noon_us).seconds, 0);
}

static void t_the_minutes_after_midnight_belong_to_the_new_day(ctest_t *test) {
    world_reset();
    CHECK_EQ_U64(test, need_at(world_utc("2026-12-05", 10 * MINUTE_S) * MICROS).seconds, HOUR_S);
    CHECK_EQ_U64(test, need_at(world_utc("2026-12-05", 1) * MICROS).seconds, HOUR_S);
}

static clockwake_need probed(int64_t time_us) {
    ev_view_read reads[READS];
    ev_view view = {.reads = reads, .read_count = READS, .system = BENCH_SYSTEM};
    const world_states *world = world_now();
    const void *states[READS] = {&world->mine.raises, &world->bankbook.book, &world->monthend.months,
                                 &world->recon.matches, &world->fiscal.book, &world->ledger.ledger,
                                 &world->invoices.invoices, &world->sales.sales, &world->venue.venue,
                                 &world->till_days.table};
    for (uint32_t index = 0; index < READS; index++) {
        reads[index] = (ev_view_read){.state = states[index], .bytes = monthcheck_module.reads[index].bytes};
    }
    return monthcheck_clock_probe.need(&view, time_us);
}

static void t_the_probe_answers_the_need(ctest_t *test) {
    world_reset();
    CHECK_EQ_U64(test, probed(world_utc("2026-12-05", WORLD_NOON) * MICROS).seconds, HOUR_S);
    CHECK_EQ_U64(test, probed(world_utc("2026-12-09", WORLD_NOON) * MICROS).seconds, 1);
}

static bool full_bench(void) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    if (!monthcheck_bench_open()) return false;
    for (uint8_t number = 0; number < WAITING_MOST; number++) {
        bench_numbered_subject(subject, (number % 16) + 1, number < 16 ? "2026-01-01" : "2026-02-01");
        if (monthcheck_bench_fold_raise(BOOKS_NOTIFY_STATEMENT_MISSING, subject) != EVTEST_OK) return false;
    }
    return monthcheck_bench_tick(monthcheck_bench_at("2026-12-09")) == EVTEST_OK && monthcheck_bench_outputs() == 0;
}

static evtest_rc step_opened(const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    _Alignas(8) unsigned char payload[sizeof(notify_opened) + TITLE_BYTES];
    notify_opened opened = {.kind = BOOKS_NOTIFY_STATEMENT_MISSING, .title_bytes = TITLE_BYTES};
    evtest_event event = {.kind = MONEY_FOREIGN_NOTIFY_OPENED, .len = sizeof payload, .payload = payload,
                          .time_us = monthcheck_bench_at("2026-12-09") * MICROS, .stored = false};
    memcpy(opened.subject, subject, BOOKS_SUBJECT_BYTES);
    memcpy(payload, &opened, sizeof opened);
    memcpy(payload + sizeof opened, "Opened!!", TITLE_BYTES);
    return monthcheck_bench_step(&event);
}

static void t_an_answer_that_makes_room_wakes_the_next_raise(ctest_t *test) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    CHECK(test, full_bench());
    CHECK_EQ_U64(test, monthcheck_bench_raises()->wake_s, 0);
    bench_numbered_subject(subject, 16, "2026-02-01");
    CHECK_EQ_I64(test, step_opened(subject), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_raises()->wake_s, 1);
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09") + 1), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 1);
}

static bool woken_in_a_second(void) {
    return monthcheck_bench_open() && monthcheck_bench_tick(monthcheck_bench_at("2026-12-11")) == EVTEST_OK &&
           monthcheck_bench_raises()->wake_s == 1;
}

static void t_a_start_and_a_tick_forget_the_wake_before(ctest_t *test) {
    CHECK(test, woken_in_a_second());
    CHECK_EQ_I64(test, monthcheck_bench_start(monthcheck_bench_at("2026-12-05") * MICROS), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_raises()->wake_s, HOUR_S);
    CHECK(test, woken_in_a_second());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-11") + 1), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 1);
    CHECK_EQ_U64(test, monthcheck_bench_raises()->wake_s, HOUR_S);
}

typedef struct batch_answer {
    books_answered_batch head;
    books_line_result line;
} batch_answer;

static batch_answer one_line_recorded(void) {
    batch_answer answered;
    memset(&answered, 0, sizeof answered);
    answered.head.call.ticket.caller = CALL_CALLER_PERSON;
    answered.head.call.address.system = 1;
    answered.head.call.address.slot = 1;
    answered.head.statement = 1;
    answered.head.line_count = 1;
    answered.head.outcome = BOOKS_OUTCOME_READ;
    answered.line.outcome = BOOKS_LINE_RECORDED;
    return answered;
}

static void t_a_batch_answer_posts_the_need_of_its_time(ctest_t *test) {
    batch_answer answered = one_line_recorded();
    evtest_event event = {.kind = BOOKS_ANSWERED_BATCH, .len = sizeof answered, .payload = &answered,
                          .time_us = monthcheck_bench_at("2026-12-09") * MICROS, .stored = false};
    CHECK(test, monthcheck_bench_open());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-05")), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_raises()->wake_s, HOUR_S);
    CHECK_EQ_I64(test, monthcheck_bench_step(&event), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_raises()->wake_s, 1);
}

CTEST_SUITE("monthcheck_owed",
            {"the_first_month_of_the_books_is_watched", t_the_first_month_of_the_books_is_watched},
            {"an_account_number_of_two_digits_is_written_whole",
             t_an_account_number_of_two_digits_is_written_whole},
            {"waived_statements_stop_no_fiscal_raise", t_waived_statements_stop_no_fiscal_raise},
            {"waived_fiscal_reports_stop_no_statement_raise", t_waived_fiscal_reports_stop_no_statement_raise},
            {"a_waived_statement_of_one_account_stops_only_that_account",
             t_a_waived_statement_of_one_account_stops_only_that_account},
            {"bank_lines_alone_are_unmatched_money", t_bank_lines_alone_are_unmatched_money},
            {"books_without_an_account_have_no_unmatched_money",
             t_books_without_an_account_have_no_unmatched_money},
            {"there_is_a_need_only_at_a_time_that_can_be_counted",
             t_there_is_a_need_only_at_a_time_that_can_be_counted},
            {"without_the_facts_of_a_module_there_is_no_need", t_without_the_facts_of_a_module_there_is_no_need},
            {"the_minutes_after_midnight_belong_to_the_new_day",
             t_the_minutes_after_midnight_belong_to_the_new_day},
            {"the_probe_answers_the_need", t_the_probe_answers_the_need},
            {"an_answer_that_makes_room_wakes_the_next_raise", t_an_answer_that_makes_room_wakes_the_next_raise},
            {"a_start_and_a_tick_forget_the_wake_before", t_a_start_and_a_tick_forget_the_wake_before},
            {"a_batch_answer_posts_the_need_of_its_time", t_a_batch_answer_posts_the_need_of_its_time})

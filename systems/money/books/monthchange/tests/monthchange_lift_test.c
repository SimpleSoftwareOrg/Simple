#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthchange/tests/monthchange_world.h"

enum { MICROS = 1000000, HOUR_S = 3600, PAYLOAD_BYTES = 4096 };

typedef struct lifted_input {
    uint16_t bind;
    uint32_t bytes;
} lifted_input;

typedef struct foreign_input {
    uint16_t kind;
    uint32_t bytes;
} foreign_input;

static const lifted_input bound_inputs[] = {
    {MONTHCHANGE_BIND_LEDGER_ADDED, sizeof(money_ledger_entry_added)},
    {MONTHCHANGE_BIND_LEDGER_VOIDED, sizeof(money_ledger_entry_voided)},
    {MONTHCHANGE_BIND_INVOICE_FILED, sizeof(invoices_file_added)},
    {MONTHCHANGE_BIND_INVOICE_READ, sizeof(invoices_reading_set)},
    {MONTHCHANGE_BIND_INVOICE_CORRECTED, sizeof(invoices_corrected)},
    {MONTHCHANGE_BIND_INVOICE_MARKED, sizeof(invoices_marked)},
    {MONTHCHANGE_BIND_INVOICE_PAID, sizeof(invoices_payment_set)},
    {MONTHCHANGE_BIND_RECEIPT_SET, sizeof(money_sales_receipt)},
    {MONTHCHANGE_BIND_NIGHT_TOTALS_SET, sizeof(money_sales_night_totals)},
    {MONTHCHANGE_BIND_NIGHT_TOTALS_DROPPED, sizeof(money_sales_night_totals)},
    {MONTHCHANGE_BIND_TAKEN_UP_TO, sizeof(money_sales_mark)},
};

static const foreign_input foreign_inputs[] = {
    {MONEY_FOREIGN_CALENDAR_EVENT_SET, sizeof(calendar_event_set)},
    {MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, sizeof(calendar_drop_event)},
    {MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, sizeof(calendar_put_event_series)},
    {MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, sizeof(staff_position)},
    {MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, sizeof(staff_defaults)},
    {MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, sizeof(staff_shift_row)},
    {MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, sizeof(staff_row_drop)},
    {MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, sizeof(staff_frozen)},
};

static unsigned char payload[PAYLOAD_BYTES];

static int64_t micros_at(const char *day) {
    return monthchange_bench_at(day) * MICROS;
}

static bool closed_october(void) {
    return world_clean_month() && world_close("2026-10-01", world_utc("2026-11-09", WORLD_NOON));
}

static bool waking_hourly(bool closed) {
    bool ready = (closed ? closed_october() : world_clean_month()) && monthchange_bench_with_world() &&
                 monthchange_bench_tick(monthchange_bench_at("2026-12-05")) == EVTEST_OK &&
                 monthchange_bench_raises()->wake_s == HOUR_S;
    monthchange_bench_window(closed);
    return ready;
}

static void check_input(ctest_t *test, uint16_t kind, uint32_t bytes) {
    CHECK(test, bytes <= sizeof payload);
    CHECK_EQ_I64(test, monthchange_bench_link(kind, payload, bytes, micros_at("2026-12-05")), EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_raises()->wake_s, 1);
}

static void t_every_bound_input_asks_a_wake_in_a_second(ctest_t *test) {
    for (size_t index = 0; index < sizeof bound_inputs / sizeof bound_inputs[0]; index++) {
        CHECK(test, waking_hourly(true));
        check_input(test, monthchange_bench_bound_kind(bound_inputs[index].bind), bound_inputs[index].bytes);
    }
}

static void t_every_calendar_and_staff_input_asks_a_wake_in_a_second(ctest_t *test) {
    for (size_t index = 0; index < sizeof foreign_inputs / sizeof foreign_inputs[0]; index++) {
        CHECK(test, waking_hourly(true));
        check_input(test, foreign_inputs[index].kind, foreign_inputs[index].bytes);
    }
}

static void t_an_input_asks_nothing_when_a_wake_is_already_sooner(ctest_t *test) {
    CHECK(test, monthchange_changed_october() && monthchange_bench_with_world());
    CHECK_EQ_I64(test, monthchange_bench_start(micros_at("2026-12-01")), EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_raises()->wake_s, 1);
    CHECK_EQ_I64(test, monthchange_bench_link(MONEY_FOREIGN_CALENDAR_EVENT_SET, payload, sizeof(calendar_event_set),
                                              micros_at("2026-12-01")),
                 EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_raises()->wake_s, 1);
}

static void t_an_input_asks_nothing_without_a_closed_month_in_the_window(ctest_t *test) {
    CHECK(test, waking_hourly(false));
    CHECK_EQ_I64(test, monthchange_bench_link(monthchange_bench_bound_kind(MONTHCHANGE_BIND_LEDGER_ADDED), payload,
                                              sizeof(money_ledger_entry_added), micros_at("2026-12-05")),
                 EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_raises()->wake_s, HOUR_S);
}

typedef struct batch_answer {
    books_answered_batch head;
    books_line_result line;
} batch_answer;

static void t_a_batch_answer_keeps_the_hourly_wake(ctest_t *test) {
    batch_answer answered;
    memset(&answered, 0, sizeof answered);
    answered.head.call.ticket.caller = CALL_CALLER_PERSON;
    answered.head.call.address.system = 1;
    answered.head.call.address.slot = 1;
    answered.head.statement = 1;
    answered.head.line_count = 1;
    answered.head.outcome = BOOKS_OUTCOME_READ;
    answered.line.outcome = BOOKS_LINE_RECORDED;
    CHECK(test, waking_hourly(false));
    CHECK_EQ_I64(test, monthchange_bench_step(BOOKS_ANSWERED_BATCH, &answered, sizeof answered, micros_at("2026-12-05")),
                 EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_raises()->wake_s, HOUR_S);
}

CTEST_SUITE("monthchange_lift",
            {"every_bound_input_asks_a_wake_in_a_second", t_every_bound_input_asks_a_wake_in_a_second},
            {"every_calendar_and_staff_input_asks_a_wake_in_a_second",
             t_every_calendar_and_staff_input_asks_a_wake_in_a_second},
            {"an_input_asks_nothing_when_a_wake_is_already_sooner", t_an_input_asks_nothing_when_a_wake_is_already_sooner},
            {"an_input_asks_nothing_without_a_closed_month_in_the_window",
             t_an_input_asks_nothing_without_a_closed_month_in_the_window},
            {"a_batch_answer_keeps_the_hourly_wake", t_a_batch_answer_keeps_the_hourly_wake})

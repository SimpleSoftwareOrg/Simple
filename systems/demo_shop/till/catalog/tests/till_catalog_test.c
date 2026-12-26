#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_shop/till/catalog/till_catalog.h"

typedef struct kind_row {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
    const char *name;
    uint32_t bytes;
} kind_row;

static const kind_row rows[] = {
    {TILL_ASK, 4096, &till_ask_entry, "till.ask", 24},
    {TILL_ANSWER, 4097, &till_answer_entry, "till.answer", 32},
    {TILL_ORDER_OPENED, 4098, &till_order_opened_entry, "till.order_opened", 8},
    {TILL_LINE_ADDED, 4099, &till_line_added_entry, "till.line_added", 16},
    {TILL_LINE_REMOVED, 4100, &till_line_removed_entry, "till.line_removed", 8},
    {TILL_PAYMENT_OPENED, 4101, &till_payment_opened_entry, "till.payment_opened", 16},
    {TILL_PAYMENT_UNCLEAR, 4102, &till_payment_unclear_entry, "till.payment_unclear", 8},
    {TILL_PAYMENT_ENDED, 4103, &till_payment_ended_entry, "till.payment_ended", 16},
    {TILL_MONEY_BACK, 4104, &till_money_back_entry, "till.money_back", 16},
    {TILL_ORDER_CLOSED, 4105, &till_order_closed_entry, "till.order_closed", 8},
    {TILL_CLOCK_TICK, 4106, &clock_tick_entry, "clock.tick", 16},
    {TILL_OUTCALL_WANT, 4107, &outcall_want_entry, "outcall.want", 72},
    {TILL_OUTCALL_GO, 4108, &outcall_go_entry, "outcall.go", 96},
    {TILL_OUTCALL_RESULT, 4109, &outcall_result_entry, "outcall.result", 72},
    {TILL_OUTCALL_DONE, 4110, &outcall_done_entry, "outcall.done", 72},
    {TILL_OUTCALL_REQUEST, 4111, &outcall_request_entry, "outcall.request", 64},
    {TILL_OUTCALL_ANSWERED, 4112, &outcall_answered_entry, "outcall.answered", 104},
    {TILL_IO_BLOB_STORED, 4113, &io_blob_stored_entry, "io.blob_stored", 56},
    {TILL_CLOCK_WAKE, 4114, &clock_wake_entry, "clock.wake", 8}};

static evcat_validity judge(const ev_entry *entry, const void *payload) {
    evcat_validity layout = evcat_layout(entry, payload, entry->fixed_bytes);
    return layout == EVCAT_VALID ? evcat_values(entry, payload, entry->fixed_bytes) : layout;
}

static void t_nineteen_kinds_have_their_numbers_names_and_sizes(ctest_t *test) {
    CHECK_EQ_STR(test, till_catalog.name, "shop.till");
    CHECK_EQ_U64(test, till_catalog.scope, 1);
    CHECK_EQ_U64(test, till_catalog.entry_count, 19);
    CHECK_EQ_U64(test, till_catalog.library_count, 3);
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK_EQ_U64(test, rows[index].kind, rows[index].number);
        CHECK(test, evcat_entry(&till_catalog, rows[index].kind) == rows[index].entry);
        CHECK_EQ_STR(test, rows[index].entry->name, rows[index].name);
        CHECK_EQ_U64(test, rows[index].entry->fixed_bytes, rows[index].bytes);
    }
    CHECK(test, evcat_entry(&till_catalog, TILL_CLOCK_WAKE + 1) == NULL);
}

static void t_the_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&till_catalog, &report), EVCAT_OK);
}

static void t_an_ask_has_no_ranges(ctest_t *test) {
    till_ask ask;
    memset(&ask, 0, sizeof ask);
    CHECK_EQ_I64(test, judge(&till_ask_entry, &ask), EVCAT_VALID);
    memset(&ask, 255, sizeof ask);
    CHECK_EQ_I64(test, judge(&till_ask_entry, &ask), EVCAT_VALID);
}

static void t_the_edges_of_the_ranges(ctest_t *test) {
    till_answer answer = {.outcome = 1u};
    till_payment_opened opened = {.payment = 1u, .order = 1u, .cents = 1000000u};
    till_line_added added = {.order = 1u, .line = 1u, .good = 12u};
    till_payment_unclear unclear = {.payment = 1u, .outcome = 10u};
    CHECK_EQ_I64(test, judge(&till_answer_entry, &answer), EVCAT_VALID);
    answer.outcome = 15u;
    CHECK_EQ_I64(test, judge(&till_answer_entry, &answer), EVCAT_VALID);
    answer.outcome = 16u;
    CHECK_EQ_I64(test, judge(&till_answer_entry, &answer), EVCAT_OUT_OF_RANGE);
    answer.outcome = 0u;
    CHECK_EQ_I64(test, judge(&till_answer_entry, &answer), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge(&till_payment_opened_entry, &opened), EVCAT_VALID);
    opened.cents = 1000001u;
    CHECK_EQ_I64(test, judge(&till_payment_opened_entry, &opened), EVCAT_OUT_OF_RANGE);
    opened.cents = 0u;
    CHECK_EQ_I64(test, judge(&till_payment_opened_entry, &opened), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge(&till_line_added_entry, &added), EVCAT_VALID);
    added.good = 13u;
    CHECK_EQ_I64(test, judge(&till_line_added_entry, &added), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge(&till_payment_unclear_entry, &unclear), EVCAT_VALID);
    unclear.outcome = 11u;
    CHECK_EQ_I64(test, judge(&till_payment_unclear_entry, &unclear), EVCAT_OUT_OF_RANGE);
}

static void t_the_result_and_the_reason_of_an_end(ctest_t *test) {
    till_payment_ended ended = {.payment = 1u, .order = 1u, .cents = 1u, .result = 1u, .why = 1u};
    for (uint16_t result = 1; result <= 5u; result++) {
        ended.result = result;
        CHECK_EQ_I64(test, judge(&till_payment_ended_entry, &ended),
                     result >= 2u && result <= 4u ? EVCAT_VALID : EVCAT_OUT_OF_RANGE);
    }
    ended.result = 2u;
    ended.why = 0u;
    CHECK_EQ_I64(test, judge(&till_payment_ended_entry, &ended), EVCAT_OUT_OF_RANGE);
    ended.why = 3u;
    CHECK_EQ_I64(test, judge(&till_payment_ended_entry, &ended), EVCAT_VALID);
    ended.why = 4u;
    CHECK_EQ_I64(test, judge(&till_payment_ended_entry, &ended), EVCAT_OUT_OF_RANGE);
}

static void t_spare_bytes_must_be_zero(ctest_t *test) {
    till_line_added added = {.order = 1u, .line = 1u, .good = 1u};
    till_order_closed closed = {.order = 1u, .reserved = 1u};
    added.reserved[5] = 1u;
    CHECK_EQ_I64(test, judge(&till_line_added_entry, &added), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, judge(&till_order_closed_entry, &closed), EVCAT_NOT_ZERO);
}

CTEST_SUITE("till_catalog",
            {"nineteen_kinds_have_their_numbers_names_and_sizes", t_nineteen_kinds_have_their_numbers_names_and_sizes},
            {"the_layout_holds", t_the_layout_holds},
            {"an_ask_has_no_ranges", t_an_ask_has_no_ranges},
            {"the_edges_of_the_ranges", t_the_edges_of_the_ranges},
            {"the_result_and_the_reason_of_an_end", t_the_result_and_the_reason_of_an_end},
            {"spare_bytes_must_be_zero", t_spare_bytes_must_be_zero})

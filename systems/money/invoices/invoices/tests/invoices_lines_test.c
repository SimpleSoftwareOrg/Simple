#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices/tests/invoices_bench.h"

enum {
    LINE_BYTES = sizeof(invoices_line),
    FIXED = sizeof(invoices_submit_lines),
    ISSUED_FIELD = 1u << (MONEY_INVOICES_FIELD_ISSUED - 1),
    EIK_FIELD = 1u << (INVOICES_FIELD_EIK - 1)
};

static _Alignas(8) unsigned char request[FIXED + (INVOICES_LINES_MAX + 1) * LINE_BYTES];

static evtest_rc send_lines(uint32_t invoice, uint16_t count, uint16_t tail_lines) {
    invoices_submit_lines fixed = {.call = invoices_bench_call(BENCH_PERSON), .invoice = invoice, .count = count};
    evtest_event event = {.kind = INVOICES_SUBMIT_LINES, .len = FIXED + (uint32_t)tail_lines * LINE_BYTES, .payload = request,
                          .time_us = invoices_bench_time_of(BENCH_DAY), .stored = true};
    memcpy(request, &fixed, sizeof fixed);
    for (uint32_t index = 0; index < tail_lines; index++) {
        invoices_line line = {.quantity_milli = 1000 + index, .net_unit_cents = 150, .vat_permille = 200, .unit = INVOICES_UNIT_PACK};
        memcpy(line.name, "Soda", 4);
        memcpy(request + FIXED + index * LINE_BYTES, &line, sizeof line);
    }
    return evtest_kit_step(invoices_bench_kit(), &event);
}

static invoices_answered_lines answer_at(uint32_t index) {
    invoices_answered_lines answered;
    ev_head head;
    const unsigned char *payload = NULL;
    memset(&answered, 0, sizeof answered);
    if (!evtest_output(&invoices_bench_kit()->bench, index, &head, &payload) || head.kind != INVOICES_ANSWERED_LINES) return answered;
    memcpy(&answered, payload, sizeof answered);
    return answered;
}

static invoices_lines_set part_at(uint32_t index, const invoices_line **lines) {
    invoices_lines_set part;
    ev_head head;
    const unsigned char *payload = NULL;
    memset(&part, 0, sizeof part);
    if (!evtest_output(&invoices_bench_kit()->bench, index, &head, &payload) || head.kind != INVOICES_LINES_SET) return part;
    memcpy(&part, payload, sizeof part);
    if (head.len != sizeof part + (uint32_t)part.count * LINE_BYTES) memset(&part, 0, sizeof part);
    *lines = (const invoices_line *)(const void *)(payload + sizeof part);
    return part;
}

static void t_the_lines_of_a_read_invoice_are_set(ctest_t *test) {
    const invoices_line *lines = NULL;
    invoices_lines_set part;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    CHECK_EQ_I64(test, send_lines(1, 3, 3), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 2);
    part = part_at(0, &lines);
    CHECK_EQ_U64(test, part.invoice, 1);
    CHECK_EQ_U64(test, part.count, 3);
    CHECK_EQ_U64(test, part.parts, 1);
    CHECK_EQ_I64(test, part.issued, BENCH_DAY - 5);
    CHECK(test, memcmp(part.eik, "201234567\0\0\0", 13) == 0);
    CHECK(test, lines != NULL && lines[2].quantity_milli == 1002);
    CHECK_EQ_U64(test, answer_at(1).outcome, INVOICES_OUTCOME_DONE);
    CHECK_EQ_U64(test, answer_at(1).result, INVOICES_RESULT_DONE);
    CHECK_EQ_U64(test, answer_at(1).count, 3);
}

static void t_many_lines_go_in_parts_of_32(ctest_t *test) {
    const invoices_line *lines = NULL;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    CHECK_EQ_I64(test, send_lines(1, 40, 40), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 3);
    CHECK_EQ_U64(test, part_at(0, &lines).count, 32);
    CHECK_EQ_U64(test, part_at(1, &lines).count, 8);
    CHECK_EQ_U64(test, part_at(1, &lines).part, 1);
    CHECK_EQ_U64(test, part_at(1, &lines).parts, 2);
    CHECK(test, lines != NULL && lines[0].quantity_milli == 1032);
    CHECK_EQ_I64(test, send_lines(1, 256, 256), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 9);
    CHECK_EQ_U64(test, answer_at(8).count, 256);
    CHECK_EQ_I64(test, send_lines(1, 0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 2);
    CHECK_EQ_U64(test, part_at(0, &lines).parts, 1);
    CHECK_EQ_U64(test, answer_at(1).outcome, INVOICES_OUTCOME_DONE);
}

static void t_an_invoice_that_cannot_carry_lines_is_refused(ctest_t *test) {
    bench_correction correction;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_I64(test, send_lines(9, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 1);
    CHECK_EQ_U64(test, answer_at(0).outcome, INVOICES_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, answer_at(0).refusal, INVOICES_LINES_UNKNOWN);
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    CHECK_EQ_I64(test, send_lines(1, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, answer_at(0).refusal, INVOICES_LINES_NOT_READ);
    CHECK_EQ_U64(test, bench_add_read(2), 2);
    correction = bench_correction_of(2, EIK_FIELD);
    CHECK_EQ_I64(test, bench_send_correction(&correction), EVTEST_OK);
    CHECK_EQ_I64(test, send_lines(2, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, answer_at(0).refusal, INVOICES_LINES_NO_EIK);
    CHECK_EQ_U64(test, bench_add_read(3), 3);
    correction = bench_correction_of(3, ISSUED_FIELD);
    CHECK_EQ_I64(test, bench_send_correction(&correction), EVTEST_OK);
    CHECK_EQ_I64(test, send_lines(3, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, answer_at(0).refusal, INVOICES_LINES_NO_ISSUED);
    CHECK_EQ_U64(test, answer_at(0).count, 0);
}

static void t_a_request_unlike_its_tail_never_reaches_the_handler(ctest_t *test) {
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    CHECK_EQ_I64(test, send_lines(1, 2, 3), EVTEST_INVALID);
    CHECK_EQ_I64(test, send_lines(1, 257, 257), EVTEST_INVALID);
    CHECK_EQ_I64(test, send_lines(1, 2, 2), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 2);
}

CTEST_SUITE("invoices_lines", {"the_lines_of_a_read_invoice_are_set", t_the_lines_of_a_read_invoice_are_set},
            {"many_lines_go_in_parts_of_32", t_many_lines_go_in_parts_of_32},
            {"an_invoice_that_cannot_carry_lines_is_refused", t_an_invoice_that_cannot_carry_lines_is_refused},
            {"a_request_unlike_its_tail_never_reaches_the_handler",
             t_a_request_unlike_its_tail_never_reaches_the_handler})

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_lines/tests/icash_lines_doc.h"
#include "systems/outside/icash/icash_parse_lines/tests/icash_parse_lines_bench.h"

static evtest_rc answered_with(uint64_t go_seq, uint8_t outcome, uint16_t status) {
    outcall_answered answered = lines_bench_answered(go_seq);
    answered.outcome = outcome;
    answered.status = status;
    return lines_bench_answer(&answered, false);
}

static void plain(void) {
    doc_receipt receipt = doc_plain_receipt();
    doc_line line = doc_plain_line();
    doc_whole(&receipt, &line, 1);
}

static void t_only_receipt_gos_of_the_icash_service_are_kept(ctest_t *test) {
    CHECK(test, lines_bench_reset());
    CHECK(test, lines_bench_go(ICASH_PARSE_LINES_SERVICE, ICASH_OP_COMPLETED, LINES_BENCH_RECEIPT) != 0);
    CHECK(test, lines_bench_go(2, ICASH_OP_RECEIPT, LINES_BENCH_RECEIPT) != 0);
    CHECK(test, lines_bench_go(ICASH_PARSE_LINES_SERVICE, ICASH_OP_BACKFILL, LINES_BENCH_RECEIPT) != 0);
    CHECK(test, lines_bench_go(ICASH_PARSE_LINES_SERVICE, ICASH_OP_LINES + 1, LINES_BENCH_RECEIPT) != 0);
    CHECK_EQ_U64(test, lines_bench_gos()->next, 0);
    CHECK_EQ_U64(test, lines_bench_gos()->gos[0].open, 0);
    CHECK(test, lines_bench_go(ICASH_PARSE_LINES_SERVICE, ICASH_OP_RECEIPT, LINES_BENCH_RECEIPT) != 0);
    CHECK_EQ_U64(test, lines_bench_gos()->next, 1);
    CHECK_EQ_U64(test, lines_bench_gos()->gos[0].receipt, LINES_BENCH_RECEIPT);
}

static void t_a_lines_go_is_kept_and_its_answer_emits_the_lines(ctest_t *test) {
    uint64_t go_seq;
    CHECK(test, lines_bench_reset());
    go_seq = lines_bench_go(ICASH_PARSE_LINES_SERVICE, ICASH_OP_LINES, LINES_BENCH_RECEIPT);
    CHECK_EQ_U64(test, lines_bench_gos()->next, 1);
    CHECK_EQ_U64(test, lines_bench_gos()->gos[0].receipt, LINES_BENCH_RECEIPT);
    plain();
    CHECK_EQ_I64(test, answered_with(go_seq, ICASH_PARSE_LINES_DRIVER_ANSWERED, 200), EVTEST_OK);
    CHECK_EQ_U64(test, lines_bench_outputs(), 1);
}

static void t_an_answer_to_a_go_not_kept_emits_nothing(ctest_t *test) {
    uint64_t other;
    CHECK(test, lines_bench_reset());
    other = lines_bench_go(ICASH_PARSE_LINES_SERVICE, ICASH_OP_COMPLETED, LINES_BENCH_RECEIPT);
    plain();
    CHECK_EQ_I64(test, answered_with(other, ICASH_PARSE_LINES_DRIVER_ANSWERED, 200), EVTEST_OK);
    CHECK_EQ_U64(test, lines_bench_outputs(), 0);
    CHECK_EQ_I64(test, answered_with(other + 7, ICASH_PARSE_LINES_DRIVER_ANSWERED, 200), EVTEST_OK);
    CHECK_EQ_U64(test, lines_bench_outputs(), 0);
}

static void t_a_failed_call_or_status_emits_nothing(ctest_t *test) {
    uint64_t go_seq;
    CHECK(test, lines_bench_reset());
    go_seq = lines_bench_go(ICASH_PARSE_LINES_SERVICE, ICASH_OP_RECEIPT, LINES_BENCH_RECEIPT);
    plain();
    CHECK_EQ_I64(test, answered_with(go_seq, 1, 200), EVTEST_OK);
    CHECK_EQ_U64(test, lines_bench_outputs(), 0);
    CHECK_EQ_I64(test, answered_with(go_seq, ICASH_PARSE_LINES_DRIVER_ANSWERED, 199), EVTEST_OK);
    CHECK_EQ_U64(test, lines_bench_outputs(), 0);
    CHECK_EQ_I64(test, answered_with(go_seq, ICASH_PARSE_LINES_DRIVER_ANSWERED, 200), EVTEST_OK);
    CHECK_EQ_U64(test, lines_bench_outputs(), 1);
}

static void t_a_second_answer_after_the_lines_emits_nothing(ctest_t *test) {
    uint64_t go_seq;
    CHECK(test, lines_bench_reset());
    go_seq = lines_bench_go(ICASH_PARSE_LINES_SERVICE, ICASH_OP_RECEIPT, LINES_BENCH_RECEIPT);
    plain();
    CHECK_EQ_I64(test, answered_with(go_seq, ICASH_PARSE_LINES_DRIVER_ANSWERED, 200), EVTEST_OK);
    CHECK_EQ_U64(test, lines_bench_outputs(), 1);
    CHECK_EQ_I64(test, answered_with(go_seq, ICASH_PARSE_LINES_DRIVER_ANSWERED, 200), EVTEST_OK);
    CHECK_EQ_U64(test, lines_bench_outputs(), 0);
}

static void t_another_receipt_a_bad_body_or_no_date_emits_nothing(ctest_t *test) {
    static const char *const operations[] = {"5002", "5001"};
    doc_receipt receipt = doc_plain_receipt();
    for (uint32_t index = 0; index < 2; index++) {
        CHECK(test, lines_bench_reset());
        receipt.operation = operations[index];
        receipt.complete = index == 0 ? receipt.complete : "'0000-00-00 00:00:00'";
        doc_whole(&receipt, NULL, 0);
        CHECK_EQ_I64(test, answered_with(lines_bench_go(1, ICASH_OP_RECEIPT, LINES_BENCH_RECEIPT), 0, 200), EVTEST_OK);
        CHECK_EQ_U64(test, lines_bench_outputs(), 0);
    }
    CHECK(test, lines_bench_reset());
    doc_begin();
    doc_put("{'status':1,'data':[]}");
    CHECK_EQ_I64(test, answered_with(lines_bench_go(1, ICASH_OP_RECEIPT, LINES_BENCH_RECEIPT), 0, 200), EVTEST_OK);
    CHECK_EQ_U64(test, lines_bench_outputs(), 0);
}

static void t_the_ring_keeps_the_last_four_gos(ctest_t *test) {
    uint64_t first;
    CHECK(test, lines_bench_reset());
    first = lines_bench_go(1, ICASH_OP_RECEIPT, LINES_BENCH_RECEIPT);
    for (uint32_t index = 1; index < 4; index++) CHECK(test, lines_bench_go(1, ICASH_OP_RECEIPT, LINES_BENCH_RECEIPT + index) != 0);
    CHECK(test, icash_parse_lines_go_of(lines_bench_gos(), first) != NULL);
    CHECK(test, lines_bench_go(1, ICASH_OP_RECEIPT, LINES_BENCH_RECEIPT + 4) != 0);
    CHECK(test, icash_parse_lines_go_of(lines_bench_gos(), first) == NULL);
    CHECK(test, icash_parse_lines_go_of(lines_bench_gos(), 0) == NULL);
    CHECK(test, icash_parse_lines_go_of(NULL, first) == NULL);
    plain();
    CHECK_EQ_I64(test, answered_with(first, 0, 200), EVTEST_OK);
    CHECK_EQ_U64(test, lines_bench_outputs(), 0);
}

CTEST_SUITE("icash_parse_lines_claim",
            {"only_receipt_gos_of_the_icash_service_are_kept", t_only_receipt_gos_of_the_icash_service_are_kept},
            {"a_lines_go_is_kept_and_its_answer_emits_the_lines", t_a_lines_go_is_kept_and_its_answer_emits_the_lines},
            {"an_answer_to_a_go_not_kept_emits_nothing", t_an_answer_to_a_go_not_kept_emits_nothing},
            {"a_failed_call_or_status_emits_nothing", t_a_failed_call_or_status_emits_nothing},
            {"a_second_answer_after_the_lines_emits_nothing", t_a_second_answer_after_the_lines_emits_nothing},
            {"another_receipt_a_bad_body_or_no_date_emits_nothing", t_another_receipt_a_bad_body_or_no_date_emits_nothing},
            {"the_ring_keeps_the_last_four_gos", t_the_ring_keeps_the_last_four_gos})

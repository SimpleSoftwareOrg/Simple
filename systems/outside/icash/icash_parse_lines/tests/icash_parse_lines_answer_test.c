#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_lines/tests/icash_lines_doc.h"
#include "systems/outside/icash/icash_parse_lines/tests/icash_parse_lines_bench.h"

static lines_bench_out found;

static uint64_t asked(void) {
    return lines_bench_go(ICASH_PARSE_LINES_SERVICE, ICASH_OP_RECEIPT, LINES_BENCH_RECEIPT);
}

static evtest_rc answer(uint64_t go_seq, bool in_blob) {
    outcall_answered answered = lines_bench_answered(go_seq);
    return lines_bench_answer(&answered, in_blob);
}

static void plain_doc(const char *cash_register, uint32_t count) {
    doc_receipt receipt = doc_plain_receipt();
    doc_line lines[2] = {doc_plain_line(), doc_plain_line()};
    lines[1].inventory = "'9001'";
    lines[1].quantity = "'1.00000'";
    lines[1].price = "'1.000000'";
    receipt.cash_register = cash_register;
    doc_receipt_open(&receipt);
    doc_put(",'OperationSaleItems':[");
    for (uint32_t index = 0; index < count; index++) doc_put_line(&lines[index], index == 0);
    doc_put("]");
    doc_receipt_close();
}

static void t_a_claimed_receipt_answer_emits_its_lines_once(ctest_t *test) {
    uint64_t go_seq;
    CHECK(test, lines_bench_reset());
    go_seq = asked();
    plain_doc("4", 2);
    CHECK_EQ_I64(test, answer(go_seq, false), EVTEST_OK);
    CHECK_EQ_U64(test, lines_bench_outputs(), 1);
    CHECK(test, lines_bench_output(0, &found));
    CHECK_EQ_U64(test, found.length, 32 + 2 * 36);
    CHECK_EQ_U64(test, found.head.receipt, LINES_BENCH_RECEIPT);
    CHECK_EQ_I64(test, found.head.night, LINES_BENCH_NIGHT);
    CHECK_EQ_I64(test, found.head.complete_utc, LINES_BENCH_NOW);
    CHECK_EQ_I64(test, found.head.total_cents, 950);
    CHECK_EQ_U64(test, found.head.cash_register, MIX_REG_BAR);
    CHECK_EQ_U64(test, found.head.status, MIX_STATUS_NORMAL);
    CHECK_EQ_U64(test, found.head.kind, MIX_KIND_SALE);
    CHECK_EQ_U64(test, found.head.flags, MIX_FLAG_TOTAL_KNOWN);
    CHECK_EQ_U64(test, found.head.part * 100u + found.head.parts * 10u + found.head.line_count, 12);
    CHECK_EQ_U64(test, lines_bench_gos()->emitted, 1);
    CHECK_EQ_U64(test, lines_bench_gos()->gos[0].open, 0);
}

static void t_the_lines_carry_inventory_quantity_prices_and_the_tip_flag(ctest_t *test) {
    CHECK(test, lines_bench_reset());
    plain_doc("4", 2);
    CHECK_EQ_I64(test, answer(asked(), true), EVTEST_OK);
    CHECK(test, lines_bench_output(0, &found));
    CHECK_EQ_STR(test, found.lines[0].inventory, "1001");
    CHECK_EQ_I64(test, found.lines[0].quantity_milli, 2000);
    CHECK_EQ_I64(test, found.lines[0].unit_cents, 475);
    CHECK_EQ_I64(test, found.lines[0].line_cents, 950);
    CHECK_EQ_U64(test, found.lines[0].line_status, MIX_STATUS_NORMAL);
    CHECK_EQ_U64(test, found.lines[0].line_flags, 0);
    CHECK_EQ_STR(test, found.lines[1].inventory, "9001");
    CHECK_EQ_I64(test, found.lines[1].line_cents, 100);
    CHECK_EQ_U64(test, found.lines[1].line_flags, MIX_LINE_TIP);
}

static void t_the_register_is_door_bar_or_other_by_the_tills(ctest_t *test) {
    static const char *const registers[] = {"1", "4", "6", "2", "0", "null"};
    static const uint8_t classes[] = {MIX_REG_DOOR, MIX_REG_BAR, MIX_REG_BAR, MIX_REG_OTHER, MIX_REG_OTHER, MIX_REG_OTHER};
    for (uint32_t index = 0; index < 6; index++) {
        CHECK(test, lines_bench_reset());
        plain_doc(registers[index], 1);
        CHECK_EQ_I64(test, answer(asked(), false), EVTEST_OK);
        CHECK(test, lines_bench_output(0, &found));
        CHECK_EQ_U64(test, found.head.cash_register, classes[index]);
    }
}

static void t_without_tills_every_register_is_other_and_no_line_a_tip(ctest_t *test) {
    icash_parse_receipts_tills none;
    memset(&none, 0, sizeof none);
    CHECK(test, lines_bench_reset());
    lines_bench_tills(&none);
    plain_doc("1", 2);
    CHECK_EQ_I64(test, answer(asked(), false), EVTEST_OK);
    CHECK(test, lines_bench_output(0, &found));
    CHECK_EQ_U64(test, found.head.cash_register, MIX_REG_OTHER);
    CHECK_EQ_U64(test, found.lines[1].line_flags, 0);
}

static void t_a_receipt_without_lines_emits_its_head_alone(ctest_t *test) {
    CHECK(test, lines_bench_reset());
    plain_doc("4", 0);
    CHECK_EQ_I64(test, answer(asked(), false), EVTEST_OK);
    CHECK(test, lines_bench_output(0, &found));
    CHECK_EQ_U64(test, found.length, 32);
    CHECK_EQ_U64(test, found.head.line_count, 0);
}

static bool answered_with(uint32_t count) {
    static doc_line many[ICASH_LINES_MAX + 1];
    doc_receipt receipt = doc_plain_receipt();
    for (uint32_t index = 0; index < count; index++) many[index] = doc_plain_line();
    if (!lines_bench_reset()) return false;
    doc_whole(&receipt, many, count);
    return answer(asked(), true) == EVTEST_OK;
}

static void t_a_receipt_of_sixty_four_lines_is_one_part(ctest_t *test) {
    CHECK(test, answered_with(MIX_LINES_MAX) && lines_bench_outputs() == 1);
    CHECK(test, lines_bench_output(0, &found));
    CHECK_EQ_U64(test, found.head.line_count, 64);
    CHECK_EQ_U64(test, found.head.parts, 1);
    CHECK_EQ_U64(test, found.length, 32 + 64 * 36);
    CHECK_EQ_U64(test, found.head.flags, MIX_FLAG_TOTAL_KNOWN);
}

static bool part_is(uint8_t part, uint32_t lines) {
    return lines_bench_output(part, &found) && found.head.part == part && found.head.parts == 2 && found.head.line_count == lines;
}

static void t_a_longer_receipt_comes_in_two_parts(ctest_t *test) {
    CHECK(test, answered_with(MIX_LINES_MAX + 1) && lines_bench_outputs() == 2);
    CHECK(test, part_is(0, 64));
    CHECK(test, part_is(1, 1));
    CHECK_EQ_U64(test, found.head.flags, MIX_FLAG_TOTAL_KNOWN);
    CHECK_EQ_STR(test, found.lines[0].inventory, "1001");
}

static void t_lines_past_the_second_part_are_flagged(ctest_t *test) {
    CHECK(test, answered_with(ICASH_LINES_MAX) && lines_bench_outputs() == 2 && lines_bench_output(1, &found));
    CHECK_EQ_U64(test, found.head.flags, MIX_FLAG_TOTAL_KNOWN);
    CHECK(test, answered_with(ICASH_LINES_MAX + 1) && lines_bench_outputs() == 2 && lines_bench_output(1, &found));
    CHECK_EQ_U64(test, found.head.line_count, 64);
    CHECK_EQ_U64(test, found.head.flags, MIX_FLAG_TOTAL_KNOWN | MIX_FLAG_MORE);
}

CTEST_SUITE("icash_parse_lines_answer",
            {"a_claimed_receipt_answer_emits_its_lines_once", t_a_claimed_receipt_answer_emits_its_lines_once},
            {"the_lines_carry_inventory_quantity_prices_and_the_tip_flag",
             t_the_lines_carry_inventory_quantity_prices_and_the_tip_flag},
            {"the_register_is_door_bar_or_other_by_the_tills", t_the_register_is_door_bar_or_other_by_the_tills},
            {"without_tills_every_register_is_other_and_no_line_a_tip",
             t_without_tills_every_register_is_other_and_no_line_a_tip},
            {"a_receipt_without_lines_emits_its_head_alone", t_a_receipt_without_lines_emits_its_head_alone},
            {"a_receipt_of_sixty_four_lines_is_one_part", t_a_receipt_of_sixty_four_lines_is_one_part},
            {"a_longer_receipt_comes_in_two_parts", t_a_longer_receipt_comes_in_two_parts},
            {"lines_past_the_second_part_are_flagged", t_lines_past_the_second_part_are_flagged})

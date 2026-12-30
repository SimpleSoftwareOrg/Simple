#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/reljudge/reljudge.h"
#include "lib/ds/reljudge/tests/reljudge_kit.h"

enum { MOST = 4 };

static const reljudge_row g_waived[] = {{.rule = RELJUDGE_NEW, .kind = KIT_WAIVED}, {.rule = RELJUDGE_OLD_CANNOT_READ, .kind = KIT_WAIVED}};

typedef struct sides {
    uint16_t before[MOST];
    uint16_t after[MOST];
} sides;

static reljudge_side side_of(const uint16_t *kinds, reljudge_record *records) {
    reljudge_side side = {.records = records};
    while (side.count < MOST && kinds[side.count] != 0) {
        records[side.count] = reljudge_kit_bare(kinds[side.count]);
        side.count++;
    }
    return side;
}

static reljudge_answer judged(const reljudge_row *rows, uint32_t count, sides kinds) {
    reljudge_record before[MOST];
    reljudge_record after[MOST];
    reljudge_book book = reljudge_kit_book(rows, count);
    reljudge_step step = {.before = side_of(kinds.before, before), .after = side_of(kinds.after, after)};
    return reljudge_judge(&book, &step);
}

static void wrong_kinds(ctest_t *test, const reljudge_answer *answer, reljudge_difference first) {
    reljudge_kit_is(test, answer, RELJUDGE_WRONG, &first);
}

static void t_an_undeclared_new_kind_is_wrong_and_says_unread(ctest_t *test) {
    reljudge_row unread = {.rule = RELJUDGE_OLD_CANNOT_READ, .kind = KIT_WAIVED};
    sides kinds = {{KIT_POINTS}, {KIT_WAIVED, KIT_POINTS}};
    reljudge_answer answer = judged(NULL, 0, kinds);
    wrong_kinds(test, &answer, (reljudge_difference){0, 1, RELJUDGE_UNREAD, 0, 0, KIT_WAIVED});
    answer = judged(&unread, 1, kinds);
    wrong_kinds(test, &answer, (reljudge_difference){0, 1, RELJUDGE_ADDED, 0, 0, KIT_WAIVED});
    answer = judged(NULL, 0, (sides){{0}, {KIT_UNKNOWN}});
    wrong_kinds(test, &answer, (reljudge_difference){0, 1, RELJUDGE_UNREAD, 0, 0, KIT_UNKNOWN});
}

static void t_a_new_kind_needs_both_rows_when_the_old_version_cannot_read_it(ctest_t *test) {
    sides kinds = {{KIT_POINTS}, {KIT_WAIVED, KIT_POINTS, KIT_WAIVED}};
    reljudge_difference first = {.after = 2, .reason = RELJUDGE_ADDED, .kind = KIT_WAIVED};
    reljudge_answer answer = judged(g_waived, 1, kinds);
    wrong_kinds(test, &answer, (reljudge_difference){0, 2, RELJUDGE_UNREAD, 0, 0, KIT_WAIVED});
    answer = judged(g_waived, 2, kinds);
    reljudge_kit_is(test, &answer, RELJUDGE_WANTED, &first);
    CHECK_EQ_U64(test, answer.shown, 1);
    CHECK_EQ_U64(test, answer.due, 0);
}

static void t_a_new_kind_that_the_old_version_reads_needs_one_row(ctest_t *test) {
    reljudge_row row = {.rule = RELJUDGE_NEW, .kind = KIT_POINTS};
    reljudge_answer answer = judged(NULL, 0, (sides){{0}, {KIT_POINTS}});
    wrong_kinds(test, &answer, (reljudge_difference){0, 1, RELJUDGE_ADDED, 0, 0, KIT_POINTS});
    answer = judged(&row, 1, (sides){{0}, {KIT_POINTS}});
    CHECK_EQ_U64(test, answer.verdict, RELJUDGE_WANTED);
    row.kind = KIT_WAIVED;
    answer = judged(&row, 1, (sides){{0}, {KIT_POINTS}});
    CHECK_EQ_U64(test, answer.verdict, RELJUDGE_WRONG);
}

static void t_one_more_of_a_kind_that_both_send_is_wrong(ctest_t *test) {
    reljudge_row row = {.rule = RELJUDGE_NEW, .kind = KIT_POINTS};
    reljudge_answer answer = judged(&row, 1, (sides){{KIT_POINTS}, {KIT_POINTS, KIT_POINTS}});
    wrong_kinds(test, &answer, (reljudge_difference){1, 2, RELJUDGE_ADDED, 0, 0, KIT_POINTS});
}

static void t_a_missing_kind_is_wrong(ctest_t *test) {
    reljudge_row row = {.rule = RELJUDGE_NEW, .kind = KIT_POINTS};
    reljudge_answer answer = judged(&row, 1, (sides){{KIT_POINTS}, {0}});
    wrong_kinds(test, &answer, (reljudge_difference){1, 0, RELJUDGE_MISSING, 0, 0, KIT_POINTS});
    answer = judged(&row, 1, (sides){{KIT_UNKNOWN, KIT_POINTS, KIT_POINTS}, {KIT_UNKNOWN, KIT_POINTS}});
    wrong_kinds(test, &answer, (reljudge_difference){2, 1, RELJUDGE_MISSING, 0, 0, KIT_POINTS});
}

static void t_the_order_of_kinds_matters(ctest_t *test) {
    reljudge_answer answer = judged(NULL, 0, (sides){{KIT_POINTS, KIT_UNKNOWN}, {KIT_UNKNOWN, KIT_POINTS}});
    wrong_kinds(test, &answer, (reljudge_difference){1, 1, RELJUDGE_ORDER, 0, 0, KIT_POINTS});
    answer = judged(NULL, 0, (sides){{KIT_POINTS, KIT_UNKNOWN}, {KIT_POINTS, KIT_UNKNOWN}});
    reljudge_kit_same(test, &answer);
}

static reljudge_answer fee_pairs(const reljudge_kit_fee *before, const reljudge_kit_fee *after, bool with_new) {
    reljudge_record old_records[] = {reljudge_kit_of_fee(&before[0]), reljudge_kit_of_fee(&before[1])};
    reljudge_record new_records[] = {reljudge_kit_of_fee(&after[0]), reljudge_kit_of_fee(&after[1]), reljudge_kit_bare(KIT_WAIVED)};
    reljudge_book book = reljudge_kit_book(g_waived, 2);
    reljudge_step step = {.before = {old_records, 2}, .after = {new_records, with_new ? 3 : 2}};
    return reljudge_judge(&book, &step);
}

static reljudge_answer fee_stays_and_waived_comes(const reljudge_row *rows, bool waived_first) {
    reljudge_kit_fee fee = reljudge_kit_fee_of(KIT_FRANCE, 10000, 200);
    reljudge_record before = reljudge_kit_of_fee(&fee);
    reljudge_record after[] = {before, reljudge_kit_bare(KIT_WAIVED), before};
    reljudge_book book = reljudge_kit_book(rows, 3);
    reljudge_step step = {.before = {&before, 1}, .after = {waived_first ? &after[1] : after, 2}};
    return reljudge_judge(&book, &step);
}

static void t_a_change_that_did_not_show_stays_due_beside_one_that_did(ctest_t *test) {
    static reljudge_row rows[3];
    reljudge_answer answer;
    rows[0] = reljudge_kit_french_fee();
    rows[1] = g_waived[0];
    rows[2] = g_waived[1];
    for (uint32_t turn = 0; turn < 2; turn++) {
        answer = fee_stays_and_waived_comes(rows, turn == 1);
        CHECK_EQ_U64(test, answer.verdict, RELJUDGE_WANTED);
        CHECK_EQ_U64(test, answer.due, 1);
        CHECK_EQ_U64(test, answer.shown, 2);
    }
}

static void t_the_order_of_two_equal_kinds_matters(ctest_t *test) {
    reljudge_kit_fee fees[] = {reljudge_kit_fee_of(KIT_FRANCE, 1, 10), reljudge_kit_fee_of(KIT_FRANCE, 1, 20)};
    reljudge_kit_fee turned[] = {fees[1], fees[0]};
    reljudge_difference first = {10, 20, RELJUDGE_VALUE, KIT_FEE_FEE, 8, KIT_FEE};
    reljudge_answer answer = fee_pairs(fees, turned, false);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
    answer = fee_pairs(fees, fees, false);
    reljudge_kit_same(test, &answer);
}

static void t_the_first_wrong_difference_is_named(ctest_t *test) {
    reljudge_kit_fee before[] = {reljudge_kit_fee_of(KIT_FRANCE, 1, 10), reljudge_kit_fee_of(KIT_FRANCE, 1, 20)};
    reljudge_kit_fee after[] = {before[0], before[1]};
    static const reljudge_difference first = {20, 21, RELJUDGE_VALUE, KIT_FEE_FEE, 8, KIT_FEE};
    reljudge_answer answer;
    after[1].fee++;
    answer = fee_pairs(before, after, true);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
    after[1].fee--;
    answer = fee_pairs(before, after, true);
    CHECK_EQ_U64(test, answer.verdict, RELJUDGE_WANTED);
}

static void t_a_wrong_difference_replaces_a_wanted_one(ctest_t *test) {
    reljudge_row row = reljudge_kit_change(KIT_FEE, KIT_FEE_FEE);
    reljudge_kit_fee before = reljudge_kit_fee_of(KIT_FRANCE, 1, 10);
    reljudge_kit_fee after = reljudge_kit_fee_of(KIT_FRANCE, 2, 11);
    reljudge_difference first = {1, 2, RELJUDGE_VALUE, KIT_FEE_PRICE, 16, KIT_FEE};
    reljudge_answer answer;
    row.low = row.high = 1;
    answer = reljudge_kit_fees(&row, &before, &after);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
}

static void t_the_first_wrong_field_of_a_record_is_named(ctest_t *test) {
    reljudge_kit_fee before = reljudge_kit_fee_of(KIT_FRANCE, 1, 10);
    reljudge_kit_fee after = reljudge_kit_fee_of(KIT_BRITAIN, 1, 11);
    reljudge_difference first = {10, 11, RELJUDGE_VALUE, KIT_FEE_FEE, 8, KIT_FEE};
    reljudge_answer answer = reljudge_kit_fees(NULL, &before, &after);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
}

static void t_nothing_on_both_sides_is_the_same(ctest_t *test) {
    reljudge_answer answer = judged(NULL, 0, (sides){{0}, {0}});
    reljudge_kit_same(test, &answer);
}

CTEST_SUITE("reljudge_kinds",
            {"an_undeclared_new_kind_is_wrong_and_says_unread", t_an_undeclared_new_kind_is_wrong_and_says_unread},
            {"a_new_kind_needs_both_rows_when_the_old_version_cannot_read_it",
             t_a_new_kind_needs_both_rows_when_the_old_version_cannot_read_it},
            {"a_new_kind_that_the_old_version_reads_needs_one_row", t_a_new_kind_that_the_old_version_reads_needs_one_row},
            {"one_more_of_a_kind_that_both_send_is_wrong", t_one_more_of_a_kind_that_both_send_is_wrong},
            {"a_missing_kind_is_wrong", t_a_missing_kind_is_wrong},
            {"the_order_of_kinds_matters", t_the_order_of_kinds_matters},
            {"a_change_that_did_not_show_stays_due_beside_one_that_did",
             t_a_change_that_did_not_show_stays_due_beside_one_that_did},
            {"the_order_of_two_equal_kinds_matters", t_the_order_of_two_equal_kinds_matters},
            {"the_first_wrong_difference_is_named", t_the_first_wrong_difference_is_named},
            {"a_wrong_difference_replaces_a_wanted_one", t_a_wrong_difference_replaces_a_wanted_one},
            {"the_first_wrong_field_of_a_record_is_named", t_the_first_wrong_field_of_a_record_is_named},
            {"nothing_on_both_sides_is_the_same", t_nothing_on_both_sides_is_the_same})

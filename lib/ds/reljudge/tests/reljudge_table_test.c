#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/reljudge/reljudge.h"
#include "lib/ds/reljudge/tests/reljudge_kit.h"

enum { KIND = 9, LENGTH = 16, GAP_AT = 9 };

static const reljudge_field g_whole[] = {{0, 8, RELJUDGE_UNSIGNED}, {8, 8, RELJUDGE_BYTES}};
static const reljudge_field g_gap[] = {{0, 8, RELJUDGE_UNSIGNED}, {10, 6, RELJUDGE_BYTES}};
static const reljudge_field g_overlap[] = {{0, 8, RELJUDGE_UNSIGNED}, {7, 8, RELJUDGE_BYTES}, {15, 1, RELJUDGE_BYTES}};
static const reljudge_field g_shifted[] = {{0, 8, RELJUDGE_UNSIGNED}, {10, 6, RELJUDGE_BYTES}, {10, 2, RELJUDGE_BYTES}};
static const reljudge_field g_wrapped[] = {{0, 8, RELJUDGE_BYTES}, {8, UINT32_MAX - 7u, RELJUDGE_BYTES}, {0, 16, RELJUDGE_BYTES}};
static const reljudge_field g_part[] = {{0, 8, RELJUDGE_PART}, {8, 8, RELJUDGE_UNSIGNED}};
static const reljudge_field g_odd_width[] = {{0, 3, RELJUDGE_UNSIGNED}, {3, 13, RELJUDGE_BYTES}};
static const reljudge_field g_wide_number[] = {{0, 16, RELJUDGE_SIGNED}};
static const reljudge_field g_empty[] = {{0, 0, RELJUDGE_BYTES}, {0, 16, RELJUDGE_BYTES}};
static const reljudge_field g_too_long[] = {{0, 8, RELJUDGE_UNSIGNED}, {8, 9, RELJUDGE_BYTES}};

static reljudge_kind kind_of(const reljudge_field *fields, uint32_t count) {
    return (reljudge_kind){.fields = fields, .fixed_fields = count, .fixed_bytes = LENGTH, .kind = KIND, .old_reads = true};
}

static reljudge_answer with_kind(const reljudge_kind *kind, const unsigned char *before, const unsigned char *after) {
    reljudge_record old_record = {before, LENGTH, KIND};
    reljudge_record new_record = {after, LENGTH, KIND};
    reljudge_book book = {.kinds = kind, .kind_count = 1};
    reljudge_step step = {.before = {&old_record, 1}, .after = {&new_record, 1}};
    return reljudge_judge(&book, &step);
}

static void misfit(ctest_t *test, reljudge_kind kind) {
    unsigned char before[LENGTH] = {0};
    unsigned char after[LENGTH] = {0};
    reljudge_difference first = {LENGTH, LENGTH, RELJUDGE_MISFIT, 0, 0, KIND};
    reljudge_answer answer = with_kind(&kind, before, after);
    reljudge_kit_same(test, &answer);
    after[GAP_AT] = 1;
    answer = with_kind(&kind, before, after);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
}

static void t_a_table_that_leaves_bytes_out_cannot_hide_them(ctest_t *test) {
    unsigned char before[LENGTH] = {0};
    unsigned char after[LENGTH] = {0};
    reljudge_kind whole = kind_of(g_whole, 2);
    after[GAP_AT] = 1;
    CHECK_EQ_U64(test, with_kind(&whole, before, after).first.reason, RELJUDGE_VALUE);
    misfit(test, kind_of(g_gap, 2));
    misfit(test, kind_of(g_whole, 1));
    misfit(test, kind_of(g_overlap, 3));
    misfit(test, kind_of(g_shifted, 3));
    misfit(test, kind_of(NULL, 0));
}

static void t_a_field_that_no_number_has_is_refused(ctest_t *test) {
    misfit(test, kind_of(g_odd_width, 2));
    misfit(test, kind_of(g_wide_number, 1));
    misfit(test, kind_of(g_empty, 2));
    misfit(test, kind_of(g_too_long, 2));
    misfit(test, kind_of(g_wrapped, 3));
}

static void t_a_list_without_size_or_fields_is_refused(ctest_t *test) {
    reljudge_kind list = kind_of(g_whole, 1);
    list.fixed_bytes = 8;
    list.tail = RELJUDGE_LIST_TAIL;
    misfit(test, list);
    list.item_bytes = 8;
    misfit(test, list);
    list.item_bytes = 5;
    misfit(test, list);
}

static void t_a_record_of_another_length_than_its_table_is_wrong(ctest_t *test) {
    reljudge_kit_fee fee = reljudge_kit_fee_of(KIT_FRANCE, 1, 1);
    reljudge_record whole = reljudge_kit_of_fee(&fee);
    reljudge_record cut = whole;
    reljudge_difference first = {sizeof fee, sizeof fee - 1, RELJUDGE_MISFIT, 0, 0, KIT_FEE};
    reljudge_answer answer;
    cut.length--;
    answer = reljudge_kit_judge(NULL, whole, cut);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
    first.before = first.after;
    first.after = sizeof fee;
    answer = reljudge_kit_judge(NULL, cut, whole);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
    answer = reljudge_kit_judge(NULL, cut, cut);
    reljudge_kit_same(test, &answer);
}

static void t_a_record_longer_than_its_table_is_wrong(ctest_t *test) {
    static const unsigned char bytes[sizeof(reljudge_kit_fee) + 1] = {0};
    reljudge_record whole = {bytes, sizeof(reljudge_kit_fee), KIT_FEE};
    reljudge_record longer = {bytes, sizeof bytes, KIT_FEE};
    reljudge_difference first = {whole.length, longer.length, RELJUDGE_MISFIT, 0, 0, KIT_FEE};
    reljudge_answer answer = reljudge_kit_judge(NULL, whole, longer);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
}

static void t_a_text_that_ends_before_its_tail_is_wrong(ctest_t *test) {
    static const unsigned char bytes[] = {1, 0, 0, 0, 2, 0, 0, 0};
    reljudge_record before = {&bytes[0], 4, KIT_LETTER};
    reljudge_record after = {&bytes[4], 4, KIT_LETTER};
    reljudge_difference first = {4, 4, RELJUDGE_MISFIT, 0, 0, KIT_LETTER};
    reljudge_answer answer = reljudge_kit_judge(NULL, before, after);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
}

static void t_a_length_without_a_text_is_never_declared(ctest_t *test) {
    static const unsigned char bytes[2][LENGTH] = {{1}, {2}};
    reljudge_kind kind = kind_of(g_part, 2);
    reljudge_row row = {.rule = RELJUDGE_CHANGE, .range = RELJUDGE_ANY, .field = 2, .kind = KIND};
    reljudge_record before = {bytes[0], LENGTH, KIND};
    reljudge_record after = {bytes[1], LENGTH, KIND};
    reljudge_book book = {.kinds = &kind, .rows = &row, .kind_count = 1, .row_count = 1};
    reljudge_step step = {.before = {&before, 1}, .after = {&after, 1}};
    CHECK_EQ_U64(test, reljudge_judge(&book, &step).verdict, RELJUDGE_WRONG);
}

static void t_a_kind_that_no_table_names_must_be_equal(ctest_t *test) {
    static const unsigned char bytes[] = {1, 2};
    reljudge_record before = {&bytes[0], 1, KIT_UNKNOWN};
    reljudge_record after = {&bytes[1], 1, KIT_UNKNOWN};
    reljudge_answer answer = reljudge_kit_judge(NULL, before, after);
    CHECK_EQ_U64(test, answer.first.reason, RELJUDGE_MISFIT);
    CHECK_EQ_U64(test, answer.verdict, RELJUDGE_WRONG);
    answer = reljudge_kit_judge(NULL, before, before);
    reljudge_kit_same(test, &answer);
}

static void t_every_byte_counts_also_padding(ctest_t *test) {
    reljudge_kit_fee before = reljudge_kit_fee_of(KIT_FRANCE, 1, 1);
    for (uint32_t index = 0; index < sizeof before; index++) {
        reljudge_kit_fee after = before;
        unsigned char bytes[sizeof before];
        memcpy(bytes, &before, sizeof before);
        bytes[index] ^= 1u;
        memcpy(&after, bytes, sizeof after);
        CHECK_EQ_U64(test, reljudge_kit_fees(NULL, &before, &after).verdict, RELJUDGE_WRONG);
    }
}

static reljudge_verdict fee_and_code(const reljudge_row *row) {
    reljudge_kit_fee before = reljudge_kit_fee_of(KIT_FRANCE, 100, 1);
    reljudge_kit_fee after = before;
    if (row->field == KIT_FEE_CODE) after.code[0] = 'B';
    if (row->field == KIT_FEE_PADDING) after.padding[1] = 1;
    if (row->field == KIT_FEE_FEE) after.fee = 2;
    return reljudge_kit_fees(row, &before, &after).verdict;
}

static void t_any_is_for_text_and_a_range_for_numbers(ctest_t *test) {
    reljudge_row row = reljudge_kit_change(KIT_FEE, KIT_FEE_CODE);
    row.range = RELJUDGE_ANY;
    CHECK_EQ_U64(test, fee_and_code(&row), RELJUDGE_WANTED);
    row.field = KIT_FEE_PADDING;
    CHECK_EQ_U64(test, fee_and_code(&row), RELJUDGE_WRONG);
    row.field = KIT_FEE_FEE;
    CHECK_EQ_U64(test, fee_and_code(&row), RELJUDGE_WRONG);
    row.range = RELJUDGE_UNITS;
    row.low = -1;
    row.high = 1;
    CHECK_EQ_U64(test, fee_and_code(&row), RELJUDGE_WANTED);
    row.field = KIT_FEE_CODE;
    CHECK_EQ_U64(test, fee_and_code(&row), RELJUDGE_WRONG);
}

static void t_a_row_that_cannot_be_right_allows_nothing(ctest_t *test) {
    reljudge_row good = reljudge_kit_change(KIT_FEE, KIT_FEE_FEE);
    reljudge_row row;
    good.range = RELJUDGE_SHARE;
    good.base.field = KIT_FEE_PRICE;
    good.low = good.high = 1;
    row = good;
    CHECK_EQ_U64(test, fee_and_code(&row), RELJUDGE_WANTED);
    row.low = 2;
    CHECK_EQ_U64(test, fee_and_code(&row), RELJUDGE_WRONG);
    row = good;
    for (uint32_t index = 0; index < RELJUDGE_CONDITIONS; index++) row.where[index].equals = 7;
    row.conditions = RELJUDGE_CONDITIONS;
    CHECK_EQ_U64(test, fee_and_code(&row), RELJUDGE_WANTED);
    row.conditions = RELJUDGE_CONDITIONS + 1;
    CHECK_EQ_U64(test, fee_and_code(&row), RELJUDGE_WRONG);
    row = good;
    row.low = 0;
    row.base.field = KIT_FEE_CODE;
    CHECK_EQ_U64(test, fee_and_code(&row), RELJUDGE_WRONG);
    row.base.field = KIT_FEE_FIELDS;
    CHECK_EQ_U64(test, fee_and_code(&row), RELJUDGE_WRONG);
    row = good;
    row.kind = KIT_ORDER;
    CHECK_EQ_U64(test, fee_and_code(&row), RELJUDGE_WRONG);
    row = good;
    row.rule = RELJUDGE_NEW;
    CHECK_EQ_U64(test, fee_and_code(&row), RELJUDGE_WRONG);
}

static void t_the_65th_row_is_not_looked_at(ctest_t *test) {
    static reljudge_row rows[RELJUDGE_ROWS + 1];
    reljudge_record new_record = reljudge_kit_bare(KIT_POINTS);
    reljudge_book book = reljudge_kit_book(rows, RELJUDGE_ROWS + 1);
    reljudge_step step = {.after = {&new_record, 1}};
    rows[RELJUDGE_ROWS] = (reljudge_row){.rule = RELJUDGE_NEW, .kind = KIT_POINTS};
    CHECK_EQ_U64(test, reljudge_judge(&book, &step).verdict, RELJUDGE_WRONG);
    rows[RELJUDGE_ROWS - 1] = rows[RELJUDGE_ROWS];
    CHECK_EQ_U64(test, reljudge_judge(&book, &step).shown, (uint64_t)1 << (RELJUDGE_ROWS - 1));
}

CTEST_SUITE("reljudge_table",
            {"a_table_that_leaves_bytes_out_cannot_hide_them", t_a_table_that_leaves_bytes_out_cannot_hide_them},
            {"a_field_that_no_number_has_is_refused", t_a_field_that_no_number_has_is_refused},
            {"a_list_without_size_or_fields_is_refused", t_a_list_without_size_or_fields_is_refused},
            {"a_record_of_another_length_than_its_table_is_wrong", t_a_record_of_another_length_than_its_table_is_wrong},
            {"a_record_longer_than_its_table_is_wrong", t_a_record_longer_than_its_table_is_wrong},
            {"a_text_that_ends_before_its_tail_is_wrong", t_a_text_that_ends_before_its_tail_is_wrong},
            {"a_length_without_a_text_is_never_declared", t_a_length_without_a_text_is_never_declared},
            {"a_kind_that_no_table_names_must_be_equal", t_a_kind_that_no_table_names_must_be_equal},
            {"every_byte_counts_also_padding", t_every_byte_counts_also_padding},
            {"any_is_for_text_and_a_range_for_numbers", t_any_is_for_text_and_a_range_for_numbers},
            {"a_row_that_cannot_be_right_allows_nothing", t_a_row_that_cannot_be_right_allows_nothing},
            {"the_65th_row_is_not_looked_at", t_the_65th_row_is_not_looked_at})

#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/reljudge/reljudge.h"
#include "lib/ds/reljudge/tests/reljudge_kit.h"

enum { TITLE_AT = 4, TEXT_AT = 8, PIECE_BYTES = 8, AMOUNT_AT = 6 };

static reljudge_kit_letter letter_of(uint16_t title_bytes, const char *text) {
    reljudge_kit_letter letter = {.customer = 5, .title_bytes = title_bytes};
    size_t length = strlen(text);
    letter.body_bytes = (uint16_t)(length - title_bytes);
    memcpy(letter.text, text, length);
    return letter;
}

static reljudge_answer letters(const reljudge_row *row, const reljudge_kit_letter *before, const reljudge_kit_letter *after) {
    return reljudge_kit_judge(row, reljudge_kit_of_letter(before), reljudge_kit_of_letter(after));
}

static reljudge_row any_text(void) {
    reljudge_row row = reljudge_kit_change(KIT_LETTER, KIT_LETTER_TEXT);
    row.range = RELJUDGE_ANY;
    return row;
}

static void t_a_text_counts_to_its_last_byte(ctest_t *test) {
    reljudge_kit_letter before = letter_of(2, "Hithere");
    reljudge_kit_letter after = letter_of(2, "Hitherf");
    reljudge_difference first = {'e', 'f', RELJUDGE_VALUE, KIT_LETTER_TEXT, TEXT_AT + 6, KIT_LETTER};
    reljudge_answer answer = letters(NULL, &before, &after);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
    answer = letters(NULL, &before, &before);
    reljudge_kit_same(test, &answer);
    before = letter_of(0, "");
    answer = letters(NULL, &before, &before);
    reljudge_kit_same(test, &answer);
}

static void t_a_declared_text_may_change_with_its_lengths(ctest_t *test) {
    reljudge_row row = any_text();
    reljudge_kit_letter before = letter_of(2, "Hithere");
    reljudge_kit_letter after = letter_of(5, "Hello");
    reljudge_difference first = {2, 5, RELJUDGE_VALUE, KIT_LETTER_TITLE, TITLE_AT, KIT_LETTER};
    reljudge_answer answer = letters(&row, &before, &after);
    reljudge_kit_is(test, &answer, RELJUDGE_WANTED, &first);
    CHECK_EQ_U64(test, answer.shown, 1);
    answer = letters(NULL, &before, &after);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
    after.customer++;
    CHECK_EQ_U64(test, letters(&row, &before, &after).verdict, RELJUDGE_WRONG);
}

static void t_a_border_between_two_parts_counts(ctest_t *test) {
    reljudge_kit_letter before = letter_of(2, "Hithere");
    reljudge_kit_letter after = letter_of(3, "Hithere");
    CHECK_EQ_U64(test, letters(NULL, &before, &after).verdict, RELJUDGE_WRONG);
}

static void t_a_declared_text_is_never_due(ctest_t *test) {
    reljudge_row row = any_text();
    reljudge_kit_letter before = letter_of(2, "Hithere");
    reljudge_answer answer = letters(&row, &before, &before);
    reljudge_kit_same(test, &answer);
    CHECK_EQ_U64(test, answer.due, 0);
}

static void t_a_longer_text_with_the_same_parts_is_a_length(ctest_t *test) {
    reljudge_row row = any_text();
    reljudge_kit_letter letter = letter_of(2, "Hithere");
    reljudge_record before = reljudge_kit_of_letter(&letter);
    reljudge_record after = before;
    reljudge_difference first = {6, 7, RELJUDGE_LENGTH, KIT_LETTER_TEXT, TEXT_AT, KIT_LETTER};
    reljudge_answer answer;
    before.length--;
    answer = reljudge_kit_judge(NULL, before, after);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
    answer = reljudge_kit_judge(&row, before, after);
    reljudge_kit_is(test, &answer, RELJUDGE_WANTED, &first);
}

static reljudge_kit_pieces three_pieces(void) {
    return (reljudge_kit_pieces){.count = 3, .pieces = {{1, 1, 0, 100}, {2, 2, 0, 200}, {3, 1, 0, -300}}};
}

static reljudge_answer lists(const reljudge_row *row, const reljudge_kit_pieces *before, const reljudge_kit_pieces *after) {
    return reljudge_kit_judge(row, reljudge_kit_of_pieces(before), reljudge_kit_of_pieces(after));
}

static reljudge_row amounts_of_sort_2(void) {
    reljudge_row row = reljudge_kit_change(KIT_PIECES, KIT_PIECE_AMOUNT);
    row.range = RELJUDGE_SHARE;
    row.low = row.high = 1000;
    row.base.field = KIT_PIECE_AMOUNT;
    row.where[0] = (reljudge_condition){.place = {.field = KIT_PIECE_SORT}, .equals = 2};
    row.where[1] = (reljudge_condition){.place = {.field = KIT_PIECES_COUNT}, .equals = 3};
    row.conditions = 2;
    return row;
}

static void t_a_list_is_compared_record_by_record(ctest_t *test) {
    reljudge_row row = amounts_of_sort_2();
    reljudge_kit_pieces before = three_pieces();
    reljudge_kit_pieces after = before;
    reljudge_difference first = {200, 220, RELJUDGE_VALUE, KIT_PIECE_AMOUNT, TEXT_AT + PIECE_BYTES + AMOUNT_AT, KIT_PIECES};
    reljudge_answer answer;
    after.pieces[1].amount = 220;
    answer = lists(&row, &before, &after);
    reljudge_kit_is(test, &answer, RELJUDGE_WANTED, &first);
    CHECK_EQ_U64(test, answer.due, 1);
    answer = lists(NULL, &before, &after);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
    after.pieces[2].amount = -299;
    first = (reljudge_difference){(uint64_t)-300, (uint64_t)-299, RELJUDGE_VALUE, KIT_PIECE_AMOUNT,
                                  TEXT_AT + 2 * PIECE_BYTES + AMOUNT_AT, KIT_PIECES};
    answer = lists(&row, &before, &after);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
    CHECK_EQ_U64(test, lists(NULL, &before, &after).first.before, 200);
}

static void t_a_longer_list_is_wrong_also_with_a_declared_count(ctest_t *test) {
    reljudge_row row = reljudge_kit_change(KIT_PIECES, KIT_PIECES_COUNT);
    reljudge_kit_pieces before = three_pieces();
    reljudge_kit_pieces after = before;
    reljudge_difference first = {3, 4, RELJUDGE_VALUE, KIT_PIECES_COUNT, 0, KIT_PIECES};
    reljudge_answer answer;
    after.count = 4;
    answer = lists(NULL, &before, &after);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
    row.low = row.high = 1;
    first = (reljudge_difference){3 * PIECE_BYTES, 4 * PIECE_BYTES, RELJUDGE_LENGTH, KIT_PIECE_NUMBER, TEXT_AT, KIT_PIECES};
    answer = lists(&row, &before, &after);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
}

static void t_a_field_of_the_fixed_part_has_no_condition_on_a_list(ctest_t *test) {
    reljudge_row row = reljudge_kit_change(KIT_PIECES, KIT_PIECES_COUNT);
    reljudge_kit_pieces before = three_pieces();
    reljudge_kit_pieces after = before;
    reljudge_record new_record;
    after.count = 2;
    row.low = row.high = -1;
    new_record = reljudge_kit_of_pieces(&before);
    new_record.bytes = (const unsigned char *)&after;
    CHECK_EQ_U64(test, reljudge_kit_judge(&row, reljudge_kit_of_pieces(&before), new_record).verdict, RELJUDGE_WANTED);
    row.where[0] = (reljudge_condition){.place = {.field = KIT_PIECE_NUMBER}, .equals = 3};
    row.conditions = 1;
    CHECK_EQ_U64(test, reljudge_kit_judge(&row, reljudge_kit_of_pieces(&before), new_record).verdict, RELJUDGE_WRONG);
}

CTEST_SUITE("reljudge_tail",
            {"a_text_counts_to_its_last_byte", t_a_text_counts_to_its_last_byte},
            {"a_declared_text_may_change_with_its_lengths", t_a_declared_text_may_change_with_its_lengths},
            {"a_border_between_two_parts_counts", t_a_border_between_two_parts_counts},
            {"a_declared_text_is_never_due", t_a_declared_text_is_never_due},
            {"a_longer_text_with_the_same_parts_is_a_length", t_a_longer_text_with_the_same_parts_is_a_length},
            {"a_list_is_compared_record_by_record", t_a_list_is_compared_record_by_record},
            {"a_longer_list_is_wrong_also_with_a_declared_count", t_a_longer_list_is_wrong_also_with_a_declared_count},
            {"a_field_of_the_fixed_part_has_no_condition_on_a_list", t_a_field_of_the_fixed_part_has_no_condition_on_a_list})

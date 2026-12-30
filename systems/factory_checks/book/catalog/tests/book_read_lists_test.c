#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_checks/book/catalog/book_read.h"
#include "systems/factory_checks/book/catalog/tests/book_kit.h"

enum { REASONS = 13, SORTS = 5 };

static void expect_all(ctest_t *test, const book_kit_change *changes, size_t count, bool want) {
    static book_kit_record record;
    for (size_t index = 0; index < count; index++) {
        CHECK(test, book_kit_read(core_str_from_cstr(book_kit_good[changes[index].line]), &record));
        CHECK(test, book_kit_is_sound(&record) && catalog_book_kit_apply(&record, &changes[index]));
        CHECK_EQ_STR(test, book_kit_is_sound(&record) == want ? "" : changes[index].head, "");
    }
}

static void t_a_commit_goes_with_checks_and_the_stage(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_LIST_CHECKS, "commit=0", NULL}, {BOOK_KIT_LIST_CHECKS, "commit_form=0", NULL},
        {BOOK_KIT_LIST_CHECKS, "commit=0 commit_form=0", NULL}, {BOOK_KIT_LIST_CHECKS, "commit=d:M1", NULL},
        {BOOK_KIT_LIST_STAGE, "commit=0 commit_form=0", NULL}, {BOOK_KIT_LIST_FIGURES, "commit=g:M1 commit_form=1", NULL},
        {BOOK_KIT_LIST_SLIPS, "commit=g:M1", NULL}, {BOOK_KIT_LIST_WISH, "commit=g:M1 commit_form=1", NULL}, {BOOK_KIT_LIST_CHECKS, "list=0", NULL},
    };
    static const book_kit_change taken[] = {
        {BOOK_KIT_LIST_CHECKS, "commit=d:M1 commit_form=2", NULL}, {BOOK_KIT_LIST_STAGE, "commit=g:M1 commit_form=1", NULL},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_list_is_of_one_of_five_sorts(ctest_t *test) {
    static const book_kit_change refused[] = {{BOOK_KIT_LIST_SLIPS, "what=0", NULL}, {BOOK_KIT_LIST_SLIPS, "what=6", NULL}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
}

static void t_series_and_days_go_with_figures(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_LIST_FIGURES, "series=0", NULL}, {BOOK_KIT_LIST_FIGURES, "first_day=0", NULL}, {BOOK_KIT_LIST_FIGURES, "last_day=0", NULL},
        {BOOK_KIT_LIST_FIGURES, "last_day=20810", NULL}, {BOOK_KIT_LIST_CHECKS, "series=1", NULL}, {BOOK_KIT_LIST_SLIPS, "last_day=5", NULL},
        {BOOK_KIT_LIST_STAGE, "first_day=5 last_day=5", NULL},
    };
    static const book_kit_change taken[] = {{BOOK_KIT_LIST_FIGURES, "last_day=20811", NULL}, {BOOK_KIT_LIST_FIGURES, "bytes=0 lines=0", NULL}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_only_a_wish_has_a_person(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_LIST_CHECKS, "person=3", NULL}, {BOOK_KIT_LIST_FIGURES, "run=7", NULL}, {BOOK_KIT_LIST_SLIPS, "person=3", NULL},
        {BOOK_KIT_LIST_STAGE, "run=7", NULL},
    };
    static const book_kit_change taken[] = {{BOOK_KIT_LIST_WISH, "person=0 run=0", NULL}, {BOOK_KIT_LIST_WISH, "run=0", NULL}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_an_empty_text_has_no_lines(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_LIST_CHECKS, "lines=0", NULL}, {BOOK_KIT_LIST_CHECKS, "bytes=0", NULL}, {BOOK_KIT_LIST_CHECKS, "bytes=5", NULL},
    };
    static const book_kit_change taken[] = {{BOOK_KIT_LIST_CHECKS, "bytes=0 lines=0", NULL}, {BOOK_KIT_LIST_CHECKS, "bytes=6", NULL}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_the_parts_of_a_list_have_no_gap(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_PART, "list=0", NULL}, {BOOK_KIT_PART, "first=64", NULL}, {BOOK_KIT_PART, "first=66", NULL}, {BOOK_KIT_PART, "lines=63", NULL},
        {BOOK_KIT_PART, "lines=65", NULL}, {BOOK_KIT_PART, "part=4 first=193", NULL}, {BOOK_KIT_PART, "part=3 lines=0 first=129", NULL},
        {BOOK_KIT_PART, "part=0", NULL},
        {BOOK_KIT_PART, "part=0 first=4294967233", NULL}, {BOOK_KIT_PART, "what=2", NULL}, {BOOK_KIT_PART_FIGURES, "lines=699", NULL},
        {BOOK_KIT_PART_FIGURES, "what=3", NULL}, {BOOK_KIT_PART, "what=0", NULL}, {BOOK_KIT_PART, "what=6", NULL},
        {BOOK_KIT_PART, "part=3 first=129 lines=65", NULL},
    };
    static const book_kit_change taken[] = {
        {BOOK_KIT_PART, "part=3 first=129 lines=1", NULL}, {BOOK_KIT_PART, "part=3 first=129", NULL}, {BOOK_KIT_PART_FIGURES, "part=1 first=1", NULL},
        {BOOK_KIT_PART_FIGURES, "part=3 first=1401 lines=700", NULL}, {BOOK_KIT_PART, "what=5 part=1 parts=1 first=1 lines=1", NULL},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
    CHECK_EQ_U64(test, book_part_lines(BOOK_LIST_FIGURES), 700);
    CHECK_EQ_U64(test, book_part_lines(BOOK_LIST_CHECKS), 64);
    CHECK_EQ_U64(test, book_part_lines(BOOK_LIST_SLIPS), 64);
}

static void t_a_list_that_was_taken_counts_its_lines(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_ANSWER_CHECKS, "list=0", NULL}, {BOOK_KIT_ANSWER_CHECKS, "taken=41", NULL}, {BOOK_KIT_ANSWER_CHECKS, "left_out=1", NULL},
        {BOOK_KIT_ANSWER_CHECKS, "bad_line=1", NULL}, {BOOK_KIT_ANSWER_CHECKS, "reason=1", NULL}, {BOOK_KIT_ANSWER_CHECKS, "result=0", NULL},
        {BOOK_KIT_ANSWER_CHECKS, "result=4", NULL}, {BOOK_KIT_ANSWER_FIGURES, "taken=1", NULL}, {BOOK_KIT_ANSWER_FIGURES, "left_out=2", NULL},
        {BOOK_KIT_ANSWER_FIGURES, "gone=1", NULL}, {BOOK_KIT_ANSWER_FIGURES, "what=3 taken=1", NULL},
        {BOOK_KIT_ANSWER_FIGURES, "what=4 left_out=0", NULL}, {BOOK_KIT_ANSWER_CHECKS, "what=5", NULL},
        {BOOK_KIT_ANSWER_FIGURES, "taken=4294967295 left_out=4", NULL},
    };
    static const book_kit_change taken[] = {
        {BOOK_KIT_ANSWER_CHECKS, "taken=40", NULL}, {BOOK_KIT_ANSWER_CHECKS, "taken=0 gone=2048", NULL}, {BOOK_KIT_ANSWER_FIGURES, "what=3", NULL},
        {BOOK_KIT_ANSWER_FIGURES, "what=4", NULL}, {BOOK_KIT_ANSWER_FIGURES, "lines=0 taken=0 left_out=0", NULL},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_slips_and_wishes_are_never_the_same_as_before(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_ANSWER_SAME, "what=3", NULL}, {BOOK_KIT_ANSWER_SAME, "what=4", NULL}, {BOOK_KIT_ANSWER_SAME, "taken=1", NULL},
        {BOOK_KIT_ANSWER_SAME, "left_out=1", NULL}, {BOOK_KIT_ANSWER_SAME, "gone=1", NULL}, {BOOK_KIT_ANSWER_SAME, "reason=6", NULL},
        {BOOK_KIT_ANSWER_SAME, "bad_line=1", NULL},
    };
    static const book_kit_change taken[] = {
        {BOOK_KIT_ANSWER_SAME, "what=2", NULL}, {BOOK_KIT_ANSWER_SAME, "what=5", NULL}, {BOOK_KIT_ANSWER_SAME, "what=2 lines=0", NULL},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_refusal_took_nothing_but_when_the_text_was_gone(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_ANSWER_REFUSED, "taken=1", NULL}, {BOOK_KIT_ANSWER_REFUSED, "gone=1", NULL}, {BOOK_KIT_ANSWER_REFUSED, "left_out=1", NULL},
        {BOOK_KIT_ANSWER_REFUSED, "bad_line=71", NULL}, {BOOK_KIT_ANSWER_REFUSED, "reason=8 bad_line=0 taken=64 left_out=1", NULL},
        {BOOK_KIT_ANSWER_REFUSED, "reason=8 bad_line=0 taken=71", NULL}, {BOOK_KIT_ANSWER_REFUSED, "reason=8 bad_line=0 what=3 gone=1", NULL},
        {BOOK_KIT_ANSWER_REFUSED, "reason=7 bad_line=0 taken=64", NULL},
    };
    static const book_kit_change taken[] = {
        {BOOK_KIT_ANSWER_REFUSED, "bad_line=70", NULL}, {BOOK_KIT_ANSWER_REFUSED, "reason=8 bad_line=0 taken=64 gone=3", NULL},
        {BOOK_KIT_ANSWER_REFUSED, "reason=5 bad_line=0 lines=0", NULL},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_reason_fits_the_list_and_names_its_line(ctest_t *test) {
    static const uint8_t want[REASONS + 2][SORTS + 2] = {
        [1] = {0, 1, 1, 1, 1, 1, 0},  [2] = {0, 1, 0, 0, 0, 0, 0},  [3] = {0, 0, 1, 0, 0, 0, 0},  [4] = {0, 1, 1, 1, 1, 1, 0}, [5] = {0, 1, 0, 0, 0, 0, 0},
        [6] = {0, 1, 1, 0, 0, 1, 0},  [7] = {0, 1, 1, 1, 1, 1, 0},  [8] = {0, 1, 1, 1, 1, 1, 0},  [9] = {0, 1, 1, 1, 1, 1, 0}, [10] = {0, 1, 0, 0, 0, 0, 0},
        [11] = {0, 0, 0, 0, 0, 1, 0}, [12] = {0, 0, 1, 0, 0, 0, 0}, [13] = {0, 1, 1, 1, 1, 1, 0},
    };
    for (uint8_t reason = 0; reason < REASONS + 2; reason++) {
        for (uint8_t what = 0; what < SORTS + 2; what++) {
            bool names_line = (reason >= 1 && reason <= 4) || reason == 10;
            book_list_answered answered = {.list = {1}, .handed = 1, .lines = 1, .what = what, .result = BOOK_LIST_REFUSED, .reason = reason};
            answered.bad_line = names_line ? 1 : 0;
            CHECK_EQ_I64(test, book_list_answered_sound(&answered), want[reason][what] != 0);
            answered.bad_line = names_line ? 0 : 1;
            CHECK(test, !book_list_answered_sound(&answered));
        }
    }
}

CTEST_SUITE("book_read_lists",
            {"a_commit_goes_with_checks_and_the_stage", t_a_commit_goes_with_checks_and_the_stage},
            {"a_list_is_of_one_of_five_sorts", t_a_list_is_of_one_of_five_sorts},
            {"series_and_days_go_with_figures", t_series_and_days_go_with_figures},
            {"only_a_wish_has_a_person", t_only_a_wish_has_a_person},
            {"an_empty_text_has_no_lines", t_an_empty_text_has_no_lines},
            {"the_parts_of_a_list_have_no_gap", t_the_parts_of_a_list_have_no_gap},
            {"a_list_that_was_taken_counts_its_lines", t_a_list_that_was_taken_counts_its_lines},
            {"slips_and_wishes_are_never_the_same_as_before", t_slips_and_wishes_are_never_the_same_as_before},
            {"a_refusal_took_nothing_but_when_the_text_was_gone", t_a_refusal_took_nothing_but_when_the_text_was_gone},
            {"a_reason_fits_the_list_and_names_its_line", t_a_reason_fits_the_list_and_names_its_line})

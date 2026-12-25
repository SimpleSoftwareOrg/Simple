#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/form/form_read.h"

enum { ROOM_BYTES = 256 };

typedef struct words_case {
    const char *typed;
    uint32_t limit;
    bool lines_kept;
    form_rc outcome;
    const char *clean;
    const char *said;
} words_case;

static const char cannot[] = "The text holds signs that cannot be saved.";

static const words_case words[] = {
    {"Anna", 52, false, FORM_READ, "Anna", ""},
    {"\xd0\x90\xd0\xbd\xd0\xbd\xd0\xb0", 52, false, FORM_READ, "\xd0\x90\xd0\xbd\xd0\xbd\xd0\xb0", ""},
    {"  Anna  Bell \xc2\xa0", 52, false, FORM_READ, "Anna  Bell", ""},
    {"one\ntwo\r\nthree\rfour", 52, false, FORM_READ, "one two three four", ""},
    {"one\ntwo\r\nthree\rfour", 52, true, FORM_READ, "one\ntwo\nthree\nfour", ""},
    {"a\tb", 52, false, FORM_READ, "a b", ""},
    {"a\x01" "b\x7f" "c", 52, false, FORM_READ, "a b c", ""},
    {"one\vtwo\f\x01three", 52, false, FORM_READ, "one two three", ""},
    {"one \vtwo\v three\v\nfour", 52, false, FORM_READ, "one two three four", ""},
    {"a\xc2\x80" "b", 52, false, FORM_READ, "a b", ""},
    {"pay\xe2\x80\xae" "05", 52, false, FORM_READ, "pay05", ""},
    {"a\xe2\x80\x8b" "b\xc2\xad" "c\xef\xbb\xbf", 52, false, FORM_READ, "abc", ""},
    {"a\xe2\x80\xa8" "b", 52, false, FORM_READ, "a b", ""},
    {"ok \xe2\x9d\xa4\xef\xb8\x8f", 52, false, FORM_READ, "ok \xe2\x9d\xa4\xef\xb8\x8f", ""},
    {"<b>a</b> & \"c\"", 52, false, FORM_READ, "<b>a</b> & \"c\"", ""},
    {"1234", 4, false, FORM_READ, "1234", ""},
    {"12345", 4, false, FORM_FAULT, "", "Too long: take out about 1 letter."},
    {"1234567890", 4, false, FORM_FAULT, "", "Too long: take out about 6 letters."},
    {"\xd0\x90\xd0\x91\xd0\x92", 4, false, FORM_FAULT, "", "Too long: take out about 1 letter."},
    {"\xd0\x90\xd0\x91\xd0\x92\xd0\x93\xd0\x94", 5, false, FORM_FAULT, "", "Too long: take out about 3 letters."},
    {"", 52, false, FORM_EMPTY, "", ""},
    {" \n\t\xe2\x80\x8b ", 52, false, FORM_EMPTY, "", ""},
    {"\xff", 52, false, FORM_FAULT, "", cannot},
    {"a\x80", 52, false, FORM_FAULT, "", cannot},
    {"\xc3", 52, false, FORM_FAULT, "", cannot},
    {"\xc0\xaf", 52, false, FORM_FAULT, "", cannot},
    {"\xed\xa0\x80", 52, false, FORM_FAULT, "", cannot},
    {"\xf4\x90\x80\x80", 52, false, FORM_FAULT, "", cannot},
};

static const char *const sent[] = {"cash", "card", "other"};

static const char *const choice_wrong[] = {
    "Cash",    "CASH",     " cash",   "cash ",  "cash\n",   "cas",      "cashh",  ("\xd1\x81" "ash"), "c\xd0\xb0sh",
    "cash\xe2\x80\x8b",    "card,cash", "0",    "1",        "true",     "null",   "\"cash\"",       "cash|card",
    "\xff",    "\xd0\xba\xd0\xb0\xd1\x80\xd1\x82\xd0\xb0", "other\xc2\xa0",
};

static const char *const yes_wrong[] = {
    "",   "True", "TRUE", "yes",  "no",   "1",     "0",     " true", "true ", "false\n", "t",      "f",
    "on", "off",  "null", "\xd0\xb4\xd0\xb0", "tru\xd0\xb5", "true\xe2\x80\x8b", "truetrue", "\xff",
};

static core_str_t typed_of(const char *text) {
    return core_str_from_cstr(text);
}

static void words_one(ctest_t *test, const words_case *item) {
    static char room[ROOM_BYTES];
    core_buf_t clean;
    form_words_rule rule = {item->limit, item->lines_kept, false, {0}};
    form_sentence said;
    CHECK(test, core_buf_init(&clean, room, sizeof room));
    CHECK_EQ_I64(test, form_read_words(typed_of(item->typed), &rule, &clean, &said), item->outcome);
    CHECK_EQ_STR(test, said.text, item->said);
    if (item->outcome == FORM_FAULT) CHECK_EQ_U64(test, core_buf_len(&clean), 0);
    if (item->outcome == FORM_READ) CHECK_EQ_STR(test, core_buf_cstr(&clean), item->clean);
}

static void t_words_are_cleaned_or_refused_row_by_row(ctest_t *test) {
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) words_one(test, &words[index]);
}

static void t_required_words_that_clean_to_nothing_are_missing(ctest_t *test) {
    char room[ROOM_BYTES];
    core_buf_t clean;
    form_words_rule rule = {52, false, true, {0}};
    form_sentence said;
    CHECK(test, core_buf_init(&clean, room, sizeof room));
    CHECK_EQ_I64(test, form_read_words(typed_of(" \xe2\x80\x8b "), &rule, &clean, &said), FORM_FAULT);
    CHECK_EQ_STR(test, said.text, "Please fill this in.");
}

static const char *const blanks[] = {
    "\xe2\x80\x83", "\xe2\x80\x82", "\xe2\x80\x8a", "\xe2\x81\x9f", "\xe2\xa0\x80", " \xe2\xa0\x80\xe2\x80\x8b\xe2\x80\x83 ",
};

static void t_required_words_of_blank_signs_only_are_missing(ctest_t *test) {
    static char room[ROOM_BYTES];
    form_words_rule rule = {52, false, true, {0}};
    for (size_t index = 0; index < sizeof blanks / sizeof blanks[0]; index++) {
        core_buf_t clean;
        form_sentence said;
        CHECK(test, core_buf_init(&clean, room, sizeof room));
        CHECK_EQ_I64(test, form_read_words(typed_of(blanks[index]), &rule, &clean, &said), FORM_FAULT);
        CHECK_EQ_STR(test, said.text, "Please fill this in.");
    }
}

static void t_words_that_do_not_fit_the_room_are_too_long(ctest_t *test) {
    char room[4];
    core_buf_t clean;
    form_words_rule rule = {52, false, true, {0}};
    form_sentence said;
    CHECK(test, core_buf_init(&clean, room, sizeof room));
    core_buf_put_char(&clean, 'x');
    CHECK_EQ_I64(test, form_read_words(typed_of("abcdef"), &rule, &clean, &said), FORM_FAULT);
    CHECK_EQ_STR(test, core_buf_cstr(&clean), "x");
}

static void t_choice_takes_exactly_a_sent_value(ctest_t *test) {
    form_choice_rule rule = {sent, 3, false, {0}};
    form_sentence said;
    uint8_t picked = 9;
    CHECK_EQ_I64(test, form_read_choice(typed_of("other"), &rule, &picked, &said), FORM_READ);
    CHECK_EQ_U64(test, picked, 2);
    for (size_t index = 0; index < sizeof choice_wrong / sizeof choice_wrong[0]; index++) {
        CHECK_EQ_I64(test, form_read_choice(typed_of(choice_wrong[index]), &rule, &picked, &said), FORM_FAULT);
        CHECK_EQ_STR(test, said.text, "Please choose again.");
    }
    CHECK_EQ_U64(test, picked, 2);
    CHECK_EQ_I64(test, form_read_choice(typed_of(""), &rule, &picked, &said), FORM_EMPTY);
    rule.required = true;
    CHECK_EQ_I64(test, form_read_choice(typed_of(""), &rule, &picked, &said), FORM_FAULT);
    CHECK_EQ_STR(test, said.text, "Please fill this in.");
}

static void t_choices_make_a_mask_and_refuse_a_stranger(ctest_t *test) {
    form_choice_rule rule = {sent, 3, false, {0}};
    core_str_t two[2] = {typed_of("other"), typed_of("cash")};
    form_picked picked = {two, 2, {0}};
    form_sentence said;
    uint32_t mask = 0;
    CHECK_EQ_I64(test, form_read_choices(&picked, &rule, &mask, &said), FORM_READ);
    CHECK_EQ_U64(test, mask, 5);
    two[1] = typed_of("cheque");
    CHECK_EQ_I64(test, form_read_choices(&picked, &rule, &mask, &said), FORM_FAULT);
    CHECK_EQ_STR(test, said.text, "Please choose again.");
    CHECK_EQ_U64(test, mask, 5);
    picked.count = 0;
    CHECK_EQ_I64(test, form_read_choices(&picked, &rule, &mask, &said), FORM_EMPTY);
}

static void t_choices_stop_at_sixteen(ctest_t *test) {
    form_choice_rule rule = {sent, 3, false, {0}};
    static core_str_t many[FORM_CHOICES_MOST + 1];
    form_picked picked = {many, FORM_CHOICES_MOST, {0}};
    form_sentence said;
    uint32_t mask = 0;
    for (size_t index = 0; index <= FORM_CHOICES_MOST; index++) many[index] = typed_of("card");
    CHECK_EQ_I64(test, form_read_choices(&picked, &rule, &mask, &said), FORM_READ);
    CHECK_EQ_U64(test, mask, 2);
    picked.count = 17;
    CHECK_EQ_I64(test, form_read_choices(&picked, &rule, &mask, &said), FORM_FAULT);
}

static void t_yes_is_true_or_false_and_nothing_else(ctest_t *test) {
    form_sentence said;
    bool yes = false;
    CHECK_EQ_I64(test, form_read_yes(typed_of("true"), &yes, &said), FORM_READ);
    CHECK(test, yes);
    CHECK_EQ_I64(test, form_read_yes(typed_of("false"), &yes, &said), FORM_READ);
    CHECK(test, !yes);
    for (size_t index = 0; index < sizeof yes_wrong / sizeof yes_wrong[0]; index++) {
        CHECK_EQ_I64(test, form_read_yes(typed_of(yes_wrong[index]), &yes, &said), FORM_FAULT);
        CHECK_EQ_STR(test, said.text, "Please choose again.");
    }
}

CTEST_SUITE("form_words", {"required_words_of_blank_signs_only_are_missing", t_required_words_of_blank_signs_only_are_missing},
            {"words_are_cleaned_or_refused_row_by_row", t_words_are_cleaned_or_refused_row_by_row},
            {"required_words_that_clean_to_nothing_are_missing", t_required_words_that_clean_to_nothing_are_missing},
            {"words_that_do_not_fit_the_room_are_too_long", t_words_that_do_not_fit_the_room_are_too_long},
            {"choice_takes_exactly_a_sent_value", t_choice_takes_exactly_a_sent_value},
            {"choices_make_a_mask_and_refuse_a_stranger", t_choices_make_a_mask_and_refuse_a_stranger},
            {"choices_stop_at_sixteen", t_choices_stop_at_sixteen},
            {"yes_is_true_or_false_and_nothing_else", t_yes_is_true_or_false_and_nothing_else})

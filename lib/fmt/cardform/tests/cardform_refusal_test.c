#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cardform/tests/cardform_kit.h"

static const cardform nothing;
static cardform answer;
static cardform_refusal why;
static cardform_kit_text made;

static void refuses(ctest_t *test, core_str_t text, cardform_refusal wanted) {
    memset(&answer, 1, sizeof answer);
    CHECK(test, !cardform_read(text, &answer, &why));
    CHECK_EQ_U64(test, why.reason, wanted.reason);
    CHECK_EQ_U64(test, why.line, wanted.line);
    CHECK_EQ_U64(test, why.column, wanted.column);
    CHECK(test, why.expected != NULL && why.expected[0] != '\0');
    if (wanted.expected != NULL) CHECK_EQ_STR(test, why.expected, wanted.expected);
    CHECK(test, memcmp(&answer, &nothing, sizeof answer) == 0);
}

static void refuses_text(ctest_t *test, const char *text, cardform_refusal wanted) {
    refuses(test, core_str_from_cstr(text), wanted);
}

static void refuses_change(ctest_t *test, const char *old, const char *new, cardform_refusal wanted) {
    refuses(test, cardform_kit_changed(&made, old, new), wanted);
}

static void reads_change(ctest_t *test, const char *old, const char *new) {
    CHECK(test, cardform_read(cardform_kit_changed(&made, old, new), &answer, &why));
    CHECK_EQ_U64(test, why.reason, CARDFORM_OK);
}

static void t_what_is_no_argument(ctest_t *test) {
    refuses(test, (core_str_t){NULL, 3}, (cardform_refusal){CARDFORM_BAD_ARGUMENT, 0, 0, NULL});
    CHECK(test, !cardform_read(cardform_kit_example(), NULL, &why));
    CHECK(test, why.reason == CARDFORM_BAD_ARGUMENT && why.line == 0 && why.column == 0 && why.expected[0] != '\0');
    CHECK(test, !cardform_read(cardform_kit_example(), &answer, NULL));
}

static void t_the_words_come_first(ctest_t *test) {
    static const cardform_refusal no_words = {CARDFORM_NO_WORDS, 2, 1, NULL};
    refuses_text(test, "answer 1\n", no_words);
    refuses_text(test, "answer 1\n\nHello.\n", no_words);
    refuses_text(test, "answer 1\nHello.\n\n", no_words);
    refuses_text(test, "answer 1\n Hello.\n", no_words);
    refuses_text(test, "answer 1\nHello. \n", no_words);
    refuses_text(test, "answer 1\ncard request\nline a\nask 1\n", no_words);
    refuses_text(test, "answer 2\nHello.\n", (cardform_refusal){CARDFORM_BAD_VERSION, 1, 1, "answer 1"});
    refuses_text(test, "answer 1", (cardform_refusal){CARDFORM_CUT, 1, 9, NULL});
    refuses_text(test, "answer 1\nHello.", (cardform_refusal){CARDFORM_CUT, 2, 7, NULL});
    refuses_text(test, "", (cardform_refusal){CARDFORM_BAD_SIZE, 0, 0, NULL});
    refuses_text(test, "answer 1\nHello.\ncard\n", (cardform_refusal){CARDFORM_UNKNOWN_KIND, 3, 5, NULL});
    refuses_text(test, "answer 1\nHello.\ncard \n", (cardform_refusal){CARDFORM_UNKNOWN_KIND, 3, 6, NULL});
    CHECK(test, cardform_read(core_str_from_cstr("answer 1\nHello.\ncards are many\n"), &answer, &why));
    CHECK(test, answer.count == 0 && core_str_eq(answer.words, core_str_from_cstr("Hello.\ncards are many")));
}

static void t_hidden_signs_are_refused_with_their_place(ctest_t *test) {
    refuses_text(test, "answer 1\nHel\tlo.\n", (cardform_refusal){CARDFORM_BAD_BYTE, 2, 4, NULL});
    refuses_text(test, "answer 1\nHello.\r\n", (cardform_refusal){CARDFORM_BAD_BYTE, 2, 7, NULL});
    refuses_text(test, "answer 1\nHe\x7Fllo.\n", (cardform_refusal){CARDFORM_BAD_BYTE, 2, 3, NULL});
    refuses_text(test, "answer 1\nHe\xE2\x80\x8Bllo.\n", (cardform_refusal){CARDFORM_BAD_BYTE, 2, 3, NULL});
    refuses_text(test, "answer 1\nHe\xFFllo.\n", (cardform_refusal){CARDFORM_BAD_BYTE, 2, 3, NULL});
    refuses_change(test, "name Guests", "name Guests\a", (cardform_refusal){CARDFORM_BAD_BYTE, 10, 12, NULL});
    reads_change(test, "name Guests", "name G\xC3\xA9sts \xE2\x98\x80\xEF\xB8\x8F");
}

static void t_a_missing_field_names_what_is_missing(ctest_t *test) {
    refuses_change(test, "source 90\n", "", (cardform_refusal){CARDFORM_MISSING, 17, 1, "one source"});
    refuses_change(test, "unit guests\n", "", (cardform_refusal){CARDFORM_MISSING, 17, 1, "one unit"});
    refuses_change(test, "title Open pieces of work\n", "", (cardform_refusal){CARDFORM_MISSING, 21, 1, "one title"});
    refuses_change(test, "paper 91\n", "", (cardform_refusal){CARDFORM_MISSING, 29, 1, "one paper or change"});
    refuses_change(test, "answer No\n", "", (cardform_refusal){CARDFORM_MISSING, 36, 1, "one ask, or 2 to 4 times answer"});
}

static void t_what_is_expected_is_said(ctest_t *test) {
    refuses_change(test, "ask 812", "ask x", (cardform_refusal){CARDFORM_BAD_NUMBER, 8, 5, "ask NUMBER"});
    refuses_change(test, "ask 812", "press 812", (cardform_refusal){CARDFORM_UNKNOWN_WORD, 8, 1, "line, ask"});
    refuses_change(test, "line quote 4711", "line quote it", (cardform_refusal){CARDFORM_BAD_QUOTE, 7, 6, "line WORDS or line quote NUMBER"});
    refuses_change(test, "card list", "card table",
                   (cardform_refusal){CARDFORM_UNKNOWN_KIND, 18, 6, "request, figure, list, difference, mockup or question"});
}

static void t_values(ctest_t *test) {
    static const char *const good[] = {"value 0", "value -0.5", "value 999999999999999", "value 1.123456"};
    static const char *const bad[] = {"value 1000000000000000", "value 1.1234567", "value 007", "value 1.", "value .5",
                                      "value +1",               "value 1,5",       "value -",   "value ",   "value 1e3"};
    for (size_t place = 0; place < sizeof good / sizeof good[0]; place++) reads_change(test, "value 212", good[place]);
    for (size_t place = 0; place < sizeof bad / sizeof bad[0]; place++) {
        refuses_change(test, "value 212", bad[place], (cardform_refusal){CARDFORM_BAD_VALUE, 11, 7, NULL});
    }
}

static void t_times(ctest_t *test) {
    static const char *const good[] = {"2026-02-31T23:59Z", "2026-12-01T00:00Z", "2026-01-31T00:00Z"};
    static const char *const bad[] = {"2026-13-23T23:00Z", "2026-00-23T23:00Z", "2026-12-00T23:00Z", "2026-12-32T23:00Z", "2026-12-23T24:00Z",
                                      "2026-12-23T00:60Z", "2026-12-23 23:00Z", "2026-12-23T23:00",  "26-12-01T00:00Z",   "2026-12-23T2a:00Z"};
    for (size_t place = 0; place < sizeof good / sizeof good[0]; place++) reads_change(test, "2026-12-23T23:00Z", good[place]);
    for (size_t place = 0; place < sizeof bad / sizeof bad[0]; place++) {
        refuses_change(test, "2026-12-23T23:00Z", bad[place], (cardform_refusal){CARDFORM_BAD_TIME, 13, 6, NULL});
    }
}

static void t_numbers(ctest_t *test) {
    reads_change(test, "variant 2", "variant 9999");
    refuses_change(test, "variant 2", "variant 10000", (cardform_refusal){CARDFORM_BAD_NUMBER, 32, 9, NULL});
    refuses_change(test, "variant 2", "variant 0", (cardform_refusal){CARDFORM_BAD_NUMBER, 32, 9, NULL});
    refuses_change(test, "variant 2", "variant 02", (cardform_refusal){CARDFORM_BAD_NUMBER, 32, 9, NULL});
    refuses_change(test, "page 1", "page 10000", (cardform_refusal){CARDFORM_BAD_NUMBER, 33, 6, NULL});
    reads_change(test, "source 90", "source 9223372036854775807");
    refuses_change(test, "source 90", "source 9223372036854775808", (cardform_refusal){CARDFORM_BAD_NUMBER, 14, 8, NULL});
    refuses_change(test, "source 90", "source", (cardform_refusal){CARDFORM_BAD_NUMBER, 14, 7, NULL});
    refuses_change(test, "row 55 The", "row The", (cardform_refusal){CARDFORM_BAD_NUMBER, 20, 5, NULL});
    refuses_change(test, "row 55 The door makes a sound", "row 55", (cardform_refusal){CARDFORM_NO_TEXT, 20, 7, NULL});
}

static void t_spaces(ctest_t *test) {
    refuses_change(test, "unit guests", "unit ", (cardform_refusal){CARDFORM_NO_TEXT, 12, 6, NULL});
    refuses_change(test, "unit guests", "unit", (cardform_refusal){CARDFORM_NO_TEXT, 12, 5, NULL});
    refuses_change(test, "unit guests", "unit  guests", (cardform_refusal){CARDFORM_BAD_SPACE, 12, 6, NULL});
    refuses_change(test, "unit guests", "unit guests ", (cardform_refusal){CARDFORM_BAD_SPACE, 12, 12, NULL});
    refuses_change(test, "plus     return false;", "plus ", (cardform_refusal){CARDFORM_BAD_SPACE, 28, 5, NULL});
    reads_change(test, "plus     return false;", "plus");
}

static void t_words_of_another_kind(ctest_t *test) {
    refuses_change(test, "page 1", "Page 1", (cardform_refusal){CARDFORM_UNKNOWN_WORD, 33, 1, NULL});
    refuses_change(test, "page 1", "ask 1", (cardform_refusal){CARDFORM_UNKNOWN_WORD, 33, 1, NULL});
    refuses_change(test, "page 1", "", (cardform_refusal){CARDFORM_UNKNOWN_WORD, 33, 1, NULL});
    refuses_change(test, "paper 91", "paper 91\nchange 3", (cardform_refusal){CARDFORM_TOO_MANY, 26, 1, NULL});
}

CTEST_SUITE("cardform_refusal",
            {"what_is_no_argument", t_what_is_no_argument},
            {"the_words_come_first", t_the_words_come_first},
            {"hidden_signs_are_refused_with_their_place", t_hidden_signs_are_refused_with_their_place},
            {"a_missing_field_names_what_is_missing", t_a_missing_field_names_what_is_missing},
            {"what_is_expected_is_said", t_what_is_expected_is_said},
            {"values", t_values},
            {"times", t_times},
            {"numbers", t_numbers},
            {"spaces", t_spaces},
            {"words_of_another_kind", t_words_of_another_kind})

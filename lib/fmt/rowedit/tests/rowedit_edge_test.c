#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/rowedit/rowedit.h"

typedef struct rowedit_case {
    const char *text;
    const char *key;
    const char *old_text;
    const char *new_text;
    const char *wanted;
} rowedit_case;

typedef struct rowedit_refusal {
    rowedit_kind kind;
    const char *key;
    const char *old_text;
    const char *new_text;
} rowedit_refusal;

static char test_room[256];
static core_buf_t test_into;

static rowedit_answer rowedit_edge_apply(const char *text, rowedit_kind kind, const rowedit_case *change, size_t room) {
    const rowedit_row row = {kind, core_str_from_cstr(change->key), core_str_from_cstr(change->old_text),
                             core_str_from_cstr(change->new_text)};
    memset(test_room, 0x5A, sizeof test_room);
    (void)core_buf_init(&test_into, test_room, room);
    core_buf_put_str(&test_into, core_str_from_cstr("="));
    return rowedit_apply(&test_into, core_str_from_cstr(text), &row);
}

static void rowedit_edge_all(ctest_t *test, rowedit_kind kind, const rowedit_case *cases, size_t count) {
    for (size_t place = 0; place < count; place++) {
        bool same = strcmp(cases[place].text, cases[place].wanted) == 0;
        rowedit_answer answer = rowedit_edge_apply(cases[place].text, kind, &cases[place], sizeof test_room);
        CHECK_EQ_I64(test, answer.code, same ? ROWEDIT_SAME : ROWEDIT_CHANGED);
        CHECK_EQ_STR(test, core_buf_cstr(&test_into) + 1, cases[place].wanted);
        answer = rowedit_edge_apply(cases[place].wanted, kind, &cases[place], sizeof test_room);
        CHECK_EQ_I64(test, answer.code, ROWEDIT_SAME);
        CHECK_EQ_STR(test, core_buf_cstr(&test_into) + 1, cases[place].wanted);
    }
}

static void rowedit_edge_refused(ctest_t *test, rowedit_kind kind, const rowedit_case *change, rowedit_answer wanted) {
    rowedit_answer answer = rowedit_edge_apply(change->text, kind, change, sizeof test_room);
    CHECK_EQ_I64(test, answer.code, wanted.code);
    CHECK_EQ_U64(test, answer.count, wanted.count);
    CHECK_EQ_STR(test, core_buf_cstr(&test_into), "=");
    CHECK(test, !core_buf_overflow(&test_into));
}

static void an_end_row_begins_on_a_line_of_its_own(ctest_t *test) {
    static const rowedit_case cases[] = {
        {"", "", "", "b", "b\n"},          {"a", "", "", "b", "a\nb\n"},     {"a\n", "", "", "b", "a\nb\n"},
        {"ab\n", "", "", "b", "ab\nb\n"},  {"bc\n", "", "", "b", "bc\nb\n"}, {"b", "", "", "b", "b"},
        {"b\na\n", "", "", "b", "b\na\n"},
    };
    rowedit_edge_all(test, ROWEDIT_END, cases, sizeof cases / sizeof cases[0]);
}

static void a_list_row_finds_the_end_of_the_list(ctest_t *test) {
    static const rowedit_case cases[] = {
        {"k = [ ]\n", "k", "", "'n'", "k = [\n    'n',\n]\n"},
        {"k=[\"a\",]", "k", "", "'n'", "k=[\"a\",\n    'n',\n]"},
        {"k = [\"a]\", \"\\\"]\" ]\n", "k", "", "'n'", "k = [\"a]\", \"\\\"]\",\n    'n',\n]\n"},
        {"k = ['a\\']\nm = ['b']\n", "k", "", "'n'", "k = ['a\\',\n    'n',\n]\nm = ['b']\n"},
        {"k = [\n\t'a' # why, ]\n  ]\n", "k", "", "'n'", "k = [\n\t'a', # why, ]\n    'n',\n  ]\n"},
        {"k = [{ a = [1, 2] }, 'b']\n", "k", "", "{ a = 3 }", "k = [{ a = [1, 2] }, 'b',\n    { a = 3 },\n]\n"},
        {"# k = ['a']\nkk = ['b']\nk = 1\nk = ['c']\n", "k", "", "'n'",
         "# k = ['a']\nkk = ['b']\nk = 1\nk = ['c',\n    'n',\n]\n"},
        {"k = ['nn']\nm = ['n']\n", "k", "", "'n'", "k = ['nn',\n    'n',\n]\nm = ['n']\n"},
    };
    rowedit_edge_all(test, ROWEDIT_LIST, cases, sizeof cases / sizeof cases[0]);
}

static void a_swap_knows_its_own_work(ctest_t *test) {
    static const rowedit_case cases[] = {
        {"a c", "", "a", "a b", "a b c"}, {"c a", "", "a", "b a", "c b a"},   {"b", "", "a", "b", "b"},
        {"a", "", "a", "a", "a"},         {"x a", "", "a", "b\nc", "x b\nc"},
    };
    rowedit_edge_all(test, ROWEDIT_SWAP, cases, sizeof cases / sizeof cases[0]);
}

static void a_dropped_line_leaves_the_others(ctest_t *test) {
    static const rowedit_case cases[] = {
        {"a\nb\nc\n", "", "b", "", "a\nc\n"},  {"a\nb", "", "b", "", "a\n"},           {"b\n", "", "b", "", ""},
        {"ab\nbc\n", "", "b", "", "ab\nbc\n"}, {"a\nb\nc\nd", "", "b\nc", "", "a\nd"}, {"", "", "b", "", ""},
    };
    rowedit_edge_all(test, ROWEDIT_DROP, cases, sizeof cases / sizeof cases[0]);
}

static void a_dropped_element_leaves_a_list(ctest_t *test) {
    static const rowedit_case cases[] = {
        {"k = ['a', 'b', 'c']\n", "k", "'a'", "", "k = ['b', 'c']\n"},
        {"k = ['a', 'b', 'c']\n", "k", "'c'", "", "k = ['a', 'b',]\n"},
        {"k = ['a']\n", "k", "'a'", "", "k = []\n"},
        {"k = ['a',\n  'b',\n  'c']\n", "k", "'b'", "", "k = ['a',\n  'c']\n"},
        {"k = ['a',\n  'b'\n]\n", "k", "'b'", "", "k = ['a',\n]\n"},
        {"k = ['a',\n  'b', # why\n]\n", "k", "'b'", "", "k = ['a',\n  # why\n]\n"},
        {"k = ['a']\nm = ['b']\n", "k", "'b'", "", "k = ['a']\nm = ['b']\n"},
        {"k = ['a', 'b',\n  'c']\n", "k", "'b'", "", "k = ['a',\n  'c']\n"},
        {"k = ['a', 'b', ]\n", "k", "'b'", "", "k = ['a',]\n"},
        {"k = [ 'a',\n  'b']\n", "k", "'a'", "", "k = [\n  'b']\n"},
        {"k = ['a', 'b' # why\n]\n", "k", "'b'", "", "k = ['a', # why\n]\n"},
    };
    rowedit_edge_all(test, ROWEDIT_DROP, cases, sizeof cases / sizeof cases[0]);
}

static void a_list_that_does_not_end_is_refused(ctest_t *test) {
    static const char *const texts[] = {
        "k = [", "k = ['a', 'b'\n", "k = ['a]\n]\n", "k = [{ a = 1 ]\n", "k = ['a\n', 'b']\n", "k = ['a' # ]"};
    for (size_t place = 0; place < sizeof texts / sizeof texts[0]; place++) {
        const rowedit_case change = {texts[place], "k", "", "'n'", ""};
        rowedit_edge_refused(test, ROWEDIT_LIST, &change, (rowedit_answer){ROWEDIT_OPEN_LIST, 1u});
    }
}

static void an_element_that_stands_twice_is_not_dropped(ctest_t *test) {
    const rowedit_case element = {"k = ['a', 'a']\n", "k", "'a'", "", ""};
    const rowedit_case line = {"a\na\na", "", "a", "", ""};
    rowedit_edge_refused(test, ROWEDIT_DROP, &element, (rowedit_answer){ROWEDIT_NOT_ONCE, 2u});
    rowedit_edge_refused(test, ROWEDIT_DROP, &line, (rowedit_answer){ROWEDIT_NOT_ONCE, 3u});
}

static void a_swap_counts_every_place(ctest_t *test) {
    const rowedit_case longer = {"a a b", "", "a", "a b", ""};
    const rowedit_case twin = {"aaa", "", "aa", "b", ""};
    rowedit_edge_refused(test, ROWEDIT_SWAP, &longer, (rowedit_answer){ROWEDIT_NOT_ONCE, 2u});
    rowedit_edge_refused(test, ROWEDIT_SWAP, &twin, (rowedit_answer){ROWEDIT_NOT_ONCE, 2u});
}

static void a_change_that_would_have_to_be_made_again_is_refused(ctest_t *test) {
    const rowedit_case swap = {"abb", "", "ab", "a", ""};
    const rowedit_case drop = {"a\na\nb\nb\n", "", "a\nb", "", ""};
    rowedit_edge_refused(test, ROWEDIT_SWAP, &swap, (rowedit_answer){ROWEDIT_AGAIN, 1u});
    rowedit_edge_refused(test, ROWEDIT_DROP, &drop, (rowedit_answer){ROWEDIT_AGAIN, 1u});
}

static void a_result_that_does_not_fit_leaves_the_output_as_it_was(ctest_t *test) {
    const rowedit_case change = {"", "", "", "b", ""};
    const rowedit_case nothing = {"", "", "", "a", ""};
    CHECK_EQ_I64(test, rowedit_edge_apply("a\n", ROWEDIT_END, &change, 6u).code, ROWEDIT_CHANGED);
    CHECK_EQ_I64(test, rowedit_edge_apply("a\n", ROWEDIT_END, &change, 5u).code, ROWEDIT_NO_ROOM);
    CHECK_EQ_STR(test, core_buf_cstr(&test_into), "=");
    CHECK(test, !core_buf_overflow(&test_into));
    CHECK_EQ_I64(test, test_room[5], 0x5A);
    CHECK_EQ_I64(test, rowedit_edge_apply("a\n", ROWEDIT_END, &nothing, 4u).code, ROWEDIT_SAME);
    CHECK_EQ_I64(test, rowedit_edge_apply("a\n", ROWEDIT_END, &nothing, 3u).code, ROWEDIT_NO_ROOM);
}

static void a_row_that_says_nothing_clear_is_refused(ctest_t *test) {
    static const rowedit_refusal rows[] = {
        {ROWEDIT_END, "", "", ""},         {ROWEDIT_END, "", "", "b\n"},       {ROWEDIT_END, "", "", "\nb"},
        {ROWEDIT_END, "k", "", "b"},       {ROWEDIT_END, "", "a", "b"},        {ROWEDIT_LIST, "", "", "'n'"},
        {ROWEDIT_LIST, "k", "", ""},       {ROWEDIT_LIST, "k", "", "n"},       {ROWEDIT_LIST, "k", "", "'n"},
        {ROWEDIT_LIST, "k", "", "'n', 1"}, {ROWEDIT_LIST, "k", "", "'n'\n"},   {ROWEDIT_LIST, "k", "", "'n' #"},
        {ROWEDIT_LIST, "k", "", "{ a"},    {ROWEDIT_LIST, "k", "", "{ a\n }"}, {ROWEDIT_LIST, "# k", "", "'n'"},
        {ROWEDIT_LIST, "k", "'a'", "'n'"}, {ROWEDIT_SWAP, "", "", "b"},        {ROWEDIT_SWAP, "", "a", ""},
        {ROWEDIT_SWAP, "k", "a", "b"},     {ROWEDIT_DROP, "", "", ""},         {ROWEDIT_DROP, "", "a\n", ""},
        {ROWEDIT_DROP, "", "a", "b"},      {ROWEDIT_DROP, "k", "a", ""},       {ROWEDIT_DROP, "k =", "'a'", ""},
        {(rowedit_kind)0, "", "a", "b"},   {(rowedit_kind)5, "", "a", "b"},
    };
    for (size_t place = 0; place < sizeof rows / sizeof rows[0]; place++) {
        const rowedit_case change = {"a\n# k = ['a']\nk = ['a']\n", rows[place].key, rows[place].old_text,
                                     rows[place].new_text, ""};
        rowedit_edge_refused(test, rows[place].kind, &change, (rowedit_answer){ROWEDIT_BAD_ROW, 0u});
    }
}

static void nothing_given_is_refused(ctest_t *test) {
    const rowedit_row row = {.kind = ROWEDIT_END, .new_text = core_str_from_cstr("b")};
    (void)core_buf_init(&test_into, test_room, sizeof test_room);
    CHECK_EQ_I64(test, rowedit_apply(NULL, core_str_from_cstr("a"), &row).code, ROWEDIT_BAD_ROW);
    CHECK_EQ_I64(test, rowedit_apply(&test_into, core_str_from_cstr("a"), NULL).code, ROWEDIT_BAD_ROW);
    CHECK_EQ_U64(test, core_buf_len(&test_into), 0u);
}

CTEST_SUITE("rowedit_edge_test", {"an_end_row_begins_on_a_line_of_its_own", an_end_row_begins_on_a_line_of_its_own},
            {"a_list_row_finds_the_end_of_the_list", a_list_row_finds_the_end_of_the_list},
            {"a_swap_knows_its_own_work", a_swap_knows_its_own_work},
            {"a_dropped_line_leaves_the_others", a_dropped_line_leaves_the_others},
            {"a_dropped_element_leaves_a_list", a_dropped_element_leaves_a_list},
            {"a_list_that_does_not_end_is_refused", a_list_that_does_not_end_is_refused},
            {"an_element_that_stands_twice_is_not_dropped", an_element_that_stands_twice_is_not_dropped},
            {"a_swap_counts_every_place", a_swap_counts_every_place},
            {"a_change_that_would_have_to_be_made_again_is_refused",
             a_change_that_would_have_to_be_made_again_is_refused},
            {"a_result_that_does_not_fit_leaves_the_output_as_it_was",
             a_result_that_does_not_fit_leaves_the_output_as_it_was},
            {"a_row_that_says_nothing_clear_is_refused", a_row_that_says_nothing_clear_is_refused},
            {"nothing_given_is_refused", nothing_given_is_refused})

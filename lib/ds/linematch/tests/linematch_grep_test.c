#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/linematch/linematch_cases.h"
#include "lib/ds/linematch/tests/linematch_kit.h"

enum { CASES = 236, CASES_WITHOUT_MATCH = 105 };

typedef struct grep_case {
    core_str_t kind;
    core_str_t pattern;
    core_str_t line;
    core_str_t answer;
} grep_case;

static bool is_text(core_str_t text, const char *wanted) {
    return core_str_eq(text, core_str_from_cstr(wanted));
}

static bool read_case(core_str_t row, grep_case *each) {
    core_str_t tab = core_str_from_cstr("\t");
    core_str_t rest = row;
    return core_str_split_once(rest, tab, &each->kind, &rest) && core_str_split_once(rest, tab, &each->pattern, &rest) &&
           core_str_split_once(rest, tab, &each->line, &each->answer);
}

static bool same_number(core_str_t text, uint32_t number) {
    uint32_t value = 0;
    for (size_t place = 0; place < text.len; place++) {
        value = value * 10u + (unsigned char)text.ptr[place] - '0';
    }
    return text.len > 0 && value == number;
}

static bool agrees(const grep_case *each) {
    core_str_t begin = {0};
    core_str_t end = {0};
    uint32_t first = 0;
    uint32_t last = 0;
    if (linematch_kit_compile(each->pattern, each->kind) != LINEMATCH_GOOD) {
        return false;
    }
    if (is_text(each->answer, "no")) {
        return !linematch_kit_find(each->line, 0);
    }
    if (is_text(each->answer, "empty")) {
        return linematch_kit_find(each->line, 0) && !linematch_kit_full(each->line, &first, &last);
    }
    return linematch_kit_full(each->line, &first, &last) && core_str_split_once(each->answer, core_str_from_cstr(" "), &begin, &end) &&
           same_number(begin, first) && same_number(end, last);
}

static void t_the_answers_are_those_of_a_real_grep(ctest_t *test) {
    core_str_t rest = {(const char *)linematch_cases, linematch_cases_len};
    core_str_t row = {0};
    uint32_t number = 0;
    uint32_t without = 0;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &row, &rest)) {
        grep_case each = {0};
        number++;
        CHECK(test, read_case(row, &each));
        CHECK_EQ_U64(test, agrees(&each) ? number : 0, number);
        without += is_text(each.answer, "no") ? 1u : 0u;
    }
    CHECK_EQ_U64(test, number, CASES);
    CHECK_EQ_U64(test, without, CASES_WITHOUT_MATCH);
}

CTEST_SUITE("linematch_grep", {"the_answers_are_those_of_a_real_grep", t_the_answers_are_those_of_a_real_grep})

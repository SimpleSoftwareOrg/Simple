#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/findingform/tests/findingformkit.h"

static findingformkit_text text;
static findingform form;

static void t_empty_and_null_are_refused(ctest_t *test) {
    CHECK(test, findingformkit_refused((core_str_t){NULL, 0}, FINDINGFORM_NO_TEXT, 0u));
    CHECK(test, findingformkit_refused((core_str_t){"", 0}, FINDINGFORM_NO_TEXT, 0u));
}

static void t_every_cut_is_refused_and_did_not_say(ctest_t *test) {
    core_str_t written;
    uint32_t line = 1u;
    findingformkit_sample(&form);
    written = findingformkit_write(&text, &form);
    CHECK(test, written.len > 0u);
    for (size_t length = 1u; length < written.len; length++) {
        line += written.ptr[length - 1u] == '\n' ? 1u : 0u;
        CHECK(test, findingformkit_refused((core_str_t){written.ptr, length}, FINDINGFORM_CUT, line));
    }
    CHECK_EQ_U64(test, line, 7u);
}

CTEST_SUITE("findingform_cut", {"empty_and_null_are_refused", t_empty_and_null_are_refused},
            {"every_cut_is_refused_and_did_not_say", t_every_cut_is_refused_and_did_not_say})

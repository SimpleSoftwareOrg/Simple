#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/findingform/findingform_readme.h"
#include "lib/fmt/findingform/tests/findingformkit.h"

static findingformkit_text text;
static findingformkit_text again;
static findingform form;
static findingform seen;
static findingform_refusal refusal;
static char long_path[FINDINGFORM_PATH_MAX + 1];
static char long_why[FINDINGFORM_WHY_MAX + 1];

static const char fixed_text[] =
    "reading 1\n"
    "base " FINDINGFORMKIT_BASE_HEX "\n"
    "patch " FINDINGFORMKIT_PATCH_HEX "\n"
    "verdict repair\n"
    "must lib/door/entry.c 12 A ticket that was used gets in a second time after a restart.\n"
    "note lib/door/README.md 0 The limit of 64 tickets is not named.\n"
    "end 2\n";

static const char mixed_text[] =
    "reading 1\n"
    "note lib/door/README.md 0 The limit of 64 tickets is not named.\n"
    "must - 0 No owner is named.\n"
    "verdict repair\n"
    "patch " FINDINGFORMKIT_PATCH_HEX "\n"
    "base " FINDINGFORMKIT_BASE_HEX "\n"
    "end 2\n";

static void there_and_back(ctest_t *test) {
    core_str_t written = findingformkit_write(&text, &form);
    CHECK(test, written.len > 0u);
    memset(&seen, 1, sizeof seen);
    CHECK(test, findingform_read(written, &seen, &refusal));
    CHECK_EQ_U64(test, refusal.reason, FINDINGFORM_FINE);
    CHECK_EQ_U64(test, refusal.line, 0u);
    CHECK(test, seen.whole);
    CHECK_EQ_U64(test, seen.count, form.count);
    CHECK_EQ_U64(test, seen.verdict, form.verdict);
    CHECK_EQ_MEM(test, seen.base, sizeof seen.base, form.base, sizeof form.base);
    CHECK_EQ_MEM(test, seen.patch, sizeof seen.patch, form.patch, sizeof form.patch);
    CHECK(test, core_str_eq(findingformkit_write(&again, &seen), written));
}

static void t_the_text_is_fixed(ctest_t *test) {
    core_str_t written;
    findingformkit_sample(&form);
    written = findingformkit_write(&text, &form);
    CHECK(test, core_str_eq(written, core_str_from_cstr(fixed_text)));
    CHECK(test, findingform_read(core_str_from_cstr(fixed_text), &seen, &refusal));
    CHECK_EQ_U64(test, seen.finding[0].line, 5u);
    CHECK_EQ_U64(test, seen.finding[1].line, 6u);
    CHECK_EQ_U64(test, seen.finding[0].place, 12u);
    CHECK_EQ_U64(test, seen.finding[1].place, 0u);
    CHECK(test, core_str_eq(seen.finding[0].path, core_str_from_cstr("lib/door/entry.c")));
    CHECK(test, core_str_eq(seen.finding[0].why, core_str_from_cstr("A ticket that was used gets in a second time after a restart.")));
    CHECK(test, core_str_eq(findingformkit_write(&again, &seen), core_str_from_cstr(fixed_text)));
}

static void t_zero_one_and_max_findings(ctest_t *test) {
    findingformkit_sample(&form);
    form.verdict = FINDINGFORM_APPROVE;
    form.count = 0u;
    there_and_back(test);
    form.verdict = FINDINGFORM_REPAIR;
    form.count = 1u;
    there_and_back(test);
    form.count = FINDINGFORM_MAX;
    for (uint32_t place = 0u; place < FINDINGFORM_MAX; place++) {
        form.finding[place] = (findingform_finding){
            .path = core_str_from_cstr(place % 2u == 0u ? "lib/a.c" : "-"),
            .why = core_str_from_cstr("A clear reason."),
            .place = place % 2u == 0u ? UINT32_MAX : 0u,
            .weight = place % 2u == 0u ? FINDINGFORM_MUST : FINDINGFORM_NOTE,
        };
    }
    there_and_back(test);
    CHECK_EQ_U64(test, seen.finding[0].place, UINT32_MAX);
    CHECK_EQ_U64(test, seen.finding[1].line, 6u);
    CHECK_EQ_U64(test, seen.finding[FINDINGFORM_MAX - 1u].line, FINDINGFORM_MAX + 4u);
}

static void t_longest_path_and_why(ctest_t *test) {
    memset(long_path, 'a', FINDINGFORM_PATH_MAX);
    long_path[10] = '/';
    long_path[FINDINGFORM_PATH_MAX] = '\0';
    memset(long_why, 'w', FINDINGFORM_WHY_MAX);
    long_why[FINDINGFORM_WHY_MAX] = '\0';
    findingformkit_sample(&form);
    form.count = 1u;
    form.finding[0].path = (core_str_t){long_path, FINDINGFORM_PATH_MAX};
    form.finding[0].why = (core_str_t){long_why, FINDINGFORM_WHY_MAX};
    there_and_back(test);
    CHECK_EQ_U64(test, seen.finding[0].path.len, FINDINGFORM_PATH_MAX);
    CHECK_EQ_U64(test, seen.finding[0].why.len, FINDINGFORM_WHY_MAX);
}

static void t_findings_before_head_are_read(ctest_t *test) {
    CHECK(test, findingform_read(core_str_from_cstr(mixed_text), &seen, &refusal));
    CHECK_EQ_U64(test, seen.count, 2u);
    CHECK_EQ_U64(test, seen.finding[0].weight, FINDINGFORM_NOTE);
    CHECK_EQ_U64(test, seen.finding[0].line, 2u);
    CHECK_EQ_U64(test, seen.finding[1].weight, FINDINGFORM_MUST);
    CHECK_EQ_U64(test, seen.finding[1].line, 3u);
    CHECK(test, core_str_eq(seen.finding[1].path, core_str_from_cstr("-")));
    CHECK_EQ_U64(test, findingformkit_judge(&seen), FINDINGFORM_MUST_REPAIR);
}

static void t_example_of_readme_is_read(ctest_t *test) {
    core_str_t rest = {(const char *)findingform_readme, findingform_readme_len};
    core_str_t example = {NULL, 0};
    CHECK(test, core_str_split_once(rest, core_str_from_cstr("## Example\n\n```\n"), NULL, &rest));
    CHECK(test, core_str_split_once(rest, core_str_from_cstr("```\n"), &example, NULL));
    CHECK(test, findingform_read(example, &seen, &refusal));
    CHECK_EQ_U64(test, findingformkit_judge(&seen), FINDINGFORM_MUST_REPAIR);
    CHECK(test, core_str_eq(findingformkit_write(&again, &seen), example));
}

static void t_emoji_joiner_and_variation_are_allowed(ctest_t *test) {
    findingformkit_sample(&form);
    form.count = 1u;
    form.finding[0].why = core_str_from_cstr("Heart \xe2\x9d\xa4\xef\xb8\x8f and family \xf0\x9f\x91\xa8\xe2\x80\x8d\xf0\x9f\x91\xa9.");
    there_and_back(test);
}

CTEST_SUITE("findingform_form", {"the_text_is_fixed", t_the_text_is_fixed}, {"zero_one_and_max_findings", t_zero_one_and_max_findings},
            {"longest_path_and_why", t_longest_path_and_why}, {"findings_before_head_are_read", t_findings_before_head_are_read},
            {"example_of_readme_is_read", t_example_of_readme_is_read},
            {"emoji_joiner_and_variation_are_allowed", t_emoji_joiner_and_variation_are_allowed})

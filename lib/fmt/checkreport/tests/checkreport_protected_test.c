#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/checkreport/tests/checkreportkit.h"

enum { LINE = 8 };

#define COUNT(list) (sizeof(list) / sizeof((list)[0]))

static const char *const said[] = {"nobody", "readers", "owner", "judge"};

static checkreportkit_text sample;
static checkreportkit_text changed;
static checkreportkit_text again;
static checkreportkit_text piece;
static checkreport report;
static checkreport seen;
static checkreport_refusal refusal;

static core_str_t with_before(const char *mark, const char *line) {
    checkreportkit_sample(&report);
    (void)core_buf_init(&piece.into, piece.bytes, sizeof piece.bytes);
    core_buf_put_str(&piece.into, core_str_from_cstr(line));
    core_buf_put_str(&piece.into, core_str_from_cstr(mark));
    return checkreportkit_with(&changed, checkreportkit_write(&sample, &report), mark, core_buf_cstr(&piece.into));
}

static const char *line_of(const char *word) {
    static char line[64];
    core_buf_t into;
    (void)core_buf_init(&into, line, sizeof line);
    core_buf_put_str(&into, core_str_from_cstr("protected "));
    core_buf_put_str(&into, core_str_from_cstr(word));
    core_buf_put_char(&into, '\n');
    return line;
}

static void t_what_the_guard_said_is_read(ctest_t *test) {
    for (uint32_t place = 0; place < COUNT(said); place++) {
        core_str_t text = with_before("find ", line_of(said[place]));
        CHECK(test, checkreport_read(text, &seen, &refusal));
        CHECK_EQ_U64(test, seen.protected_by, place + 1u);
        CHECK(test, core_str_eq(checkreportkit_write(&again, &seen), text));
        CHECK_EQ_U64(test, checkreportkit_judge(&seen).answer, CHECKREPORT_FINDS);
    }
}

static void t_the_numbers_of_the_guard_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, CHECKREPORT_PROTECTED_NOT_SAID, 0);
    CHECK_EQ_U64(test, CHECKREPORT_PROTECTED_NOBODY, 1);
    CHECK_EQ_U64(test, CHECKREPORT_PROTECTED_READERS, 2);
    CHECK_EQ_U64(test, CHECKREPORT_PROTECTED_OWNER, 3);
    CHECK_EQ_U64(test, CHECKREPORT_PROTECTED_JUDGE, 4);
}

static void t_without_the_line_it_is_not_said(ctest_t *test) {
    checkreportkit_sample(&report);
    core_str_t written = checkreportkit_write(&sample, &report);
    CHECK_EQ_U64(test, core_str_find(written, core_str_from_cstr("protected")), CORE_NPOS);
    CHECK(test, checkreport_read(written, &seen, &refusal));
    CHECK_EQ_U64(test, seen.protected_by, CHECKREPORT_PROTECTED_NOT_SAID);
}

static void t_the_line_may_stand_at_another_place(ctest_t *test) {
    CHECK(test, checkreport_read(with_before("check ", "protected owner\n"), &seen, &refusal));
    CHECK_EQ_U64(test, seen.protected_by, CHECKREPORT_PROTECTED_OWNER);
    CHECK(test, checkreport_read(with_before("file ", "protected owner\n"), &seen, &refusal));
    CHECK_EQ_U64(test, seen.protected_by, CHECKREPORT_PROTECTED_OWNER);
}

static void t_a_second_line_is_refused(ctest_t *test) {
    CHECK(test, checkreportkit_refused(with_before("find ", "protected owner\nprotected judge\n"), CHECKREPORT_TWICE, LINE + 1));
    CHECK(test, checkreportkit_refused(with_before("find ", "protected owner\nprotected owner\n"), CHECKREPORT_TWICE, LINE + 1));
}

static void t_another_word_is_refused(ctest_t *test) {
    static const char *const words[] = {"", "everybody", "Owner", "owner ", " owner", "owner judge", "own", "owners", "3", "not said"};
    for (size_t place = 0; place < COUNT(words); place++) {
        CHECK(test, checkreportkit_refused(with_before("find ", line_of(words[place])), CHECKREPORT_BAD_LINE, LINE));
    }
    CHECK(test, checkreportkit_refused(with_before("find ", "protected\n"), CHECKREPORT_BAD_LINE, LINE));
}

CTEST_SUITE("checkreport_protected", {"what_the_guard_said_is_read", t_what_the_guard_said_is_read},
            {"the_numbers_of_the_guard_are_fixed", t_the_numbers_of_the_guard_are_fixed},
            {"without_the_line_it_is_not_said", t_without_the_line_it_is_not_said},
            {"the_line_may_stand_at_another_place", t_the_line_may_stand_at_another_place},
            {"a_second_line_is_refused", t_a_second_line_is_refused}, {"another_word_is_refused", t_another_word_is_refused})

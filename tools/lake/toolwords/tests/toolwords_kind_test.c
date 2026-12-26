#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/toolwords/toolwords.h"

enum { TOO_LONG_BYTES = COMMAND_TEXT_BYTES + 1 };

typedef struct kind_case {
    const char *command;
    const char *expected;
} kind_case;

static command_scan scan;
static char output[TOOLWORDS_KIND_BYTES + 1];
static char too_long[TOO_LONG_BYTES];

static const char *kind_text(core_str_t command) {
    uint8_t length = 0;
    if (!toolwords_kind(&scan, command, output, &length)) return NULL;
    if (length > TOOLWORDS_KIND_BYTES) return NULL;
    output[length] = '\0';
    return output;
}

static void check_cases(ctest_t *test, const kind_case *cases, size_t count) {
    size_t index;
    for (index = 0; index < count; index++) {
        CHECK_EQ_STR(test, kind_text(core_str_from_cstr(cases[index].command)), cases[index].expected);
    }
}

static void t_the_kinds(ctest_t *test) {
    static const kind_case cases[] = {
        {"cat a.txt", "cat"},
        {"replace lib/secretmarker.c 'old text' secretmarker", "replace"},
        {"echo a > x && ws done 'first try'", "ws done"},
        {"replace a b c && ws results", "replace+ws results"},
        {"ws secretmarker", "ws"},
        {"ws  wait", "ws wait"},
        {"ws done-it", "ws"},
        {"news done", "news"},
        {"awk '{print $1}' secretmarker", "awk"},
        {"git status", "git status"},
        {"sleep 600", "sleep"},
        {"while true; do sleep 5; ws wait; done", "sleep:ws wait"},
        {"", "?"},
        {"true", "?"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
    memcpy(too_long, "cat ", 4);
    memset(too_long + 4, 'a', sizeof too_long - 4);
    CHECK_EQ_STR(test, kind_text((core_str_t){too_long, sizeof too_long}), "?");
}

static void t_only_our_own_words_are_named(ctest_t *test) {
    static const kind_case cases[] = {
        {"ws results", "ws results"},
        {"ws wait", "ws wait"},
        {"ws done", "ws done"},
        {"ws scope", "ws scope"},
        {"ws row", "ws row"},
        {"ws move", "ws move"},
        {"ws prove", "ws prove"},
        {"ws help", "ws help"},
        {"echo 'ws done' && ws wait", "ws wait"},
        {"echo 'use ws done' && ws wait", "ws done"},
        {"(ws scope)", "ws scope"},
        {"a=1;ws move", "ws move"},
        {"echo a\nws row", "ws row"},
        {"echo a|ws prove", "ws prove"},
        {"\tws help", "ws help"},
        {"echo a&ws done", "ws done"},
        {"ws done_it", "ws"},
        {"ws done1", "ws"},
        {"ws secretmarker && ws wait", "ws wait"},
        {"ws\ndone", "ws"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

CTEST_SUITE("toolwords_kind", {"the_kinds", t_the_kinds}, {"only_our_own_words_are_named", t_only_our_own_words_are_named})

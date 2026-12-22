#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/publish/publish.h"

enum { ISSUE = 576, LONG_TITLE = 250 };

static const uint64_t last_run = 72057594037927935u;
static const uint8_t hash[PUBLISH_HASH_BYTES] = {0x12, 0x34, 0xab, 0xcd, 0xef};

static bool named(uint64_t run_id, uint32_t issue, const char *want) {
    publish_card card = {.run_id = run_id, .issue = issue, .hash = hash};
    char text[PUBLISH_NAME_MAX];
    size_t len = publish_name(&card, text, sizeof text);
    return len == strlen(want) && memcmp(text, want, len) == 0;
}

static bool titled(const char *title, size_t len, const char *want) {
    publish_card card = {.issue = ISSUE, .title = title, .title_len = len & UINT32_MAX};
    static char text[PUBLISH_TITLE_MAX + 1];
    size_t got = publish_title(&card, text, sizeof text);
    return got == strlen(want) && memcmp(text, want, got) == 0;
}

static void t_the_name_holds_issue_run_and_patch(ctest_t *test) {
    publish_card card = {.run_id = last_run, .issue = UINT32_MAX, .hash = hash};
    char text[PUBLISH_NAME_MAX];
    CHECK(test, named(1234u, ISSUE, "576-1234-1234abcd"));
    CHECK(test, named(last_run, UINT32_MAX, "4294967295-72057594037927935-1234abcd"));
    CHECK_EQ_U64(test, publish_name(&card, text, 37u), 0u);
    card.hash = NULL;
    CHECK_EQ_U64(test, publish_name(&card, text, sizeof text), 0u);
}

static void t_a_hostile_title_is_plain(ctest_t *test) {
    CHECK(test, titled("Closes #5 @all\n", 15u, "Closes 5 all "));
    CHECK(test, titled("Fixes https://example.test/issues/5", 35u, "Fixes https//example.test/issues/5"));
    CHECK(test, titled("a\tb\x7f" "c", 5u, "a b c"));
    CHECK(test, titled("README: a \xc3\xa9 b", 14u, "README: a \xc3\xa9 b"));
    CHECK(test, titled("bad \xff byte", 10u, "bad ? byte"));
    CHECK(test, titled("cut \xe2\x82", 6u, "cut "));
}

static void t_an_empty_title_names_the_issue(ctest_t *test) {
    CHECK(test, titled("", 0u, "Work on issue 576"));
    CHECK(test, titled(NULL, 0u, "Work on issue 576"));
    CHECK(test, titled(" \n#@", 4u, "Work on issue 576"));
}

static void t_a_long_title_is_cut_at_a_border(ctest_t *test) {
    static char title[LONG_TITLE];
    static char want[PUBLISH_TITLE_MAX + 1];
    memset(title, 'a', sizeof title);
    memset(want, 'a', sizeof want);
    want[PUBLISH_TITLE_MAX] = '\0';
    CHECK(test, titled(title, sizeof title, want));
    memcpy(title + PUBLISH_TITLE_MAX - 1, "\xc3\xa9", 2u);
    want[PUBLISH_TITLE_MAX - 1] = '\0';
    CHECK(test, titled(title, sizeof title, want));
}

CTEST_SUITE("publish_name",
            {"the_name_holds_issue_run_and_patch", t_the_name_holds_issue_run_and_patch},
            {"a_hostile_title_is_plain", t_a_hostile_title_is_plain},
            {"an_empty_title_names_the_issue", t_an_empty_title_names_the_issue},
            {"a_long_title_is_cut_at_a_border", t_a_long_title_is_cut_at_a_border})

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

static bool plain(const char *title, const char *want) {
    return titled(title, strlen(title), want);
}

static void t_a_title_cannot_skip_the_checks(ctest_t *test) {
    CHECK(test, plain("[skip ci] [CI SKIP] [no ci]", "skip ci CI SKIP no ci"));
    CHECK(test, plain("[skip actions] [Actions Skip]", "skip actions Actions Skip"));
    CHECK(test, plain("[sk\xe2\x80\x8bip ci] [#skip ci@]", "skip ci skip ci"));
}

static const char *cut_family(void) {
    static char want[PUBLISH_TITLE_MAX - 3];
    memset(want, 'a', sizeof want - 1u);
    memcpy(want + (PUBLISH_TITLE_MAX - 8), "\U0001F468", 4u);
    want[sizeof want - 1u] = '\0';
    return want;
}

static void t_a_title_hides_nothing(ctest_t *test) {
    CHECK(test, plain("a\xc2\x85" "b\xc2\xad" "c\xd8\x9c" "d\xe1\xa0\x8e" "e\xe2\x80\x8b" "f", "abcdef"));
    CHECK(test, plain("a\xe2\x80\xae" "b\xe2\x81\xa6" "c\xef\xbb\xbf" "d\xef\xbf\xb9" "e\xf3\xa0\x81\x81" "f", "abcdef"));
    CHECK(test, plain("a\xc2\xa0\xe2\x80\xa6z", "a\xc2\xa0\xe2\x80\xa6z"));
}

static void t_a_title_keeps_an_emoji_whole(ctest_t *test) {
    static char title[LONG_TITLE];
    CHECK(test, plain("Party \u2764\uFE0F!", "Party \u2764\uFE0F!"));
    CHECK(test, plain("\U0001F468\u200D\U0001F469\u200D\U0001F467", "\U0001F468\u200D\U0001F469\u200D\U0001F467"));
    CHECK(test, plain("a\uFE0F\uFE0Fb", "ab"));
    CHECK(test, plain("\u2764#\uFE0F:\u200D//", "\u2764//"));
    memset(title, 'a', sizeof title);
    memcpy(title + (PUBLISH_TITLE_MAX - 8), "\U0001F468\u200D\U0001F469", 11u);
    CHECK(test, titled(title, PUBLISH_TITLE_MAX + 3u, cut_family()));
}

static void t_a_title_links_no_issue(ctest_t *test) {
    CHECK(test, plain("GH-12 gh-7 (Gh-0)", "GH12 gh7 (Gh0)"));
    CHECK(test, plain("GH- GH-x G-1 ab-12 -3 HIGH-5 1gh-2", "GH- GH-x G-1 ab-12 -3 HIGH-5 1gh-2"));
    CHECK(test, plain("GH\xe2\x80\x8b-\xc2\xad" "12", "GH12"));
    CHECK(test, plain("GH-#12 GH-[3]", "GH12 GH3"));
    CHECK(test, plain("a:\xe2\x80\x8b//b c:/#/d", "a//b c//d"));
}

static void t_an_empty_title_names_the_issue(ctest_t *test) {
    CHECK(test, titled("", 0u, "Work on issue 576"));
    CHECK(test, titled(NULL, 0u, "Work on issue 576"));
    CHECK(test, titled(" \n#@", 4u, "Work on issue 576"));
    CHECK(test, plain("[\xe2\x80\x8b] @#", "Work on issue 576"));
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
            {"a_title_cannot_skip_the_checks", t_a_title_cannot_skip_the_checks},
            {"a_title_hides_nothing", t_a_title_hides_nothing},
            {"a_title_keeps_an_emoji_whole", t_a_title_keeps_an_emoji_whole},
            {"a_title_links_no_issue", t_a_title_links_no_issue},
            {"an_empty_title_names_the_issue", t_an_empty_title_names_the_issue},
            {"a_long_title_is_cut_at_a_border", t_a_long_title_is_cut_at_a_border})

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

static const char WALK_APP_ACTS[] = "clfxyvbaerwpmRHPkzCDTOSYE";
static uint32_t walk_app_checked;

static bool walk_app_waiting_says_approve(ctest_t *test, char post_hex[WALK_HEX]) {
    char needle[48];
    const char *line;
    const char *eol;
    const char *act;
    walk_name_post(post_hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    (void)snprintf(needle, sizeof needle, "post %s ", post_hex);
    line = strstr(approval_kit_reply(), needle);
    if (line == NULL) return false;
    eol = strchr(line, '\n');
    act = strstr(line, " action=");
    if (act == NULL || (eol != NULL && act >= eol)) return false;
    return strncmp(act + 8, "approve", 7) == 0 && (act[15] == ' ' || act[15] == '\n' || act[15] == '\0');
}

static void walk_app_check_story(ctest_t *test, const char *story) {
    static const char hash_label[] = "content_hash: ";
    char post_hex[WALK_HEX];
    char more[96];
    const char *found;
    if (!walk_play(test, story)) return;
    if (!walk_app_waiting_says_approve(test, post_hex)) return;
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    found = strstr(approval_kit_reply(), hash_label);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", found + strlen(hash_label));
    CHECK(test, walk_post_tool(test, POSTING_TOOL_APPROVE, more));
    walk_app_checked += 1u;
}

static void walk_app_two_from(ctest_t *test, const char *start, size_t first_from, size_t first_to) {
    char story[WALK_STORY];
    size_t total = strlen(WALK_APP_ACTS);
    for (size_t first = first_from; first < first_to && first < total; first++) {
        for (size_t second = 0u; second < total; second++) {
            (void)snprintf(story, sizeof story, "%s%c%c", start, WALK_APP_ACTS[first], WALK_APP_ACTS[second]);
            walk_app_check_story(test, story);
        }
    }
}

static void t_walk_app_lea_first(ctest_t *test) {
    walk_app_checked = 0u;
    walk_app_two_from(test, "lea", 0u, 7u);
    CHECK_EQ_U64(test, walk_app_checked, 4u);
}

static void t_walk_app_lea_middle(ctest_t *test) {
    walk_app_checked = 0u;
    walk_app_two_from(test, "lea", 7u, 13u);
    CHECK_EQ_U64(test, walk_app_checked, 9u);
}

static void t_walk_app_lea_second(ctest_t *test) {
    walk_app_checked = 0u;
    walk_app_two_from(test, "lea", 13u, 25u);
    CHECK_EQ_U64(test, walk_app_checked, 5u);
}

static void t_walk_app_leap_first(ctest_t *test) {
    walk_app_checked = 0u;
    walk_app_two_from(test, "leap", 0u, 7u);
    CHECK_EQ_U64(test, walk_app_checked, 4u);
}

static void t_walk_app_leap_middle(ctest_t *test) {
    walk_app_checked = 0u;
    walk_app_two_from(test, "leap", 7u, 13u);
    CHECK_EQ_U64(test, walk_app_checked, 8u);
}

static void t_walk_app_leap_second(ctest_t *test) {
    walk_app_checked = 0u;
    walk_app_two_from(test, "leap", 13u, 19u);
    CHECK_EQ_U64(test, walk_app_checked, 2u);
}

static void t_walk_app_leap_last(ctest_t *test) {
    walk_app_checked = 0u;
    walk_app_two_from(test, "leap", 19u, 25u);
    CHECK_EQ_U64(test, walk_app_checked, 3u);
}

static void t_walk_app_live_first(ctest_t *test) {
    walk_app_checked = 0u;
    walk_app_two_from(test, "l", 0u, 13u);
    CHECK_EQ_U64(test, walk_app_checked, 18u);
}

static void t_walk_app_live_second(ctest_t *test) {
    walk_app_checked = 0u;
    walk_app_two_from(test, "l", 13u, 25u);
    CHECK_EQ_U64(test, walk_app_checked, 19u);
}

static void t_walk_app_empty_first(ctest_t *test) {
    walk_app_checked = 0u;
    walk_app_two_from(test, "", 0u, 13u);
    CHECK_EQ_U64(test, walk_app_checked, 7u);
}

static void t_walk_app_empty_second(ctest_t *test) {
    walk_app_checked = 0u;
    walk_app_two_from(test, "", 13u, 25u);
    CHECK_EQ_U64(test, walk_app_checked, 3u);
}

CTEST_SUITE("posting_walk_approve",
            {"lea_first", t_walk_app_lea_first},
            {"lea_middle", t_walk_app_lea_middle},
            {"lea_second", t_walk_app_lea_second},
            {"leap_first", t_walk_app_leap_first},
            {"leap_middle", t_walk_app_leap_middle},
            {"leap_second", t_walk_app_leap_second},
            {"leap_last", t_walk_app_leap_last},
            {"live_first", t_walk_app_live_first},
            {"live_second", t_walk_app_live_second},
            {"empty_first", t_walk_app_empty_first},
            {"empty_second", t_walk_app_empty_second})

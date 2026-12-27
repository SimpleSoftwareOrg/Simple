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

typedef struct walk_app_slice {
    const char *start;
    size_t first_from;
    size_t first_to;
    uint64_t checked;
} walk_app_slice;

static void walk_app_play(ctest_t *test, const walk_app_slice *slice) {
    walk_app_checked = 0u;
    walk_app_two_from(test, slice->start, slice->first_from, slice->first_to);
    CHECK_EQ_U64(test, walk_app_checked, slice->checked);
}

static void t_walk_app_lea_first(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"lea", 0u, 7u, 4u}); }
static void t_walk_app_lea_middle(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"lea", 7u, 13u, 9u}); }
static void t_walk_app_lea_second(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"lea", 13u, 19u, 2u}); }
static void t_walk_app_lea_last(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"lea", 19u, 25u, 3u}); }
static void t_walk_app_leap_first(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"leap", 0u, 7u, 4u}); }
static void t_walk_app_leap_middle(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"leap", 7u, 13u, 8u}); }
static void t_walk_app_leap_second(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"leap", 13u, 19u, 2u}); }
static void t_walk_app_leap_last(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"leap", 19u, 25u, 3u}); }
static void t_walk_app_live_first(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"l", 0u, 7u, 3u}); }
static void t_walk_app_live_middle(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"l", 7u, 13u, 15u}); }
static void t_walk_app_live_second(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"l", 13u, 19u, 9u}); }
static void t_walk_app_live_last(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"l", 19u, 25u, 10u}); }
static void t_walk_app_empty_first(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"", 0u, 7u, 3u}); }
static void t_walk_app_empty_middle(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"", 7u, 13u, 4u}); }
static void t_walk_app_empty_second(ctest_t *test) { walk_app_play(test, &(walk_app_slice){"", 13u, 25u, 3u}); }

CTEST_SUITE("posting_walk_approve",
            {"lea_first", t_walk_app_lea_first},
            {"lea_middle", t_walk_app_lea_middle},
            {"lea_second", t_walk_app_lea_second},
            {"lea_last", t_walk_app_lea_last},
            {"leap_first", t_walk_app_leap_first},
            {"leap_middle", t_walk_app_leap_middle},
            {"leap_second", t_walk_app_leap_second},
            {"leap_last", t_walk_app_leap_last},
            {"live_first", t_walk_app_live_first},
            {"live_middle", t_walk_app_live_middle},
            {"live_second", t_walk_app_live_second},
            {"live_last", t_walk_app_live_last},
            {"empty_first", t_walk_app_empty_first},
            {"empty_middle", t_walk_app_empty_middle},
            {"empty_second", t_walk_app_empty_second})

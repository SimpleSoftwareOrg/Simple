#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_names_story_helpers.h"

enum {
    CROWD_FIRST = 1000,
    CROWD_COUNT = 510,
    CROWD_PAST_COUNT = 514,
    CROWD_AHEAD = POSTING_NAMES_FAR + 50 * POSTING_NAMES_DAY,
    CROWD_PAST = POSTING_NAMES_FAR + 1200,
    CROWD_COMING_DAY = POSTING_NAMES_FAR + 60 * POSTING_NAMES_DAY,
    CROWD_DAY_AFTER = POSTING_NAMES_STORY_SEEK_S + POSTING_NAMES_DAY
};

typedef enum crowd_act { CROWD_KEPT = 0, CROWD_REMOVED = 1, CROWD_HIDDEN = 2, CROWD_CANCELLED = 3, CROWD_MOVED = 4 } crowd_act;

static const char *crowd_list_of(uint32_t number) {
    static char list[96];
    char hex[2 * EDITORIAL_ID_BYTES + 1];
    posting_names_kit_event_hex(number, hex);
    (void)snprintf(list, sizeof list, ",\"events\":[\"%s\"]", hex);
    return list;
}

static void crowd_fill_places(ctest_t *test, uint32_t count) {
    for (uint32_t number = 0; number < count; number++) {
        CHECK(test, posting_names_kit_compose_numbered(test, 100u + number, POSTING_NAMES_WEEK, crowd_list_of(POSTING_NAMES_STORY_SECOND)));
    }
}

static void crowd_grow(ctest_t *test, uint32_t count, int64_t from) {
    for (uint32_t index = 0; index < count; index++) {
        approval_kit_event_until_of(test, CROWD_FIRST + index, from + (int64_t)index * 60, POSTING_NAMES_PUBLISHED);
    }
}

static void crowd_change(ctest_t *test, crowd_act act) {
    if (act == CROWD_REMOVED) approval_kit_remove_event(test);
    if (act == CROWD_HIDDEN) approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_HIDDEN);
    if (act == CROWD_CANCELLED) approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_CANCELLED);
    if (act == CROWD_MOVED) approval_kit_event(test, CROWD_COMING_DAY, POSTING_NAMES_PUBLISHED);
}

static void crowd_ends(ctest_t *test, crowd_act act) {
    crowd_change(test, act);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), act == CROWD_KEPT ? 1u : 0u);
}

static void crowd_approved_without_its_place(ctest_t *test, uint32_t seconds) {
    posting_names_story_two_lists(test);
    CHECK(test, posting_names_kit_compose(test, posting_names_kit_events()));
    posting_names_kit_note_post(test);
    CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), seconds), EVSTEP_DONE);
    crowd_fill_places(test, POSTING_NAMES_STORY_WATCHED);
    posting_names_kit_plan(test);
}

static void crowd_of_coming_events(ctest_t *test, crowd_act act) {
    crowd_approved_without_its_place(test, POSTING_NAMES_STORY_SEEK_S);
    crowd_grow(test, CROWD_COUNT, CROWD_AHEAD);
    crowd_ends(test, act);
}

static void crowd_of_past_events(ctest_t *test, crowd_act act) {
    crowd_approved_without_its_place(test, CROWD_DAY_AFTER);
    crowd_grow(test, CROWD_PAST_COUNT, CROWD_PAST);
    crowd_ends(test, act);
}

static void crowd_coming_kept(ctest_t *test) { crowd_of_coming_events(test, CROWD_KEPT); }
static void crowd_coming_removed(ctest_t *test) { crowd_of_coming_events(test, CROWD_REMOVED); }
static void crowd_coming_hidden(ctest_t *test) { crowd_of_coming_events(test, CROWD_HIDDEN); }
static void crowd_coming_cancelled(ctest_t *test) { crowd_of_coming_events(test, CROWD_CANCELLED); }
static void crowd_coming_moved(ctest_t *test) { crowd_of_coming_events(test, CROWD_MOVED); }
static void crowd_past_kept(ctest_t *test) { crowd_of_past_events(test, CROWD_KEPT); }
static void crowd_past_removed(ctest_t *test) { crowd_of_past_events(test, CROWD_REMOVED); }
static void crowd_past_hidden(ctest_t *test) { crowd_of_past_events(test, CROWD_HIDDEN); }
static void crowd_past_cancelled(ctest_t *test) { crowd_of_past_events(test, CROWD_CANCELLED); }
static void crowd_past_moved(ctest_t *test) { crowd_of_past_events(test, CROWD_MOVED); }

static bool crowd_an_alert_says(ctest_t *test, const char *needle) {
    char args[48];
    for (uint32_t offset = 0; offset < 2u * POSTING_NAMES_STORY_WATCHED; offset += 4u) {
        (void)snprintf(args, sizeof args, "{\"offset\":%u,\"limit\":4}", offset);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, args));
        if (approval_kit_says(needle)) return true;
    }
    return false;
}

static void crowd_a_withdrawn_post_gives_its_place_before_one_online(ctest_t *test) {
    char online[2 * EDITORIAL_ID_BYTES + 1];
    posting_names_story_two_lists(test);
    CHECK(test, posting_names_kit_compose(test, posting_names_kit_events()));
    posting_names_kit_note_post(test);
    posting_names_kit_send(test);
    memcpy(online, posting_names_post, sizeof online);
    CHECK(test, posting_names_kit_compose_numbered(test, 50u, POSTING_NAMES_WEEK, crowd_list_of(POSTING_NAMES_STORY_SECOND)));
    posting_names_kit_note_post(test);
    crowd_fill_places(test, POSTING_NAMES_STORY_WATCHED - 2u);
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, posting_names_kit_compose_numbered(test, 51u, POSTING_NAMES_WEEK, crowd_list_of(POSTING_NAMES_STORY_SECOND)));
    memcpy(posting_names_post, online, sizeof online);
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("Winter Show"));
    approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    CHECK(test, crowd_an_alert_says(test, posting_names_post));
}

CTEST_SUITE("posting_names_crowd_story",
            {"coming_kept", crowd_coming_kept},
            {"coming_removed", crowd_coming_removed},
            {"coming_hidden", crowd_coming_hidden},
            {"coming_cancelled", crowd_coming_cancelled},
            {"coming_moved", crowd_coming_moved},
            {"past_kept", crowd_past_kept},
            {"past_removed", crowd_past_removed},
            {"past_hidden", crowd_past_hidden},
            {"past_cancelled", crowd_past_cancelled},
            {"past_moved", crowd_past_moved},
            {"a_withdrawn_post_gives_its_place_before_one_online", crowd_a_withdrawn_post_gives_its_place_before_one_online})

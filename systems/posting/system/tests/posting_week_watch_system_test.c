#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    WEEK_WATCH_COMPOSE = 22,
    WEEK_WATCH_MONDAY = APPROVAL_KIT_START - 86400,
    WEEK_WATCH_LATER = APPROVAL_KIT_START + 3600,
    WEEK_WATCH_NEXT_MONTH = APPROVAL_KIT_START + 2592000,
    WEEK_WATCH_DRAFT = 0,
    WEEK_WATCH_PUBLISHED = 1,
    WEEK_WATCH_HIDDEN = 4
};

static char week_watch_hex[2 * EDITORIAL_ID_BYTES + 1];

static const posts_entry *week_watch_post(void) {
    const posts_state *posts = posting_bench_posts(approval_kit_bench());
    for (uint32_t index = 0; index < posts->count; index++) {
        if (posting_approval_has_no_event(posts->entries[index].event_id)) return &posts->entries[index];
    }
    return NULL;
}

static bool week_watch_tool(ctest_t *test, uint16_t tool, const char *more) {
    static char args[512];
    int written = snprintf(args, sizeof args, "{\"post_id\":\"%s\"%s}", week_watch_hex, more);
    CHECK(test, written > 0 && (size_t)written < sizeof args);
    return approval_kit_tool(test, tool, args);
}

static void week_watch_compose(ctest_t *test, uint16_t flags) {
    static char args[256];
    const posts_entry *post;
    approval_kit_open(test, 1u, flags);
    (void)snprintf(args, sizeof args, "{\"key\":\"week\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,"
                   "\"text\":\"Winter Show on Friday\"}", (long long)WEEK_WATCH_MONDAY);
    CHECK(test, approval_kit_tool(test, WEEK_WATCH_COMPOSE, args));
    post = week_watch_post();
    CHECK(test, post != NULL);
    if (post == NULL) return;
    for (uint32_t at = 0; at < EDITORIAL_ID_BYTES; at++) (void)snprintf(week_watch_hex + 2u * at, 3u, "%02x", post->post_id[at]);
}

static void week_watch_approve(ctest_t *test) {
    static const char label[] = "content_hash: ";
    static char more[96];
    const char *found;
    CHECK(test, week_watch_tool(test, POSTING_TOOL_SHOW, ""));
    found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", found + strlen(label));
    CHECK(test, week_watch_tool(test, POSTING_TOOL_APPROVE, more));
}

static const char *week_watch_alerts(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_reply();
}

static void t_a_move_between_writing_and_approval_is_named(ctest_t *test) {
    week_watch_compose(test, 0u);
    approval_kit_event(test, WEEK_WATCH_LATER, WEEK_WATCH_PUBLISHED);
    CHECK(test, week_watch_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("Winter Show: was Friday, 15 January 2027 at 12:00, now Friday, 15 January 2027 at 13:00"));
    week_watch_approve(test);
    CHECK(test, strstr(week_watch_alerts(test), "kind=week_changed") != NULL);
}

static void t_an_event_that_leaves_the_week_gives_a_row(ctest_t *test) {
    week_watch_compose(test, 0u);
    week_watch_approve(test);
    approval_kit_event(test, WEEK_WATCH_NEXT_MONTH, WEEK_WATCH_PUBLISHED);
    CHECK(test, strstr(week_watch_alerts(test), "kind=week_changed") != NULL);
    CHECK(test, approval_kit_says("Winter Show: was Friday, 15 January 2027 at 12:00, now "));
}

static void t_an_event_hidden_after_writing_is_not_named(ctest_t *test) {
    week_watch_compose(test, 0u);
    week_watch_approve(test);
    approval_kit_event(test, APPROVAL_KIT_START, WEEK_WATCH_HIDDEN);
    CHECK(test, strstr(week_watch_alerts(test), "is no longer public") != NULL);
    CHECK(test, !approval_kit_says("Winter Show"));
}

static void t_an_event_never_public_gives_no_row(ctest_t *test) {
    week_watch_compose(test, 0u);
    week_watch_approve(test);
    approval_kit_event(test, APPROVAL_KIT_START, WEEK_WATCH_DRAFT);
    approval_kit_event(test, WEEK_WATCH_LATER, WEEK_WATCH_DRAFT);
    CHECK(test, strstr(week_watch_alerts(test), "kind=week_changed") == NULL);
}

static void week_watch_publish(ctest_t *test) {
    week_watch_compose(test, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    week_watch_approve(test);
    CHECK(test, week_watch_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"ok\":true,\"result\":{\"message_id\":42}}");
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void t_an_online_post_keeps_the_row_until_the_new_text_is_online(ctest_t *test) {
    week_watch_publish(test);
    approval_kit_event(test, WEEK_WATCH_LATER, WEEK_WATCH_PUBLISHED);
    CHECK(test, strstr(week_watch_alerts(test), "kind=week_changed") != NULL);
    CHECK(test, week_watch_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Winter Show at one\""));
    CHECK(test, strstr(week_watch_alerts(test), "kind=week_changed") != NULL);
    week_watch_approve(test);
    CHECK(test, strstr(week_watch_alerts(test), "kind=week_changed") != NULL);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"ok\":true,\"result\":{\"message_id\":42}}");
    CHECK(test, strstr(week_watch_alerts(test), "kind=week_changed") == NULL);
}

CTEST_SUITE("posting_week_watch_system",
            {"a_move_between_writing_and_approval_is_named", t_a_move_between_writing_and_approval_is_named},
            {"an_event_that_leaves_the_week_gives_a_row", t_an_event_that_leaves_the_week_gives_a_row},
            {"an_event_hidden_after_writing_is_not_named", t_an_event_hidden_after_writing_is_not_named},
            {"an_event_never_public_gives_no_row", t_an_event_never_public_gives_no_row},
            {"an_online_post_keeps_the_row_until_the_new_text_is_online",
             t_an_online_post_keeps_the_row_until_the_new_text_is_online})

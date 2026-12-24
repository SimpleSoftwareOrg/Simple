#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    WEEKLY_COMPOSE = 22,
    WEEKLY_MONDAY = APPROVAL_KIT_START - 86400,
    WEEKLY_LATER = APPROVAL_KIT_START + 3600,
    WEEKLY_NEXT_MONTH = APPROVAL_KIT_START + 2592000,
    WEEKLY_DRAFT = 0,
    WEEKLY_PUBLISHED = 1,
    WEEKLY_HIDDEN = 4
};

static char weekly_hex[2 * EDITORIAL_ID_BYTES + 1];

static const posts_entry *weekly_post(void) {
    const posts_state *posts = posting_bench_posts(approval_kit_bench());
    for (uint32_t index = 0; index < posts->count; index++) {
        if (posting_approval_has_no_event(posts->entries[index].event_id)) return &posts->entries[index];
    }
    return NULL;
}

static bool weekly_tool(ctest_t *test, uint16_t tool, const char *more) {
    static char args[512];
    int written = snprintf(args, sizeof args, "{\"post_id\":\"%s\"%s}", weekly_hex, more);
    CHECK(test, written > 0 && (size_t)written < sizeof args);
    return approval_kit_tool(test, tool, args);
}

static void weekly_compose(ctest_t *test, uint16_t flags, uint8_t draft_first) {
    static char args[256];
    const posts_entry *post;
    approval_kit_open(test, 1u, flags);
    if (draft_first != 0u) approval_kit_event(test, APPROVAL_KIT_START, WEEKLY_DRAFT);
    (void)snprintf(args, sizeof args, "{\"key\":\"week\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,"
                   "\"text\":\"Winter Show on Friday\"}", (long long)WEEKLY_MONDAY);
    CHECK(test, approval_kit_tool(test, WEEKLY_COMPOSE, args));
    CHECK(test, approval_kit_says("watched: a change to an event of 2027-01-14 to 2027-01-20 is listed in alerts"));
    post = weekly_post();
    CHECK(test, post != NULL);
    if (post == NULL) return;
    for (uint32_t at = 0; at < EDITORIAL_ID_BYTES; at++) (void)snprintf(weekly_hex + 2u * at, 3u, "%02x", post->post_id[at]);
}

static void weekly_approve(ctest_t *test) {
    static const char label[] = "content_hash: ";
    static char more[96];
    const char *found;
    CHECK(test, weekly_tool(test, POSTING_TOOL_SHOW, ""));
    found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", found + strlen(label));
    CHECK(test, weekly_tool(test, POSTING_TOOL_APPROVE, more));
}

static const char *weekly_alerts(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_reply();
}

static void t_a_move_between_writing_and_approval_is_named(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    CHECK(test, weekly_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("Winter Show: was Friday, 15 January 2027 at 12:00, now Friday, 15 January 2027 at 13:00"));
    weekly_approve(test);
    CHECK(test, approval_kit_says("Changed in its week since this text was written: Winter Show: was "));
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") != NULL);
}

/* Whether any page of alerts holds the words. */
static bool weekly_alert_says(ctest_t *test, const char *needle) {
    static char args[32];
    for (uint32_t offset = 0u; offset < 60u; offset += 10u) {
        (void)snprintf(args, sizeof args, "{\"offset\":%u}", offset);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, args));
        if (approval_kit_says(needle)) return true;
    }
    return false;
}

static void weekly_more(ctest_t *test, uint32_t number, int64_t start_utc) {
    static char args[256];
    (void)snprintf(args, sizeof args, "{\"key\":\"more%u\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,"
                   "\"text\":\"Week %u\"}", number, (long long)start_utc, number);
    CHECK(test, approval_kit_tool(test, WEEKLY_COMPOSE, args));
}

static void t_a_thirty_third_post_is_never_silent_and_a_passed_week_makes_room(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    for (uint32_t number = 1u; number < 32u; number++) weekly_more(test, number, WEEKLY_MONDAY + 86400);
    CHECK(test, approval_kit_says("watched: a change to an event of "));
    CHECK(test, !weekly_alert_says(test, "events are not watched for"));
    weekly_more(test, 32u, WEEKLY_MONDAY + 86400);
    CHECK(test, approval_kit_says("events of these days are not watched for this post: "));
    CHECK(test, weekly_alert_says(test, "events are not watched for 1 hand-written post(s)"));
    CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), 7 * 86400), EVSTEP_DONE);
    approval_kit_event(test, WEEKLY_NEXT_MONTH, WEEKLY_PUBLISHED);
    weekly_more(test, 33u, WEEKLY_NEXT_MONTH);
    CHECK(test, approval_kit_says("watched: a change to an event of "));
}

static void t_a_move_and_back_closes_the_row(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    weekly_approve(test);
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") != NULL);
    approval_kit_event(test, APPROVAL_KIT_START, WEEKLY_PUBLISHED);
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") == NULL);
}

static void t_an_event_that_leaves_the_week_gives_a_row(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    weekly_approve(test);
    approval_kit_event(test, WEEKLY_NEXT_MONTH, WEEKLY_PUBLISHED);
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") != NULL);
    CHECK(test, approval_kit_says("Winter Show: was Friday, 15 January 2027 at 12:00, now "));
}

static void t_an_event_hidden_after_writing_is_not_named(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    weekly_approve(test);
    approval_kit_event(test, APPROVAL_KIT_START, WEEKLY_HIDDEN);
    CHECK(test, strstr(weekly_alerts(test), "is no longer public") != NULL);
    CHECK(test, !approval_kit_says("Winter Show"));
}

static void t_an_event_never_public_gives_no_row(ctest_t *test) {
    weekly_compose(test, 0u, 1u);
    weekly_approve(test);
    approval_kit_event(test, APPROVAL_KIT_START, WEEKLY_DRAFT);
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_DRAFT);
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") == NULL);
}

static void weekly_publish(ctest_t *test) {
    weekly_compose(test, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, 0u);
    weekly_approve(test);
    CHECK(test, weekly_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"ok\":true,\"result\":{\"message_id\":42}}");
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void t_an_online_post_keeps_the_row_until_the_new_text_is_online(ctest_t *test) {
    weekly_publish(test);
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") != NULL);
    CHECK(test, weekly_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Winter Show at one\""));
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") != NULL);
    weekly_approve(test);
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") != NULL);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"ok\":true,\"result\":{\"message_id\":42}}");
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") == NULL);
}

static void t_a_change_of_another_brand_is_listed_with_its_brand(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    weekly_approve(test);
    approval_kit_other_brand_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    CHECK(test, strstr(weekly_alerts(test), "(brand 2)") != NULL);
}

CTEST_SUITE("posting_week_watch_system",
            {"a_thirty_third_post_is_never_silent_and_a_passed_week_makes_room",
             t_a_thirty_third_post_is_never_silent_and_a_passed_week_makes_room},
            {"a_move_and_back_closes_the_row", t_a_move_and_back_closes_the_row},
            {"a_change_of_another_brand_is_listed_with_its_brand", t_a_change_of_another_brand_is_listed_with_its_brand},
            {"a_move_between_writing_and_approval_is_named", t_a_move_between_writing_and_approval_is_named},
            {"an_event_that_leaves_the_week_gives_a_row", t_an_event_that_leaves_the_week_gives_a_row},
            {"an_event_hidden_after_writing_is_not_named", t_an_event_hidden_after_writing_is_not_named},
            {"an_event_never_public_gives_no_row", t_an_event_never_public_gives_no_row},
            {"an_online_post_keeps_the_row_until_the_new_text_is_online",
             t_an_online_post_keeps_the_row_until_the_new_text_is_online})

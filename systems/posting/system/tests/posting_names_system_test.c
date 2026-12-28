#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    NAMES_COMPOSE = 22,
    NAMES_WEEK = APPROVAL_KIT_START - 86400,
    NAMES_FAR = APPROVAL_KIT_START + 2592000,
    NAMES_PUBLISHED = 1,
    NAMES_CANCELLED = 3,
    NAMES_HIDDEN = 4,
    NAMES_OTHER = 42
};

static const uint16_t NAMES_FLAGS = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE;
static const char NAMES_SENT[] = "{\"ok\":true,\"result\":{\"message_id\":42}}";
static char names_post[2 * EDITORIAL_ID_BYTES + 1];
static char names_night[2 * EDITORIAL_ID_BYTES + 1];

static void names_hex(char *out, const uint8_t *bytes) {
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(out + 2u * index, 3u, "%02x", bytes[index]);
}

static void names_note_post(ctest_t *test) {
    const posts_state *posts = posting_bench_posts(approval_kit_bench());
    names_post[0] = '\0';
    for (uint32_t index = 0; index < posts->count; index++) {
        if (posting_approval_has_no_event(posts->entries[index].event_id)) names_hex(names_post, posts->entries[index].post_id);
    }
    CHECK(test, names_post[0] != '\0');
}

static bool names_compose(ctest_t *test, const char *events) {
    static char args[1024];
    (void)snprintf(args, sizeof args, "{\"key\":\"week\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"Tickets are out\"%s}",
                   (long long)NAMES_WEEK, events);
    return approval_kit_tool(test, NAMES_COMPOSE, args);
}

static void names_open(ctest_t *test) {
    uint8_t night[EDITORIAL_ID_BYTES];
    approval_kit_open(test, 1u, NAMES_FLAGS);
    approval_kit_event(test, NAMES_FAR, NAMES_PUBLISHED);
    posting_bench_id(night, 0x20u, APPROVAL_KIT_EVENT);
    names_hex(names_night, night);
}

static const char *names_events(void) {
    static char events[64];
    (void)snprintf(events, sizeof events, ",\"events\":[\"%s\"]", names_night);
    return events;
}

static void names_start_bare(ctest_t *test) {
    names_open(test);
    CHECK(test, names_compose(test, ""));
    names_note_post(test);
}

static void names_start_named(ctest_t *test) {
    names_open(test);
    CHECK(test, names_compose(test, names_events()));
    names_note_post(test);
}

static bool names_tool(ctest_t *test, uint16_t tool, const char *more) {
    static char args[1024];
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"%s}", names_post, more);
    return approval_kit_tool(test, tool, args);
}

static bool names_approve(ctest_t *test) {
    static const char label[] = "content_hash: ";
    static char more[96];
    const char *found;
    CHECK(test, names_tool(test, POSTING_TOOL_SHOW, ""));
    found = strstr(approval_kit_reply(), label);
    if (found == NULL) return false;
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", found + strlen(label));
    return names_tool(test, POSTING_TOOL_APPROVE, more);
}

static void names_plan(ctest_t *test) {
    CHECK(test, names_approve(test));
    CHECK(test, names_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
}

static void names_send(ctest_t *test) {
    names_plan(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    approval_kit_answer(test, NAMES_SENT);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static bool names_alerts_say(ctest_t *test, const char *needle) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(needle);
}

static void t_a_named_night_that_moves_takes_the_yes(ctest_t *test) {
    names_start_named(test);
    CHECK(test, approval_kit_says(" or to the event named in `events` holds this post until it is approved again"));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 1);
    CHECK(test, names_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(" for this post, and also Winter Show on Sunday, 14 February 2027 at 12:00, no others."));
    names_plan(test);
    approval_kit_event(test, NAMES_FAR + 3600, NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, names_alerts_say(test, "Winter Show: was Sunday, 14 February 2027 at 12:00, now "));
    names_send(test);
}

static void t_a_night_that_is_not_named_is_not_followed(ctest_t *test) {
    names_start_bare(test);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 0);
    names_plan(test);
    approval_kit_event(test, NAMES_FAR + 3600, NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_a_hidden_night_has_to_leave_the_list(ctest_t *test) {
    names_start_named(test);
    approval_kit_event(test, NAMES_FAR, NAMES_HIDDEN);
    CHECK(test, !names_approve(test));
    CHECK(test, names_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("the post names the event on Sunday, 14 February 2027 at 12:00 ("));
    CHECK(test, approval_kit_says("it is not published in the calendar. Publish it there, or take it out of the post"));
    CHECK(test, names_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets are out\",\"events\":[]"));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 2);
    names_send(test);
}

static void t_a_removed_night_has_to_leave_the_list(ctest_t *test) {
    names_start_named(test);
    approval_kit_remove_event(test);
    CHECK(test, !names_approve(test));
    CHECK(test, names_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("the post names an event that was removed from the calendar ("));
    CHECK(test, names_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets are out\""));
    CHECK(test, !names_approve(test));
    CHECK(test, names_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets are out\",\"events\":[]"));
    names_send(test);
}

static void t_a_correction_online_asks_the_same(ctest_t *test) {
    names_start_named(test);
    names_send(test);
    CHECK(test, names_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets at the door\""));
    approval_kit_event(test, NAMES_FAR, NAMES_HIDDEN);
    CHECK(test, !names_approve(test));
    CHECK(test, names_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("the post names the event on "));
    CHECK(test, names_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets at the door\",\"events\":[]"));
    CHECK(test, names_approve(test));
}

static void t_a_named_night_is_watched_after_the_week_is_over(ctest_t *test) {
    names_start_named(test);
    names_send(test);
    CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), 9 * 86400), EVSTEP_DONE);
    approval_kit_restart(test);
    approval_kit_event(test, NAMES_FAR, NAMES_CANCELLED);
    CHECK(test, names_alerts_say(test, "kind=week_changed"));
    CHECK(test, approval_kit_says("Winter Show: was Sunday, 14 February 2027 at 12:00, now cancelled"));
}

static void t_a_list_given_later_starts_from_what_is_true_then(ctest_t *test) {
    static char more[128];
    names_start_bare(test);
    approval_kit_event(test, NAMES_FAR + 3600, NAMES_PUBLISHED);
    (void)snprintf(more, sizeof more, ",\"text\":\"Tickets are out\"%s", names_events());
    CHECK(test, names_tool(test, POSTING_TOOL_EDIT, more));
    CHECK(test, names_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("and also Winter Show on Sunday, 14 February 2027 at 13:00, no others."));
    CHECK(test, !approval_kit_says("Changed since this text was written or approved"));
    names_plan(test);
    approval_kit_event(test, NAMES_FAR, NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void t_a_sheet_ends_when_a_named_night_moves(ctest_t *test) {
    static char sheet[96];
    const char *found;
    names_start_named(test);
    CHECK(test, names_tool(test, POSTING_TOOL_SHOW, ""));
    found = strstr(approval_kit_reply(), "content_hash: ");
    CHECK(test, found != NULL);
    if (found == NULL) return;
    (void)snprintf(sheet, sizeof sheet, ",\"content_hash\":\"%.64s\"", found + 14);
    approval_kit_event(test, NAMES_FAR + 3600, NAMES_PUBLISHED);
    CHECK(test, !names_tool(test, POSTING_TOOL_APPROVE, sheet));
    CHECK(test, names_approve(test));
}

static bool names_refused(ctest_t *test, const char *events, const char *why) {
    const uint32_t before = approval_kit_count(EDITORIAL_POST_DRAFTED);
    const bool is_taken = names_compose(test, events);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_DRAFTED), before);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 0);
    return !is_taken && approval_kit_says(why);
}

static void t_a_wrong_list_stores_nothing(ctest_t *test) {
    static char events[128];
    names_open(test);
    CHECK(test, names_refused(test, ",\"events\":\"all\"", "Refused: events must be a list of at most 8 event ids"));
    CHECK(test, names_refused(test, ",\"events\":[\"12\"]", "Refused: events must be a list of at most 8 event ids"));
    (void)snprintf(events, sizeof events, ",\"events\":[\"%s\",\"%s\"]", names_night, names_night);
    CHECK(test, names_refused(test, events, "none twice"));
    CHECK(test, names_refused(test, ",\"events\":[\"00000000000000000000000000000001\"]", "is not in the calendar."));
    approval_kit_event(test, NAMES_FAR, NAMES_HIDDEN);
    CHECK(test, names_refused(test, names_events(), "is not published in the calendar. Publish it there first."));
    approval_kit_remove_event(test);
    CHECK(test, names_refused(test, names_events(), "was removed from the calendar."));
    approval_kit_event(test, APPROVAL_KIT_START - 86400, NAMES_PUBLISHED);
    CHECK(test, names_refused(test, names_events(), "is over."));
}

static void t_a_post_of_an_event_takes_no_list(ctest_t *test) {
    static char more[128];
    names_open(test);
    approval_kit_draft(test, 1u);
    (void)snprintf(more, sizeof more, ",\"text\":\"Come early\"%s", names_events());
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, more));
    CHECK(test, approval_kit_says("Refused: this post is about one event and follows it already"));
}

CTEST_SUITE("posting_names_system", {"a_named_night_that_moves_takes_the_yes", t_a_named_night_that_moves_takes_the_yes},
            {"a_night_that_is_not_named_is_not_followed", t_a_night_that_is_not_named_is_not_followed},
            {"a_hidden_night_has_to_leave_the_list", t_a_hidden_night_has_to_leave_the_list},
            {"a_removed_night_has_to_leave_the_list", t_a_removed_night_has_to_leave_the_list},
            {"a_correction_online_asks_the_same", t_a_correction_online_asks_the_same},
            {"a_named_night_is_watched_after_the_week_is_over", t_a_named_night_is_watched_after_the_week_is_over},
            {"a_list_given_later_starts_from_what_is_true_then", t_a_list_given_later_starts_from_what_is_true_then},
            {"a_sheet_ends_when_a_named_night_moves", t_a_sheet_ends_when_a_named_night_moves},
            {"a_wrong_list_stores_nothing", t_a_wrong_list_stores_nothing},
            {"a_post_of_an_event_takes_no_list", t_a_post_of_an_event_takes_no_list})

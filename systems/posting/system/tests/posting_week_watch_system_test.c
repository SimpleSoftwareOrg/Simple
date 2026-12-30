#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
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
    CHECK(test, approval_kit_says("followed: a change to an event of 2027-01-14 to 2027-01-20 holds this post until it is approved again,"
                                  " and is listed in alerts"));
    post = weekly_post();
    CHECK(test, post != NULL);
    if (post == NULL) return;
    for (uint32_t which = 0; which < EDITORIAL_ID_BYTES; which++) (void)snprintf(weekly_hex + 2u * which, 3u, "%02x", post->post_id[which]);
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
    CHECK(test, approval_kit_says("week: Simple follows the events from Thursday, 14 January 2027 to Wednesday, 20 January 2027 for this post, no others."
                                  " Changed since this text was written or approved: Winter Show: was "));
    weekly_approve(test);
    CHECK(test, approval_kit_says("Simple follows the events from Thursday, 14 January 2027 to Wednesday, 20 January 2027 for this post, no others."));
    CHECK(test, approval_kit_says(" Changed since this text was written or approved: Winter Show: was "));
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") == NULL);
}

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
    CHECK(test, approval_kit_says("followed: a change to an event of "));
    CHECK(test, !weekly_alert_says(test, "events are not watched for"));
    weekly_more(test, 32u, WEEKLY_MONDAY + 86400);
    CHECK(test, approval_kit_says("holds this post until it is approved again (alerts cannot name the event: 32 other posts are listed)"));
    CHECK(test, weekly_alert_says(test, "events are not watched for 1 hand-written post(s)"));
    CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), 7 * 86400), EVSTEP_DONE);
    approval_kit_event(test, WEEKLY_NEXT_MONTH, WEEKLY_PUBLISHED);
    weekly_more(test, 33u, WEEKLY_NEXT_MONTH);
    CHECK(test, approval_kit_says("followed: a change to an event of "));
}

static void weekly_publish(ctest_t *test);

static bool weekly_row_opens_first(ctest_t *test) {
    const char *row = strstr(weekly_alerts(test), "kind=week_changed");
    const char *gate = row == NULL ? NULL : strstr(row, "; at the end switch publishing on");
    CHECK(test, row != NULL);
    return gate != NULL && gate < row + strcspn(row, "\n");
}

static void t_a_planned_text_is_not_let_out_before_it_is_read(ctest_t *test) {
    weekly_compose(test, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, 0u);
    weekly_approve(test);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), 1u, 0u), EVSTEP_DONE);
    CHECK(test, weekly_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_other_brand_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    CHECK(test, !weekly_row_opens_first(test));
    weekly_publish(test);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), 1u, 0u), EVSTEP_DONE);
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    CHECK(test, weekly_row_opens_first(test));
}

static void t_a_move_and_back_closes_the_row(ctest_t *test) {
    weekly_publish(test);
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") != NULL);
    approval_kit_event(test, APPROVAL_KIT_START, WEEKLY_PUBLISHED);
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") == NULL);
}

static void t_an_event_that_leaves_the_week_gives_a_row(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    weekly_approve(test);
    approval_kit_event(test, WEEKLY_NEXT_MONTH, WEEKLY_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") != NULL);
    CHECK(test, approval_kit_says("Winter Show: was Friday, 15 January 2027 at 12:00, now "));
    CHECK(test, approval_kit_says("do=it needs a new yes: look at it with show") && !approval_kit_says("leave it as it is"));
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

static void t_a_rejected_new_text_leaves_the_row_of_the_text_online(ctest_t *test) {
    weekly_publish(test);
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    CHECK(test, weekly_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Winter Show at one\""));
    CHECK(test, weekly_tool(test, POSTING_TOOL_REJECT, ",\"note\":\"no\""));
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") != NULL);
    CHECK(test, weekly_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Winter Show at 13:00\""));
    weekly_approve(test);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"ok\":true,\"result\":{\"message_id\":42}}");
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") == NULL);
}

static void t_a_rejected_text_that_never_went_out_leaves_no_row(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    CHECK(test, weekly_tool(test, POSTING_TOOL_REJECT, ",\"note\":\"no\""));
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") == NULL);
}

static char weekly_sheet[2][4096];
static char weekly_hash[2][96];

static void weekly_read(ctest_t *test, uint32_t which) {
    char *found;
    CHECK(test, weekly_tool(test, POSTING_TOOL_SHOW, ""));
    (void)snprintf(weekly_sheet[which], sizeof weekly_sheet[which], "%s", approval_kit_reply());
    found = strstr(weekly_sheet[which], "content_hash: ");
    CHECK(test, found != NULL);
    if (found == NULL) return;
    (void)snprintf(weekly_hash[which], sizeof weekly_hash[which], ",\"content_hash\":\"%.64s\"", found + 14);
    memset(found + 14, '-', 64);
    found = strstr(weekly_sheet[which], "\nweek: ");
    if (found != NULL) memmove(found, strchr(found + 1, '\n'), strlen(strchr(found + 1, '\n')) + 1u);
}

static bool weekly_give(ctest_t *test, uint32_t which) {
    return weekly_tool(test, POSTING_TOOL_APPROVE, weekly_hash[which]);
}

static void t_a_week_that_changed_after_the_look_is_shown_again(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    weekly_read(test, 0u);
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    CHECK(test, !weekly_give(test, 0u));
    CHECK(test, approval_kit_says("Call show"));
    weekly_read(test, 1u);
    CHECK_EQ_STR(test, weekly_sheet[1], weekly_sheet[0]);
    CHECK(test, strcmp(weekly_hash[1], weekly_hash[0]) != 0);
    CHECK(test, weekly_give(test, 1u));
}

static const char *weekly_line(uint32_t which) {
    static char line[2][512];
    const char *found = strstr(approval_kit_reply(), "\nweek: ");
    line[which][0] = '\0';
    if (found != NULL) (void)snprintf(line[which], sizeof line[which], "%.*s", (int)strcspn(found + 1, "\n"), found + 1);
    return line[which];
}

static void t_a_second_move_ends_the_sheet_that_already_had_a_line(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    weekly_read(test, 0u);
    static char first[512];
    (void)snprintf(first, sizeof first, "%s", weekly_line(0u));
    approval_kit_event(test, WEEKLY_LATER + 3600, WEEKLY_PUBLISHED);
    CHECK(test, !weekly_give(test, 0u));
    weekly_read(test, 1u);
    CHECK(test, strcmp(weekly_line(1u), first) != 0);
    CHECK(test, strcmp(weekly_hash[1], weekly_hash[0]) != 0);
}

static void t_time_alone_changes_neither_line_nor_hash(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    weekly_read(test, 0u);
    CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), 3600), EVSTEP_DONE);
    weekly_read(test, 1u);
    CHECK_EQ_STR(test, weekly_sheet[1], weekly_sheet[0]);
    CHECK_EQ_STR(test, weekly_hash[1], weekly_hash[0]);
    CHECK(test, weekly_give(test, 0u));
}

static void t_without_the_line_the_sheet_is_the_one_from_before(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    weekly_read(test, 0u);
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    approval_kit_event(test, APPROVAL_KIT_START, WEEKLY_PUBLISHED);
    weekly_read(test, 1u);
    CHECK_EQ_STR(test, weekly_sheet[1], weekly_sheet[0]);
    CHECK_EQ_STR(test, weekly_hash[1], weekly_hash[0]);
    CHECK(test, weekly_give(test, 0u));
}

static bool weekly_give_in_period(ctest_t *test, uint32_t which) {
    static char args[512];
    int written = snprintf(args, sizeof args, "{\"from_utc\":%lld,\"to_utc\":%lld,\"items\":[{\"post_id\":\"%s\"%s}]}",
                           (long long)WEEKLY_MONDAY - 86400, (long long)WEEKLY_NEXT_MONTH, weekly_hex, weekly_hash[which]);
    CHECK(test, written > 0 && (size_t)written < sizeof args);
    return approval_kit_tool(test, POSTING_TOOL_APPROVE_PERIOD, args);
}

static void t_approve_period_takes_the_same_sheet_only(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    weekly_read(test, 0u);
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    (void)weekly_give_in_period(test, 0u);
    CHECK(test, approval_kit_says("approved=0 refused=1"));
    weekly_read(test, 1u);
    CHECK(test, weekly_give_in_period(test, 1u));
    CHECK(test, approval_kit_says("approved=1 refused=0"));
}

static void t_the_line_names_a_new_end_and_a_new_name(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    approval_kit_event_until(test, APPROVAL_KIT_START, APPROVAL_KIT_START + 10800, WEEKLY_PUBLISHED);
    CHECK(test, weekly_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(": ended Friday, 15 January 2027 at 14:00, now ends Friday, 15 January 2027 at 15:00"));
    approval_kit_name(test, "Lantern Supper");
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    CHECK(test, weekly_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(", and now called Lantern Supper"));
}

static void t_a_move_after_the_approval_takes_the_yes(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    weekly_read(test, 0u);
    CHECK(test, weekly_give(test, 0u));
    CHECK(test, weekly_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, strstr(weekly_alerts(test), "kind=approval_lost") != NULL);
    CHECK(test, approval_kit_says("Winter Show: was Friday, 15 January 2027 at 12:00, now ") && !approval_kit_says("kind=week_changed"));
    CHECK(test, !weekly_give(test, 0u));
    weekly_read(test, 1u);
    CHECK(test, weekly_give(test, 1u));
    CHECK(test, strstr(weekly_alerts(test), "the channel's setup or an event that it follows was changed. planned=") != NULL);
    CHECK(test, approval_kit_says("action=schedule"));
}

static void t_a_change_of_another_brand_is_listed_with_its_brand(ctest_t *test) {
    weekly_compose(test, 0u, 0u);
    weekly_approve(test);
    approval_kit_other_brand_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
    CHECK(test, strstr(weekly_alerts(test), "(brand 2)") != NULL);
}

static void weekly_online_and_changed(ctest_t *test, uint16_t flags) {
    weekly_compose(test, flags, 0u);
    weekly_approve(test);
    CHECK(test, weekly_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"ok\":true,\"result\":{\"message_id\":42}}");
    approval_kit_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
}

static bool weekly_row_says(ctest_t *test, const char *words, const char *never) {
    return strstr(weekly_alerts(test), "kind=week_changed") != NULL && approval_kit_says(words) && !approval_kit_says(never);
}

static void t_the_row_names_edit_only_where_the_post_can_be_changed(ctest_t *test) {
    static const char BY_HAND[] = "if its text is now wrong, correct it there by hand";
    static const char BY_EDIT[] = "if its text is now wrong, call edit, then approve";
    weekly_online_and_changed(test, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    CHECK(test, weekly_row_says(test, BY_EDIT, BY_HAND));
    approval_kit_move_place(test);
    CHECK(test, weekly_row_says(test, BY_HAND, BY_EDIT));
    CHECK(test, approval_kit_says("this channel has another destination since then") && approval_kit_says("set it again with route_ids_set"));
    weekly_online_and_changed(test, EDITORIAL_CHAN_CAN_DELETE);
    CHECK(test, weekly_row_says(test, BY_HAND, BY_EDIT));
    CHECK(test, approval_kit_says("this channel cannot change a post that is online") && !approval_kit_says("route_ids_set"));
    CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), 7 * 86400), EVSTEP_DONE);
    approval_kit_event(test, WEEKLY_NEXT_MONTH, WEEKLY_PUBLISHED);
    CHECK(test, strstr(weekly_alerts(test), "kind=week_changed") == NULL);
}

typedef enum weekly_shut { WEEKLY_SWITCH = 0, WEEKLY_DISABLED = 1, WEEKLY_NO_KEY = 2 } weekly_shut;
static void weekly_key(ctest_t *test, uint32_t change, bool is_there) {
    channels_key_changed event = {.at_utc = APPROVAL_KIT_START + (int64_t)change, .change = change,
                                  .key = POSTING_KEYS_TELEGRAM_BOT_LIVE, .person = 1u,
                                  .action = is_there ? CHANNELS_KEY_SET : CHANNELS_KEY_REMOVED, .is_set = is_there ? 1u : 0u};
    if (is_there) event.fingerprint[0] = 0x42u;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
}

static void weekly_close(ctest_t *test, weekly_shut how) {
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_set) + 4u];
    const editorial_channel_set item = {.channel = 1u, .mode = EDITORIAL_MODE_API, .enabled = 0u, .lang_count = 1u, .name_bytes = 4u};
    if (how == WEEKLY_SWITCH) CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), 1u, 0u), EVSTEP_DONE);
    if (how == WEEKLY_NO_KEY) {
        weekly_key(test, 1u, true);
        weekly_key(test, 2u, false);
    }
    if (how != WEEKLY_DISABLED) return;
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, sizeof room), EVSTEP_DONE);
}

static char weekly_planned_hex[sizeof weekly_hex];
static void weekly_second(ctest_t *test, const char *when) {
    char live[sizeof weekly_hex];
    char hex[sizeof weekly_hex] = {0};
    const posts_state *posts = posting_bench_posts(approval_kit_bench());
    (void)snprintf(live, sizeof live, "%s", weekly_hex);
    weekly_more(test, 7u, WEEKLY_MONDAY + 86400);
    for (uint32_t index = 0; index < posts->count; index++) {
        for (uint32_t which = 0; which < EDITORIAL_ID_BYTES; which++) (void)snprintf(hex + 2u * which, 3u, "%02x", posts->entries[index].post_id[which]);
        if (posting_approval_has_no_event(posts->entries[index].event_id) && strcmp(hex, live) != 0) break;
    }
    (void)snprintf(weekly_hex, sizeof weekly_hex, "%s", hex);
    (void)snprintf(weekly_planned_hex, sizeof weekly_planned_hex, "%s", hex);
    weekly_approve(test);
    CHECK(test, weekly_tool(test, POSTING_TOOL_SCHEDULE, when));
}

static bool weekly_line_is_safe(const char *line, const char *end, const char *read_first) {
    static const char *const opens[] = {"switch publishing on", "switch the channel on", "put the key"};
    const char *first = strstr(line, read_first);
    for (size_t index = 0; index < sizeof opens / sizeof opens[0]; index++) {
        const char *open = strstr(line, opens[index]);
        if (open != NULL && open < end && (first == NULL || first > open)) return false;
    }
    return true;
}

static uint32_t weekly_every_row_reads_first(ctest_t *test, uint16_t tool) {
    char read_first[96];
    uint32_t named = 0u;
    (void)snprintf(read_first, sizeof read_first, "first read post %s with show", weekly_planned_hex);
    CHECK(test, approval_kit_tool(test, tool, "{}"));
    for (const char *line = approval_kit_reply(); *line != '\0'; line += strcspn(line, "\n") + 1u) {
        const char *end = line + strcspn(line, "\n");
        const char *first = strstr(line, read_first);
        named += first != NULL && first < end ? 1u : 0u;
        CHECK(test, weekly_line_is_safe(line, end, read_first));
        if (*end == '\0') break;
    }
    return named;
}

static void weekly_two_posts(ctest_t *test, weekly_shut how, const char *when) {
    weekly_publish(test);
    if (how != WEEKLY_DISABLED) weekly_close(test, how);
    weekly_second(test, when);
    if (how == WEEKLY_DISABLED) weekly_close(test, how);
    approval_kit_other_brand_event(test, WEEKLY_LATER, WEEKLY_PUBLISHED);
}

static void weekly_nothing_leaves_unread(ctest_t *test, weekly_shut how, const char *when) {
    char read_it[96];
    weekly_two_posts(test, how, when);
    (void)snprintf(read_it, sizeof read_it, "post %s has to be read before it does: see its row", weekly_planned_hex);
    CHECK(test, weekly_alert_says(test, "call withdraw, then edit, approve and schedule; if it is still right, leave it as it is"));
    CHECK(test, weekly_alert_says(test, read_it));
    CHECK(test, weekly_every_row_reads_first(test, POSTING_TOOL_ALERTS) > 0u);
    (void)weekly_every_row_reads_first(test, POSTING_TOOL_WAITING);
}

static void t_the_switch_waits_for_the_unread_post(ctest_t *test) { weekly_nothing_leaves_unread(test, WEEKLY_SWITCH, ",\"at\":\"now\""); }

static void t_a_disabled_channel_waits_for_the_unread(ctest_t *test) { weekly_nothing_leaves_unread(test, WEEKLY_DISABLED, ",\"at\":\"2027-01-16 10:00\""); }

static void t_a_missing_key_waits_for_the_unread_post(ctest_t *test) { weekly_nothing_leaves_unread(test, WEEKLY_NO_KEY, ",\"at\":\"now\""); }

static void t_a_post_planned_for_later_is_waited_for(ctest_t *test) { weekly_nothing_leaves_unread(test, WEEKLY_SWITCH, ",\"at\":\"2027-01-16 10:00\""); }

static void t_the_weeks_row_of_a_waiting_post_is_walked_to_the_end(ctest_t *test) {
    weekly_two_posts(test, WEEKLY_SWITCH, ",\"at\":\"now\"");
    CHECK(test, !weekly_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Week 7 moved\""));
    CHECK(test, weekly_tool(test, POSTING_TOOL_WITHDRAW, ",\"reason_code\":1"));
    CHECK(test, weekly_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Week 7 moved\""));
    weekly_approve(test);
    CHECK(test, weekly_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, !weekly_alert_says(test, "has to be read before it does"));
    CHECK(test, !weekly_alert_says(test, "first read post "));
    const uint32_t calls = approval_kit_calls();
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), 1u, 1u), EVSTEP_DONE);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
}

CTEST_SUITE("posting_week_watch_system",
            {"the_switch_waits_for_the_unread_post", t_the_switch_waits_for_the_unread_post},
            {"a_disabled_channel_waits_for_the_unread_post", t_a_disabled_channel_waits_for_the_unread},
            {"a_missing_key_waits_for_the_unread_post", t_a_missing_key_waits_for_the_unread_post},
            {"a_post_planned_for_later_is_waited_for", t_a_post_planned_for_later_is_waited_for},
            {"the_weeks_row_of_a_waiting_post_is_walked_to_the_end", t_the_weeks_row_of_a_waiting_post_is_walked_to_the_end},
            {"a_planned_text_is_not_let_out_before_it_is_read", t_a_planned_text_is_not_let_out_before_it_is_read},
            {"the_row_names_edit_only_where_the_post_can_be_changed", t_the_row_names_edit_only_where_the_post_can_be_changed},
            {"a_week_that_changed_after_the_look_is_shown_again", t_a_week_that_changed_after_the_look_is_shown_again},
            {"without_the_line_the_sheet_is_the_one_from_before", t_without_the_line_the_sheet_is_the_one_from_before},
            {"a_second_move_ends_the_sheet_that_already_had_a_line", t_a_second_move_ends_the_sheet_that_already_had_a_line},
            {"time_alone_changes_neither_line_nor_hash", t_time_alone_changes_neither_line_nor_hash},
            {"a_move_after_the_approval_takes_the_yes", t_a_move_after_the_approval_takes_the_yes},
            {"approve_period_takes_the_same_sheet_only", t_approve_period_takes_the_same_sheet_only},
            {"the_line_names_a_new_end_and_a_new_name", t_the_line_names_a_new_end_and_a_new_name},
            {"a_thirty_third_post_is_never_silent_and_a_passed_week_makes_room",
             t_a_thirty_third_post_is_never_silent_and_a_passed_week_makes_room},
            {"a_move_and_back_closes_the_row", t_a_move_and_back_closes_the_row},
            {"a_change_of_another_brand_is_listed_with_its_brand", t_a_change_of_another_brand_is_listed_with_its_brand},
            {"a_move_between_writing_and_approval_is_named", t_a_move_between_writing_and_approval_is_named},
            {"an_event_that_leaves_the_week_gives_a_row", t_an_event_that_leaves_the_week_gives_a_row},
            {"an_event_hidden_after_writing_is_not_named", t_an_event_hidden_after_writing_is_not_named},
            {"an_event_never_public_gives_no_row", t_an_event_never_public_gives_no_row},
            {"a_rejected_new_text_leaves_the_row_of_the_text_online", t_a_rejected_new_text_leaves_the_row_of_the_text_online},
            {"a_rejected_text_that_never_went_out_leaves_no_row", t_a_rejected_text_that_never_went_out_leaves_no_row},
            {"an_online_post_keeps_the_row_until_the_new_text_is_online",
             t_an_online_post_keeps_the_row_until_the_new_text_is_online})

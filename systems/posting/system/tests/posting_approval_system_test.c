#include <stdio.h>
#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    APPROVAL_SOON = POSTING_BENCH_START_UTC + 50,
    APPROVAL_LATER = POSTING_BENCH_START_UTC + 1000,
    APPROVAL_CHANNELS = 5,
    APPROVAL_GOOGLE = 3
};

static void approval_waits_for_time(ctest_t *test) {
    approval_kit_open(test, APPROVAL_GOOGLE, 0);
    approval_kit_schedule(test, APPROVAL_GOOGLE, APPROVAL_LATER);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 0);
}

static void approval_waits_for_call(ctest_t *test, uint8_t channel) {
    approval_kit_open(test, channel, 0);
    approval_kit_schedule(test, channel, APPROVAL_SOON);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 1);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void approval_nothing_left(ctest_t *test) {
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void t_unchanged_event_still_goes_out(ctest_t *test) {
    approval_waits_for_time(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "https://www.example.test/events/winter-show-01-15/"));
}

static void t_slug_change_stops_a_post_without_a_route(ctest_t *test) {
    approval_waits_for_time(test);
    approval_kit_slug(test, "winter-show-01-16");
    approval_nothing_left(test);
}

static void t_slug_change_stops_a_post_whose_route_was_switched_off(ctest_t *test) {
    editorial_route_set route = {.route_id = 7, .channel = APPROVAL_GOOGLE, .brand = 1, .kind_mask = 1, .lang = {'e', 'n'}};
    approval_kit_open(test, APPROVAL_GOOGLE, 0);
    CHECK_EQ_I64(test, e2e_set_route(approval_kit_bench(), 7, APPROVAL_GOOGLE, "en"), EVSTEP_DONE);
    approval_kit_schedule(test, APPROVAL_GOOGLE, APPROVAL_LATER);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_SET, &route, sizeof route), EVSTEP_DONE);
    approval_kit_slug(test, "winter-show-01-16");
    approval_nothing_left(test);
}

static void t_changed_base_address_stops_the_post(ctest_t *test) {
    approval_waits_for_time(test);
    approval_kit_address(test, APPROVAL_KIT_OTHER_BASE);
    approval_nothing_left(test);
}

static void t_moved_event_stops_the_post(ctest_t *test) {
    approval_waits_for_time(test);
    approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
    approval_nothing_left(test);
}

static void t_slug_change_stops_the_post_between_due_and_call(ctest_t *test) {
    approval_waits_for_call(test, APPROVAL_GOOGLE);
    approval_kit_slug(test, "winter-show-01-16");
    approval_nothing_left(test);
}

static void t_cancelled_event_stops_the_post(ctest_t *test) {
    approval_waits_for_time(test);
    approval_kit_event(test, APPROVAL_KIT_START, 3);
    approval_nothing_left(test);
}

static void t_event_no_longer_published_stops_the_post(ctest_t *test) {
    approval_waits_for_time(test);
    approval_kit_event(test, APPROVAL_KIT_START, 0);
    approval_nothing_left(test);
}

static void t_removed_event_stops_the_post(ctest_t *test) {
    approval_waits_for_time(test);
    approval_kit_remove_event(test);
    approval_nothing_left(test);
}

static void t_unchanged_event_goes_out_on_every_channel(ctest_t *test) {
    for (uint8_t channel = 1; channel <= APPROVAL_CHANNELS; channel++) {
        approval_waits_for_call(test, channel);
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
    }
}

static void t_cancelled_event_stops_every_channel_between_due_and_call(ctest_t *test) {
    for (uint8_t channel = 1; channel <= APPROVAL_CHANNELS; channel++) {
        approval_waits_for_call(test, channel);
        approval_kit_event(test, APPROVAL_KIT_START, 3);
        approval_nothing_left(test);
    }
}

static void t_moved_event_stops_every_channel_between_due_and_call(ctest_t *test) {
    for (uint8_t channel = 1; channel <= APPROVAL_CHANNELS; channel++) {
        approval_waits_for_call(test, channel);
        approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
        approval_nothing_left(test);
    }
}

static void t_removed_event_stops_every_channel_between_due_and_call(ctest_t *test) {
    for (uint8_t channel = 1; channel <= APPROVAL_CHANNELS; channel++) {
        approval_waits_for_call(test, channel);
        approval_kit_remove_event(test);
        approval_nothing_left(test);
    }
}

static const char *const APPROVAL_LIVE_BODIES[APPROVAL_CHANNELS + 1] = {
    [1] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}",
    [3] = "{\"name\":\"accounts/100001/locations/200002/localPosts/p1\",\"state\":\"LIVE\","
          "\"searchUrl\":\"https://search.example/post/1\"}",
    [4] = "{\"id\":\"101\",\"post_id\":\"100000000001_777\"}"
};

static void approval_goes_live(ctest_t *test, uint8_t channel, uint16_t flags) {
    approval_kit_open(test, channel, flags);
    approval_kit_schedule(test, channel, APPROVAL_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, APPROVAL_LIVE_BODIES[channel]);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void t_live_post_of_a_cancelled_event_can_be_edited(ctest_t *test) {
    for (uint8_t channel = 1; channel <= APPROVAL_CHANNELS; channel++) {
        if (APPROVAL_LIVE_BODIES[channel] == NULL) continue;
        approval_goes_live(test, channel, EDITORIAL_CHAN_CAN_EDIT);
        approval_kit_event(test, APPROVAL_KIT_START, 3);
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Cancelled\""));
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
        CHECK(test, approval_kit_approve(test));
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 2);
        CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Cancelled"));
    }
}

static void t_approval_of_an_edit_never_sends_a_new_post(ctest_t *test) {
    for (uint8_t channel = 1; channel <= APPROVAL_CHANNELS; channel++) {
        if (APPROVAL_LIVE_BODIES[channel] == NULL) continue;
        approval_goes_live(test, channel, EDITORIAL_CHAN_CAN_EDIT);
        approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
        approval_kit_run_to_call(test);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Changed\""));
        CHECK(test, approval_kit_approve(test));
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 2);
        CHECK(test, approval_kit_repeat_call(CHANNELS_OP_EDIT));
        CHECK_EQ_U64(test, approval_kit_calls(), 3);
        CHECK(test, approval_kit_repeat_call(CHANNELS_OP_SEND));
        CHECK_EQ_U64(test, approval_kit_calls(), 3);
    }
}

static void t_an_edit_is_checked_again_before_each_call(ctest_t *test) {
    for (uint8_t channel = 1; channel <= APPROVAL_CHANNELS; channel++) {
        if (APPROVAL_LIVE_BODIES[channel] == NULL) continue;
        approval_goes_live(test, channel, EDITORIAL_CHAN_CAN_EDIT);
        approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
        approval_kit_run_to_call(test);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Changed\""));
        CHECK(test, approval_kit_approve(test));
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 2);
        approval_kit_event(test, APPROVAL_KIT_START + 7200, 1);
        CHECK(test, approval_kit_repeat_call(CHANNELS_OP_EDIT));
        CHECK_EQ_U64(test, approval_kit_calls(), 2);
    }
}

static void t_an_approval_of_an_older_address_is_not_taken(ctest_t *test) {
    editorial_approve_wanted wanted = {.revision = 1, .person = APPROVAL_KIT_PERSON, .actor = EDITORIAL_ORIGIN_PERSON};
    static posting_content_approval found;
    approval_kit_open(test, APPROVAL_GOOGLE, 0);
    approval_kit_draft(test, APPROVAL_GOOGLE);
    memcpy(wanted.post_id, approval_kit_post()->post_id, sizeof wanted.post_id);
    CHECK(test, posting_content_approval_of(posting_bench_content(approval_kit_bench()), wanted.post_id, &found));
    memcpy(wanted.content_hash, found.hash, sizeof wanted.content_hash);
    approval_kit_slug(test, "winter-show-01-16");
    CHECK_EQ_I64(test, posting_bench_approve_ex(approval_kit_bench(), &wanted), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 0);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_REJECTED), 1);
    approval_kit_slug(test, "winter-show-01-15");
    CHECK_EQ_I64(test, posting_bench_approve_ex(approval_kit_bench(), &wanted), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 1);
}

static void t_edit_approved_while_cancelled_is_never_planned(ctest_t *test) {
    editorial_schedule_wanted plan = {.due_utc = APPROVAL_SOON + 4000, .revision = 2, .channel = 1,
                                      .actor = EDITORIAL_ORIGIN_PERSON};
    uint32_t planned;
    approval_goes_live(test, 1, EDITORIAL_CHAN_CAN_EDIT);
    approval_kit_event(test, APPROVAL_KIT_START, 3);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Cancelled\""));
    CHECK(test, approval_kit_approve(test));
    approval_kit_event(test, APPROVAL_KIT_START, 1);
    planned = approval_kit_count(EDITORIAL_POST_SCHEDULED);
    memcpy(plan.post_id, approval_kit_post()->post_id, sizeof plan.post_id);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_SCHEDULE_WANTED, &plan, sizeof plan), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_SCHEDULED), planned);
}

static void t_one_tick_marks_four_posts_and_the_next_the_rest(ctest_t *test) {
    e2e_post_spec spec = {.due_utc = APPROVAL_SOON + 9000, .text = "Come and dance", .channel = APPROVAL_GOOGLE, .mode = 1};
    approval_kit_open(test, APPROVAL_GOOGLE, 0);
    for (uint32_t post = 0; post < 6; post++) {
        spec.num = 101u + post;
        approval_kit_slug_of(test, spec.num, "winter-show");
        CHECK_EQ_I64(test, e2e_schedule_to_due(approval_kit_bench(), &spec), EVSTEP_DONE);
    }
    approval_kit_address(test, APPROVAL_KIT_OTHER_BASE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_STALE), 0);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_STALE), 4);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_STALE), 6);
}

static void t_live_post_of_a_cancelled_event_can_be_deleted(ctest_t *test) {
    approval_goes_live(test, 1, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    approval_kit_event(test, APPROVAL_KIT_START, 3);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/deleteMessage"));
}

static uint32_t approval_drafted_without_an_event(ctest_t *test, uint8_t origin) {
    static uint8_t draft_bytes[sizeof(editorial_draft_wanted) + 4u];
    editorial_draft_wanted draft = {.event_start_utc = APPROVAL_KIT_START, .revision = 1, .text_bytes = 4, .channel = 1,
                                    .brand = 1, .lang = {'e', 'n'}, .origin = origin, .actor = origin};
    if (origin == EDITORIAL_ORIGIN_PERSON) draft.editor = APPROVAL_KIT_PERSON;
    posting_bench_id(draft.post_id, 0x10u, 77);
    posting_approval_mark_no_event(draft.event_id);
    memcpy(draft_bytes, &draft, sizeof draft);
    memcpy(draft_bytes + sizeof draft, "Text", 4);
    approval_kit_open(test, 1, 0);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_DRAFT_WANTED, draft_bytes, sizeof draft_bytes),
                 EVSTEP_DONE);
    return approval_kit_count(EDITORIAL_POST_DRAFTED);
}

static void t_only_a_person_writes_a_post_without_an_event(ctest_t *test) {
    CHECK_EQ_U64(test, approval_drafted_without_an_event(test, EDITORIAL_ORIGIN_PERSON), 1);
    CHECK_EQ_U64(test, approval_drafted_without_an_event(test, EDITORIAL_ORIGIN_SYSTEM), 0);
}

static void t_stopped_post_stays_stopped_after_a_restart(ctest_t *test) {
    approval_waits_for_call(test, APPROVAL_GOOGLE);
    approval_kit_event(test, APPROVAL_KIT_START, 3);
    CHECK(test, posting_bench_restart(approval_kit_bench()));
    approval_nothing_left(test);
}

static void period_of_the_draft(ctest_t *test) {
    static const char label[] = "content_hash: ";
    static char args[512];
    const posts_entry *post = approval_kit_post();
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    const char *found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    (void)snprintf(args, sizeof args, "{\"from_utc\":1,\"to_utc\":4102444800,\"items\":[{\"post_id\":"
                   "\"100000000000000000000000000000%02x\",\"content_hash\":\"%.64s\"}]}", post->post_id[15],
                   found + strlen(label));
    (void)approval_kit_tool(test, POSTING_TOOL_APPROVE_PERIOD, args);
    e2e_drain_editorial(approval_kit_bench(), 6);
}

static void period_draft_with_term(ctest_t *test, const char *term) {
    static _Alignas(8) unsigned char room[EDITORIAL_RULE_TERM_BYTES + EDITORIAL_RULE_TERM_MAX];
    const editorial_rule_week_batch week = {.channel = 1u, .enabled = 1u};
    editorial_rule_term rule = {0};
    const size_t len = strlen(term);
    approval_kit_open(test, 1, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_WEEK_BATCH_SET, &week, sizeof week), EVSTEP_DONE);
    memcpy(&rule.term_bytes, &len, sizeof rule.term_bytes);
    memcpy(room, &rule, EDITORIAL_RULE_TERM_BYTES);
    memcpy(room + EDITORIAL_RULE_TERM_BYTES, term, len);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_ADDED, room,
                                          (uint32_t)(EDITORIAL_RULE_TERM_BYTES + len)), EVSTEP_DONE);
    approval_kit_draft(test, 1);
    period_of_the_draft(test);
}

static void t_a_week_approval_refuses_a_draft_with_a_term(ctest_t *test) {
    period_draft_with_term(test, "dance");
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 0u);
}

static void t_a_week_approval_takes_the_draft_without_it(ctest_t *test) {
    period_draft_with_term(test, "casino");
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 1u);
}

static void t_renamed_event_stops_the_google_post(ctest_t *test) {
    approval_waits_for_call(test, APPROVAL_GOOGLE);
    approval_kit_name(test, "Winter Casino Show");
    approval_nothing_left(test);
}

static void approval_restrict(ctest_t *test, const char *term) {
    static _Alignas(8) unsigned char room[EDITORIAL_RULE_TERM_BYTES + EDITORIAL_RULE_TERM_MAX];
    editorial_rule_term rule = {0};
    const size_t len = strlen(term);
    memcpy(&rule.term_bytes, &len, sizeof rule.term_bytes);
    memcpy(room, &rule, EDITORIAL_RULE_TERM_BYTES);
    memcpy(room + EDITORIAL_RULE_TERM_BYTES, term, len);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_ADDED, room,
                                          (uint32_t)(EDITORIAL_RULE_TERM_BYTES + len)), EVSTEP_DONE);
}

static void approval_draft_with_words(ctest_t *test, uint8_t channel, const char *name, const char *slug) {
    approval_kit_open(test, channel, 0);
    approval_kit_name(test, name);
    approval_kit_slug(test, slug);
    approval_restrict(test, "casino");
    approval_restrict(test, "free drinks");
    approval_kit_draft(test, channel);
}

static void t_a_week_approval_names_the_field_in_its_line(ctest_t *test) {
    approval_draft_with_words(test, APPROVAL_GOOGLE, "Winter Casino Show", "winter-show-01-15");
    period_of_the_draft(test);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 0u);
    CHECK(test, approval_kit_says("the event's name"));
}

CTEST_SUITE("posting_approval_system",
            {"a_week_approval_names_the_field_in_its_line",
             t_a_week_approval_names_the_field_in_its_line},
            {"renamed_event_stops_the_google_post", t_renamed_event_stops_the_google_post},
            {"a_week_approval_refuses_a_draft_with_a_term", t_a_week_approval_refuses_a_draft_with_a_term},
            {"a_week_approval_takes_the_draft_without_it", t_a_week_approval_takes_the_draft_without_it},
            {"unchanged_event_still_goes_out", t_unchanged_event_still_goes_out},
            {"slug_change_stops_a_post_without_a_route", t_slug_change_stops_a_post_without_a_route},
            {"slug_change_stops_a_post_whose_route_was_switched_off",
             t_slug_change_stops_a_post_whose_route_was_switched_off},
            {"changed_base_address_stops_the_post", t_changed_base_address_stops_the_post},
            {"moved_event_stops_the_post", t_moved_event_stops_the_post},
            {"slug_change_stops_the_post_between_due_and_call", t_slug_change_stops_the_post_between_due_and_call},
            {"cancelled_event_stops_the_post", t_cancelled_event_stops_the_post},
            {"event_no_longer_published_stops_the_post", t_event_no_longer_published_stops_the_post},
            {"removed_event_stops_the_post", t_removed_event_stops_the_post},
            {"unchanged_event_goes_out_on_every_channel", t_unchanged_event_goes_out_on_every_channel},
            {"cancelled_event_stops_every_channel_between_due_and_call",
             t_cancelled_event_stops_every_channel_between_due_and_call},
            {"moved_event_stops_every_channel_between_due_and_call",
             t_moved_event_stops_every_channel_between_due_and_call},
            {"removed_event_stops_every_channel_between_due_and_call",
             t_removed_event_stops_every_channel_between_due_and_call},
            {"live_post_of_a_cancelled_event_can_be_edited", t_live_post_of_a_cancelled_event_can_be_edited},
            {"approval_of_an_edit_never_sends_a_new_post", t_approval_of_an_edit_never_sends_a_new_post},
            {"an_edit_is_checked_again_before_each_call", t_an_edit_is_checked_again_before_each_call},
            {"an_approval_of_an_older_address_is_not_taken", t_an_approval_of_an_older_address_is_not_taken},
            {"edit_approved_while_cancelled_is_never_planned",
             t_edit_approved_while_cancelled_is_never_planned},
            {"one_tick_marks_four_posts_and_the_next_the_rest", t_one_tick_marks_four_posts_and_the_next_the_rest},
            {"live_post_of_a_cancelled_event_can_be_deleted", t_live_post_of_a_cancelled_event_can_be_deleted},
            {"only_a_person_writes_a_post_without_an_event", t_only_a_person_writes_a_post_without_an_event},
            {"stopped_post_stays_stopped_after_a_restart", t_stopped_post_stays_stopped_after_a_restart})

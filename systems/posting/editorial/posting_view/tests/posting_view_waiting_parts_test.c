#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

static posting_view_bench posting_view_parts_bench;
static posting_view_order posting_view_parts_order;
static posting_approve_ask posting_view_parts_ask;
static char posting_view_parts_with[2048];
static char posting_view_parts_plain[2048];

typedef struct posting_view_parts_expect {
    const char *reason;
    const char *action;
    const char *todo;
    const char *pub_id;
    const char *proposed;
    const char *channel;
    uint8_t want_twice;
    uint8_t reserved[7];
} posting_view_parts_expect;

static posting_view_facts posting_view_parts_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(),
                                .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(),
                                .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(),
                                .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(),
                                .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(),
                                .order = &posting_view_parts_order,
                                .approve_ask = &posting_view_parts_ask,
                                .now_utc = POSTING_VIEW_WAIT_KIT_NOW};
}

static void posting_view_parts_check_one(ctest_t *test, const posting_view_buf *buf, posting_part part, const char *want) {
    core_str_t got = posting_view_buf_part_of(buf, part);
    size_t want_len = want == NULL ? 0u : strlen(want);
    CHECK_EQ_U64(test, got.len, want_len);
    if (want_len == 0u) return;
    CHECK(test, got.ptr != NULL && memcmp(got.ptr, want, want_len) == 0);
}

static void posting_view_parts_run(ctest_t *test, const posting_order_key *item, const posting_when_plan *plan,
                                   const posting_view_parts_expect *expect) {
    posting_view_facts facts = posting_view_parts_facts();
    posting_parts parts = {0};
    posting_view_buf with_buf = {.data = posting_view_parts_with, .cap = sizeof posting_view_parts_with - 1u, .parts = &parts};
    posting_view_buf plain_buf = {.data = posting_view_parts_plain, .cap = sizeof posting_view_parts_plain - 1u};
    posting_view_fill_wait_row(&facts, item, plan, &with_buf);
    posting_view_fill_wait_row(&facts, item, plan, &plain_buf);
    CHECK(test, !with_buf.overflow && !plain_buf.overflow);
    CHECK_EQ_U64(test, with_buf.used, plain_buf.used);
    CHECK(test, memcmp(posting_view_parts_with, posting_view_parts_plain, with_buf.used) == 0);
    CHECK_EQ_U64(test, parts.twice, expect->want_twice);
    posting_view_parts_check_one(test, &with_buf, POSTING_PART_REASON, expect->reason);
    posting_view_parts_check_one(test, &with_buf, POSTING_PART_ACTION, expect->action);
    posting_view_parts_check_one(test, &with_buf, POSTING_PART_DO, expect->todo);
    posting_view_parts_check_one(test, &with_buf, POSTING_PART_PUB, expect->pub_id);
    posting_view_parts_check_one(test, &with_buf, POSTING_PART_PROPOSED, expect->proposed);
    posting_view_parts_check_one(test, &with_buf, POSTING_PART_CHANNEL, expect->channel);
}

static void posting_view_parts_open(ctest_t *test) {
    memset(&posting_view_parts_order, 0, sizeof posting_view_parts_order);
    posting_approve_reset(&posting_view_parts_ask);
    CHECK(test, posting_view_wait_kit_open(&posting_view_parts_bench));
}

static void t_waiting_parts_text_groups(ctest_t *test) {
    posting_order_key item = {.kind = POSTING_VIEW_ROW_POST, .slot = 0u};
    posting_when_plan none = {0};
    posting_view_parts_expect pic = {.reason = "a picture is missing: this channel needs one, the post has none",
                                     .action = "show",
                                     .todo = "put the picture into the event's page in the calendar; the draft follows by itself, then approve it",
                                     .channel = "news"};
    posting_view_parts_expect draft = {.action = "show",
                                       .todo = "look at it with show; `approve` refuses this post now, and show says why"};
    posting_view_parts_expect stale = {.action = "edit"};
    posting_view_parts_expect kept = {.action = "show"};
    posting_view_parts_expect begun = {.reason = "not sent: the event has begun", .action = "none",
                                       .todo = "nothing, this row ends with the event"};
    posting_view_parts_open(test);
    posting_view_wait_kit_text_row(1u, POSTING_VIEW_GROUP_PICTURES);
    posting_view_parts_run(test, &item, &none, &pic);
    posting_view_parts_open(test);
    posting_view_wait_kit_text_row(2u, POSTING_VIEW_GROUP_DRAFTS);
    posting_view_parts_run(test, &item, &none, &draft);
    posting_view_parts_open(test);
    posting_view_wait_kit_text_row(3u, POSTING_VIEW_GROUP_STALE);
    posting_view_parts_run(test, &item, &none, &stale);
    posting_view_parts_open(test);
    posting_view_wait_kit_text_row(4u, POSTING_VIEW_GROUP_KEPT);
    posting_view_parts_run(test, &item, &none, &kept);
    posting_view_parts_open(test);
    posting_view_wait_kit_text_row(5u, POSTING_VIEW_GROUP_BEGUN);
    posting_view_parts_run(test, &item, &none, &begun);
}

static void t_waiting_parts_held_and_post_states(ctest_t *test) {
    posting_order_key held_item = {.kind = POSTING_VIEW_ROW_HELD, .slot = 0u};
    posting_order_key post_item = {.kind = POSTING_VIEW_ROW_POST, .slot = 0u};
    posting_when_plan none = {0};
    posting_view_parts_expect held = {.reason = "held for the week's batch: 1 of 2 approved", .action = "show",
                                      .todo = "this post is approved already and waits for post 10000000000000000000000000000002:"
                                              " do first what its own row says, or withdraw it"};
    posting_view_parts_expect missed = {.action = "schedule",
                                        .todo = "schedule it again with at=now or a new time, or withdraw it"};
    posting_view_parts_expect lost = {.action = "edit"};
    posting_view_parts_expect no_time = {.action = "schedule"};
    posting_view_parts_open(test);
    CHECK_EQ_U64(test, rules_apply_week_batch(posting_view_bench_rules(), 1u, 1u), RULES_OK);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_APPROVED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    memcpy(posting_view_bench_posts()->entries[1].event_id, posting_view_bench_posts()->entries[0].event_id, EDITORIAL_ID_BYTES);
    posting_view_parts_run(test, &held_item, &none, &held);
    posting_view_parts_open(test);
    posting_view_wait_kit_state_row(1u, POSTING_VIEW_GROUP_MISSED);
    posting_view_parts_order.post_told[0] = POSTING_ALERT_POST_MISSED;
    posting_view_parts_run(test, &post_item, &none, &missed);
    posting_view_parts_open(test);
    posting_view_wait_kit_state_row(2u, POSTING_VIEW_GROUP_LOST);
    posting_view_parts_order.post_told[0] = POSTING_ALERT_APPROVAL_LOST;
    posting_view_parts_run(test, &post_item, &none, &lost);
    posting_view_parts_open(test);
    posting_view_wait_kit_state_row(3u, POSTING_VIEW_GROUP_NO_TIME);
    posting_view_parts_run(test, &post_item, &none, &no_time);
}

static void t_waiting_parts_pub_groups(ctest_t *test) {
    posting_order_key item = {.kind = POSTING_VIEW_ROW_PUB, .slot = 0u};
    posting_when_plan none = {0};
    posting_view_parts_expect challenge = {.action = "complete_challenge"};
    posting_view_parts_expect unknown = {
        .reason = "the channel's answer was lost; the old text is online, the new one may be",
        .action = "resolve",
        .todo = "nothing yet: wait a minute, then call alerts again; it then names resolve to settle this"};
    posting_view_parts_expect pack = {.action = "manual_posted",
                                      .todo = "post it by hand, manual_pack shows it; then call manual_posted,"
                                              " or manual_skip if it will not be posted"};
    posting_view_parts_open(test);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(1u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_CHALLENGE);
    posting_view_parts_run(test, &item, &none, &challenge);
    posting_view_parts_open(test);
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(2u, 1u, EDITORIAL_PUB_UNKNOWN_STATE, 0u);
    posting_view_parts_run(test, &item, &none, &unknown);
    posting_view_parts_open(test);
    posting_view_wait_kit_post(3u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(3u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_MANUAL);
    posting_view_parts_order.pub_waits[0] = POSTING_VIEW_GROUP_PACKS;
    posting_view_parts_run(test, &item, &none, &pack);
}

static void t_waiting_parts_desk_and_failed(ctest_t *test) {
    posting_order_key item = {.kind = POSTING_VIEW_ROW_PUB, .slot = 0u};
    posting_when_plan none = {0};
    posting_view_parts_expect desk = {.reason = "desk_content (do=x reason=y action=z)", .action = "fix_desk_content"};
    posting_view_parts_expect failed = {.reason = "remote refused", .action = "show"};
    posting_view_parts_open(test);
    posting_view_wait_kit_post(4u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(4u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_DESK_CONTENT);
    posting_view_wait_kit_pub_text(0u, "do=x reason=y action=z");
    posting_view_parts_run(test, &item, &none, &desk);
    posting_view_parts_open(test);
    posting_view_wait_kit_post(5u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(5u, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
    posting_view_wait_kit_pub_text(0u, "remote refused");
    posting_view_parts_run(test, &item, &none, &failed);
}

static void t_waiting_parts_stopped(ctest_t *test) {
    posting_order_key item = {.kind = POSTING_VIEW_ROW_PUB, .slot = 0u};
    posting_when_plan none = {0};
    posting_view_parts_expect halted = {.action = "switch_set", .channel = "1",
                                        .want_twice = (uint8_t)(1u << POSTING_PART_CHANNEL)};
    posting_view_parts_expect paused = {.action = "none", .channel = "news",
                                        .todo = "nothing: Simple sends the post by itself after the pause,"
                                                " if it is not more than 6 h late by then"};
    posting_view_parts_expect queued = {.action = "none", .channel = "news",
                                        .todo = "nothing: Simple sends the post by itself after the pause,"
                                                " if it is not more than 6 h late by then and the channel is still on;"
                                                " to stop it, withdraw it"};
    posting_view_parts_expect disabled = {.action = "channel_set", .channel = "1",
                                          .todo = "enable the channel again, then switch it on with switch_set: then it goes out by itself,"
                                                  " if it is not more than 6 h late by then",
                                          .want_twice = (uint8_t)(1u << POSTING_PART_CHANNEL)};
    posting_view_parts_open(test);
    posting_view_wait_kit_seed_stopped(1u, POSTING_VIEW_WAIT_KIT_STOP_HALTED);
    posting_view_parts_run(test, &item, &none, &halted);
    posting_view_parts_open(test);
    posting_view_wait_kit_seed_stopped(2u, POSTING_VIEW_WAIT_KIT_STOP_PAUSED);
    posting_view_parts_run(test, &item, &none, &paused);
    posting_view_parts_open(test);
    posting_view_wait_kit_seed_stopped(3u, POSTING_VIEW_WAIT_KIT_STOP_QUEUED);
    posting_view_parts_run(test, &item, &none, &queued);
    posting_view_parts_open(test);
    posting_view_wait_kit_seed_stopped(4u, POSTING_VIEW_WAIT_KIT_STOP_DISABLED);
    posting_view_parts_run(test, &item, &none, &disabled);
}

static void t_waiting_parts_leaving(ctest_t *test) {
    posting_order_key item = {.kind = POSTING_VIEW_ROW_PUB, .slot = 0u};
    posting_when_plan none = {0};
    posting_view_parts_expect leaving = {.action = "resolve", .pub_id = "30000000000000000000000000000001",
                                         .todo = "delete it there by hand, then call resolve with outcome not_online",
                                         .channel = "news"};
    posting_view_parts_open(test);
    posting_view_wait_kit_seed_leaving(1u, POSTING_VIEW_WAIT_KIT_LEAVE_OFF);
    posting_view_parts_run(test, &item, &none, &leaving);
}

static void t_waiting_parts_nowhere_and_held_back(ctest_t *test) {
    posting_order_key item = {.kind = POSTING_VIEW_ROW_POST, .slot = 0u};
    posting_when_plan none = {0};
    posting_view_parts_expect nowhere = {.reason = "this post goes nowhere: channel 1 has no default destination",
                                         .action = "route_ids_set", .channel = "1",
                                         .todo = "set it with route_ids_set, route_id 0 and channel 1,"
                                                 " then the post goes out at its time"};
    posting_view_parts_expect held_back = {.reason = "this channel has another destination since then,"
                                                     " so Simple cannot change the old post",
                                           .action = "reject",
                                           .todo = "if the old text is right, or you correct it there by hand, call reject;"
                                                   " if the destination was changed by mistake, set it again with route_ids_set,"
                                                   " that holds for every post that goes there; then call reject, edit and approve"};
    posting_view_parts_open(test);
    posting_view_wait_kit_seed_nowhere(1u, false);
    posting_view_parts_order.post_waits[0] = POSTING_VIEW_GROUP_NOWHERE;
    posting_view_parts_run(test, &item, &none, &nowhere);
    posting_view_parts_open(test);
    posting_view_wait_kit_seed_held_back(2u);
    posting_view_parts_order.post_waits[0] = POSTING_VIEW_GROUP_HELD_BACK;
    posting_view_parts_run(test, &item, &none, &held_back);
}

static void t_waiting_parts_quiet_day(ctest_t *test) {
    posting_parts quiet_parts = {0};
    posting_view_buf quiet_buf = {.data = posting_view_parts_with, .cap = sizeof posting_view_parts_with - 1u, .parts = &quiet_parts};
    posting_view_parts_open(test);
    posting_view_wait_kit_fill_quiet(&quiet_buf, false);
    posting_view_parts_check_one(test, &quiet_buf, POSTING_PART_REASON,
                                 "its day became a quiet day after its time was set, so it does not go out on that day");
    posting_view_parts_check_one(test, &quiet_buf, POSTING_PART_ACTION, "withdraw");
    posting_view_parts_check_one(test, &quiet_buf, POSTING_PART_DO, "withdraw it, or schedule it for a day that is not quiet");
    CHECK_EQ_U64(test, quiet_parts.twice, 0u);
    posting_view_parts_open(test);
    quiet_parts = (posting_parts){0};
    quiet_buf = (posting_view_buf){.data = posting_view_parts_with, .cap = sizeof posting_view_parts_with - 1u, .parts = &quiet_parts};
    posting_view_wait_kit_fill_quiet(&quiet_buf, true);
    posting_view_parts_check_one(test, &quiet_buf, POSTING_PART_ACTION, "withdraw");
    posting_view_parts_check_one(test, &quiet_buf, POSTING_PART_DO,
                                 "today became a quiet day, so it does not go out unless that is taken back: withdraw it;"
                                 " to post it on another day, then call edit, approve and schedule");
    CHECK_EQ_U64(test, quiet_parts.twice, 0u);
}

static void t_waiting_parts_proposed_typed_title_and_side(ctest_t *test) {
    posting_order_key post_item = {.kind = POSTING_VIEW_ROW_POST, .slot = 0u};
    posting_order_key pub_item = {.kind = POSTING_VIEW_ROW_PUB, .slot = 0u};
    posting_when_moment leaves = {.year = 2027u, .month = 1u, .day = 25u, .hour = 7u, .minute = 0u};
    posting_when_moment whole = {.year = 2027u, .month = 1u, .day = 24u, .hour = 9u, .minute = 0u};
    posting_when_plan plan_time = {.kind = POSTING_WHEN_PLAN_TIME, .leaves = leaves};
    posting_when_plan plan_week = {.kind = POSTING_WHEN_PLAN_HELD, .leaves = leaves, .whole_week = whole, .has_whole_week = 1u};
    posting_when_plan plan_none = {.kind = POSTING_WHEN_PLAN_NO_TIME};
    posting_view_parts_expect exp_time = {.action = "show",
                                          .todo = "look at it with show; `approve` refuses this post now, and show says why",
                                          .proposed = "2027-01-25 07:00"};
    posting_view_parts_expect exp_week = {.action = "show",
                                          .todo = "look at it with show; `approve` refuses this post now, and show says why",
                                          .proposed = "2027-01-24 09:00 with the whole week, at the latest 2027-01-25 07:00"};
    posting_view_parts_expect exp_none = {.action = "show",
                                          .todo = "look at it with show; `approve` refuses this post now, and show says why",
                                          .proposed = "no free time is left before the start"};
    posting_view_parts_expect exp_side = {.reason = "side refusal", .action = "show", .channel = "side"};
    posting_view_parts_open(test);
    posting_view_wait_kit_event(1u, POSTING_VIEW_WAIT_KIT_DAY, "Show do=x reason=y action=z");
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_parts_run(test, &post_item, &plan_time, &exp_time);
    posting_view_parts_run(test, &post_item, &plan_week, &exp_week);
    posting_view_parts_run(test, &post_item, &plan_none, &exp_none);
    posting_view_parts_open(test);
    posting_view_wait_kit_seed_side_note(3u, 1u);
    posting_view_parts_run(test, &pub_item, &plan_none, &exp_side);
}

CTEST_SUITE("posting_view_waiting_parts",
            {"text_groups", t_waiting_parts_text_groups},
            {"held_and_post_states", t_waiting_parts_held_and_post_states},
            {"pub_groups", t_waiting_parts_pub_groups},
            {"desk_and_failed", t_waiting_parts_desk_and_failed},
            {"stopped", t_waiting_parts_stopped},
            {"leaving", t_waiting_parts_leaving},
            {"nowhere_and_held_back", t_waiting_parts_nowhere_and_held_back},
            {"quiet_day", t_waiting_parts_quiet_day},
            {"proposed_typed_title_and_side", t_waiting_parts_proposed_typed_title_and_side})

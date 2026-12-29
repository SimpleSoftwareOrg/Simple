#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

static posting_view_bench posting_view_gold_bench;
static char posting_view_gold_row[2048];

static void posting_view_gold_expect(ctest_t *test, const char *expected) {
    CHECK(test, posting_view_wait_kit_render(&posting_view_gold_bench, 0u, 16u));
    CHECK_EQ_STR(test, posting_view_gold_bench.rendered, expected);
}

static void t_waiting_golden_no_row(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_gold_expect(test, "waiting: 0\n");
}

static void t_waiting_golden_text_groups(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_text_row(1u, POSTING_VIEW_GROUP_PICTURES);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000001 rev=1 ch=1 state=draft ts=1800000001 action=show"
        " reason=a picture is missing: this channel needs one, the post has none"
        " do=put the picture into the event's page in the calendar; the draft follows by itself, then approve it"
        " channel=news date=2027-01-16 08:00 title=Pic Show\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_text_row(2u, POSTING_VIEW_GROUP_DRAFTS);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000002 rev=1 ch=1 state=draft ts=1800000002 action=show"
        " do=look at it with show; `approve` refuses this post now, and show says why"
        " date=2027-01-16 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_text_row(3u, POSTING_VIEW_GROUP_STALE);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000003 rev=1 ch=1 state=stale ts=1800000003 action=edit"
        " date=2027-01-16 08:00 title=(event not known)\n");
}

static void t_waiting_golden_kept_and_begun(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_text_row(4u, POSTING_VIEW_GROUP_KEPT);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000004 rev=1 ch=1 state=stale ts=1800000004 action=show"
        " date=2027-01-16 08:00 title=(written by a person)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_text_row(5u, POSTING_VIEW_GROUP_BEGUN);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000005 rev=1 ch=1 state=approved ts=1800000005"
        " reason=not sent: the event has begun action=none do=nothing, this row ends with the event"
        " date=2027-01-15 07:59 title=(event not known)\n");
}

static void t_waiting_golden_held_and_state_groups(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    CHECK_EQ_U64(test, rules_apply_week_batch(posting_view_bench_rules(), 1u, 1u), RULES_OK);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_APPROVED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_bench_posts()->entries[1].event_start_utc = POSTING_VIEW_WAIT_KIT_NOW + POSTING_VIEW_WAIT_KIT_DAY;
    memcpy(posting_view_bench_posts()->entries[1].event_id, posting_view_bench_posts()->entries[0].event_id, EDITORIAL_ID_BYTES);
    posting_view_gold_expect(test,
        "waiting: 2\n"
        "pub 5bff8bc9db682be8c4759018a575fbdb post=10000000000000000000000000000001 rev=1 ch=1 state=held"
        " action=show post_id=10000000000000000000000000000002"
        " do=this post is approved already and waits for post 10000000000000000000000000000002: do first what its own row says, or withdraw it"
        " reason=held for the week's batch: 1 of 2 approved date=2027-01-16 08:00 title=(event not known)\n"
        "post 10000000000000000000000000000002 rev=1 ch=1 state=draft ts=1800000002 action=show"
        " do=look at it with show; `approve` refuses this post now, and show says why"
        " proposed=no free time is left before the start"
        " date=2027-01-16 08:00 title=(event not known)\n");
}

static void t_waiting_golden_missed_lost_no_time(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_state_row(1u, POSTING_VIEW_GROUP_MISSED);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000001 rev=1 ch=1 state=missed, planned for 2027-01-15 09:00,"
        " not sent: the server was not running; it was more than 0 h late"
        " action=schedule post_id=10000000000000000000000000000001 do=schedule it again with at=now or a new time, or withdraw it"
        " date=2027-01-16 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_state_row(2u, POSTING_VIEW_GROUP_LOST);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000002 rev=1 ch=1 state=stale ts=1800000002 action=edit"
        " date=2027-01-16 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_state_row(3u, POSTING_VIEW_GROUP_NO_TIME);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000003 rev=1 ch=1 state=approved ts=1800000003 action=schedule"
        " date=2027-01-16 08:00 title=(event not known)\n");
}

static void t_waiting_golden_pub_groups(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(1u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_CHALLENGE);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub 30000000000000000000000000000001 post=10000000000000000000000000000001 rev=1 ch=1"
        " state=waits_person action=complete_challenge date=2027-01-16 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(2u, 1u, EDITORIAL_PUB_UNKNOWN_STATE, 0u);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub 30000000000000000000000000000002 post=10000000000000000000000000000002 rev=1 ch=1"
        " state=unknown action=resolve"
        " reason=the channel's answer was lost; the old text is online, the new one may be"
        " do=nothing yet: wait a minute, then call alerts again; it then names resolve to settle this"
        " date=2027-01-16 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_post(3u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(3u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_MANUAL);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub 30000000000000000000000000000003 post=10000000000000000000000000000003 rev=1 ch=1"
        " state=waits_person action=manual_posted"
        " do=post it by hand, manual_pack shows it; then call manual_posted, or manual_skip if it will not be posted"
        " date=2027-01-16 08:00 title=(event not known)\n");
}

static void t_waiting_golden_desk_note_and_failed(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(1u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_DESK_CONTENT);
    posting_view_wait_kit_pub_text(0u, "2 bad in title");
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub 30000000000000000000000000000001 post=10000000000000000000000000000001 rev=1 ch=1"
        " state=waits_person action=fix_desk_content reason=desk_content (2 bad in title)"
        " date=2027-01-16 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(2u, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
    posting_view_wait_kit_pub_text(0u, "remote refused");
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub 30000000000000000000000000000002 post=10000000000000000000000000000002 rev=1 ch=1"
        " state=failed action=show reason=remote refused"
        " date=2027-01-16 08:00 title=(event not known)\n");
}

static void t_waiting_golden_stopped_reasons(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_stopped(1u, POSTING_VIEW_WAIT_KIT_STOP_HALTED);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub 30000000000000000000000000000001 post=10000000000000000000000000000001 rev=1 ch=1"
        " state=waiting, the channel is stopped: the key is wrong or has expired action=switch_set channel=1"
        " channel=news date=2027-01-16 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_stopped(2u, POSTING_VIEW_WAIT_KIT_STOP_REFRESH);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub 30000000000000000000000000000002 post=10000000000000000000000000000002 rev=1 ch=1"
        " state=waiting, the channel is stopped: a key is missing: the client id, the client secret or the refresh token"
        " action=switch_set channel=1"
        " channel=news date=2027-01-16 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_stopped(3u, POSTING_VIEW_WAIT_KIT_STOP_OFF);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub 30000000000000000000000000000003 post=10000000000000000000000000000003 rev=1 ch=1"
        " state=waits, the channel is switched off action=switch_set channel=1"
        " channel=news date=2027-01-16 08:00 title=(event not known)\n");
}

static void t_waiting_golden_paused_queued_disabled(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_stopped(1u, POSTING_VIEW_WAIT_KIT_STOP_PAUSED);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub 30000000000000000000000000000001 post=10000000000000000000000000000001 rev=1 ch=1"
        " state=waits, the channel asked for a pause action=none"
        " do=nothing: Simple sends the post by itself after the pause, if it is not more than 6 h late by then"
        " channel=news date=2027-01-16 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_stopped(2u, POSTING_VIEW_WAIT_KIT_STOP_QUEUED);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub 30000000000000000000000000000002 post=10000000000000000000000000000002 rev=1 ch=1"
        " state=waits, the bot takes no call for this channel now action=none"
        " do=nothing: Simple sends the post by itself after the pause, if it is not more than 6 h late by then"
        " and the channel is still on; to stop it, withdraw it"
        " channel=news date=2027-01-16 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_stopped(3u, POSTING_VIEW_WAIT_KIT_STOP_DISABLED);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub 30000000000000000000000000000003 post=10000000000000000000000000000003 rev=1 ch=1"
        " state=waits, the channel is disabled action=channel_set channel=1"
        " do=enable the channel again, then switch it on with switch_set: then it goes out by itself, if it is not more than 6 h late by then"
        " channel=news date=2027-01-16 08:00 title=(event not known)\n");
}

static void t_waiting_golden_leaving(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_leaving(1u, POSTING_VIEW_WAIT_KIT_LEAVE_OFF);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub 30000000000000000000000000000001 post=10000000000000000000000000000001 rev=1 ch=1"
        " state=the message is still online, its deletion waits: the channel is switched off"
        " action=resolve pub_id=30000000000000000000000000000001"
        " do=delete it there by hand, then call resolve with outcome not_online"
        " channel=news date=2027-01-16 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_leaving(2u, POSTING_VIEW_WAIT_KIT_LEAVE_PAUSED);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub 30000000000000000000000000000002 post=10000000000000000000000000000002 rev=1 ch=1"
        " state=the message is still online, its deletion waits: the channel asked for a pause"
        " action=resolve pub_id=30000000000000000000000000000002"
        " do=delete it there by hand, then call resolve with outcome not_online"
        " channel=news date=2027-01-16 08:00 title=(event not known)\n");
}

static void t_waiting_golden_nowhere_and_held_back(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_nowhere(1u, false);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000001 rev=1 ch=1 state=approved"
        " reason=this post goes nowhere: channel 1 has no default destination"
        " action=route_ids_set route_id=0 channel=1"
        " do=set it with route_ids_set, route_id 0 and channel 1, then the post goes out at its time"
        " channel_name=news date=2027-01-16 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_held_back(2u);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000002 rev=1 ch=1 state=approved"
        " reason=this channel has another destination since then, so Simple cannot change the old post"
        " action=reject post_id=10000000000000000000000000000002"
        " do=if the old text is right, or you correct it there by hand, call reject; if the destination was changed by mistake,"
        " set it again with route_ids_set, that holds for every post that goes there; then call reject, edit and approve"
        " channel_name=news date=2027-01-16 08:00 title=Held Back\n");
}

static void t_waiting_golden_quiet_day(ctest_t *test) {
    posting_view_buf buf = {.data = posting_view_gold_row, .cap = sizeof posting_view_gold_row - 1u};
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_fill_quiet(&buf, false);
    posting_view_gold_row[buf.used] = '\0';
    CHECK_EQ_STR(test, posting_view_gold_row,
        "post 10000000000000000000000000000001 rev=1 ch=1 state=scheduled"
        " reason=its day became a quiet day after its time was set, so it does not go out on that day"
        " action=withdraw post_id=10000000000000000000000000000001"
        " do=withdraw it, or schedule it for a day that is not quiet"
        " date=2027-01-16 08:00 title=(event not known)\n");
    buf = (posting_view_buf){.data = posting_view_gold_row, .cap = sizeof posting_view_gold_row - 1u};
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_fill_quiet(&buf, true);
    posting_view_gold_row[buf.used] = '\0';
    CHECK_EQ_STR(test, posting_view_gold_row,
        "pub 30000000000000000000000000000001 post=10000000000000000000000000000001 rev=1 ch=1"
        " state=waits, the channel is switched off action=withdraw post_id=10000000000000000000000000000001"
        " do=today became a quiet day, so it does not go out unless that is taken back: withdraw it;"
        " to post it on another day, then call edit, approve and schedule"
        " channel=news date=2027-01-16 08:00 title=(event not known)\n");
}

static void t_waiting_golden_proposed_times(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_plan(POSTING_VIEW_WAIT_KIT_PLAN_TIME);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000001 rev=1 ch=1 state=draft ts=1800000001 action=show"
        " do=look at it with show; `approve` refuses this post now, and show says why"
        " proposed=2027-01-24 09:00 channel=news date=2027-01-25 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_plan(POSTING_VIEW_WAIT_KIT_PLAN_RHYTHM);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000001 rev=1 ch=1 state=draft ts=1800000001 action=show"
        " do=look at it with show; `approve` refuses this post now, and show says why"
        " proposed=2027-01-24 09:00 channel=news date=2027-01-25 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_plan(POSTING_VIEW_WAIT_KIT_PLAN_NO_TIME);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000001 rev=1 ch=1 state=draft ts=1800000001 action=show"
        " do=look at it with show; `approve` refuses this post now, and show says why"
        " proposed=no free time is left before the start channel=news date=2027-01-15 08:30 title=(event not known)\n");
}

static void t_waiting_golden_proposed_held_and_week(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_plan(POSTING_VIEW_WAIT_KIT_PLAN_HELD);
    posting_view_gold_expect(test,
        "waiting: 2\n"
        "post 10000000000000000000000000000001 rev=1 ch=1 state=draft ts=1800000001 action=show"
        " do=look at it with show; `approve` refuses this post now, and show says why"
        " proposed=2027-01-24 09:00 channel=news date=2027-01-25 08:00 title=(event not known)\n"
        "pub 2bb15fb74fab140cd7ad42c7d3ff3b5c post=10000000000000000000000000000002 rev=1 ch=1"
        " state=held action=show post_id=10000000000000000000000000000001"
        " do=this post is approved already and waits for post 10000000000000000000000000000001: do first what its own row says, or withdraw it"
        " reason=held for the week's batch: 1 of 2 approved channel=news date=2027-01-25 08:00 title=(event not known)\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_plan(POSTING_VIEW_WAIT_KIT_PLAN_WHOLE_WEEK);
    posting_view_gold_expect(test,
        "waiting: 2\n"
        "post 10000000000000000000000000000001 rev=1 ch=1 state=draft ts=1800000001 action=show"
        " do=look at it with show; `approve` refuses this post now, and show says why"
        " proposed=2027-01-24 09:00 with the whole week, at the latest 2027-01-25 07:00 channel=news date=2027-01-25 08:00 title=(event not known)\n"
        "post 10000000000000000000000000000002 rev=1 ch=1 state=draft ts=1800000002 action=show"
        " do=look at it with show; `approve` refuses this post now, and show says why"
        " proposed=2027-01-23 09:00 with the whole week, at the latest 2027-01-25 07:00 channel=news date=2027-01-25 08:00 title=(event not known)\n");
}

static void t_waiting_golden_titles_and_side(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_event(1u, POSTING_VIEW_WAIT_KIT_DAY, "Show do=x reason=y action=z");
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000001 rev=1 ch=1 state=draft ts=1800000001 action=show"
        " do=look at it with show; `approve` refuses this post now, and show says why"
        " date=2027-01-16 08:00 title=Show do=x reason=y action=z\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_event(2u, POSTING_VIEW_WAIT_KIT_DAY, "Bad\t\x01\x7fTitle");
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "post 10000000000000000000000000000002 rev=1 ch=1 state=draft ts=1800000002 action=show"
        " do=look at it with show; `approve` refuses this post now, and show says why"
        " date=2027-01-16 08:00 title=Bad   Title\n");
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    posting_view_wait_kit_seed_side_note(3u, 1u);
    posting_view_gold_expect(test,
        "waiting: 1\n"
        "pub d7a3bec892a639b10d83fa0995ccbec6 post=10000000000000000000000000000003 rev=1 ch=1"
        " state=failed action=show reason=side refusal channel=side date=2027-01-16 08:00 title=(event not known)"
        " note=Simple sends nothing to this channel, because its setting alone still says so; to end that call posting_channel_set"
        " with channel=1, mode=1 and its other values as they are; that does not send this post\n");
}

static void t_waiting_golden_page_after_offset(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&posting_view_gold_bench));
    for (uint32_t num = 1u; num <= 17u; num++) {
        posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    }
    CHECK(test, posting_view_wait_kit_render(&posting_view_gold_bench, 16u, 16u));
    CHECK_EQ_STR(test, posting_view_gold_bench.rendered,
        "waiting: 17\n"
        "post 10000000000000000000000000000011 rev=1 ch=1 state=draft ts=1800000017 action=show"
        " do=look at it with show; `approve` refuses this post now, and show says why"
        " date=2027-01-16 08:00 title=(event not known)\n");
}

CTEST_SUITE("posting_view_waiting_golden",
            {"no_row", t_waiting_golden_no_row},
            {"text_groups", t_waiting_golden_text_groups},
            {"kept_and_begun", t_waiting_golden_kept_and_begun},
            {"held_and_state_groups", t_waiting_golden_held_and_state_groups},
            {"missed_lost_no_time", t_waiting_golden_missed_lost_no_time},
            {"pub_groups", t_waiting_golden_pub_groups},
            {"desk_note_and_failed", t_waiting_golden_desk_note_and_failed},
            {"stopped_reasons", t_waiting_golden_stopped_reasons},
            {"paused_queued_disabled", t_waiting_golden_paused_queued_disabled},
            {"leaving", t_waiting_golden_leaving},
            {"nowhere_and_held_back", t_waiting_golden_nowhere_and_held_back},
            {"quiet_day", t_waiting_golden_quiet_day},
            {"proposed_times", t_waiting_golden_proposed_times},
            {"proposed_held_and_week", t_waiting_golden_proposed_held_and_week},
            {"titles_and_side", t_waiting_golden_titles_and_side},
            {"page_after_offset", t_waiting_golden_page_after_offset})

#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/stands_now/stands_now.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum {
    STANDS_CHANNEL = 3,
    STANDS_NOW = 1800000000,
    STANDS_DUE = 1800086400,
    STANDS_START = 1800172800,
    STANDS_PAUSE_S = 3600,
    STANDS_SOON_S = 600,
    STANDS_LIVE_KEY = 2
};

static const uint8_t STANDS_POST[EDITORIAL_ID_BYTES] = {9};
static const uint8_t STANDS_EVENT[EDITORIAL_ID_BYTES] = {7};
static posting_content_state stands_content;
static posting_alerts_state stands_alerts;
static publications_channel stands_channels[EDITORIAL_CHANNELS_MAX];
static goes_out_facts stands_facts;
static rules_state stands_rules;
static goes_out_plan stands_plan;
static char stands_out[1024];
static char stands_where_out[1024];

static const char *const STANDS_EXPECTED[GOES_OUT_WHYS] = {
    [GOES_OUT_BY_ITSELF] = "",
    [GOES_OUT_DISABLED] =
        "nothing goes out while this channel is switched off in its settings; "
        "when it is switched on in time, it goes out by itself on Saturday, 16 January 2027 at 10:00",
    [GOES_OUT_OFF] =
        "nothing goes out while publishing is switched off; "
        "when it is switched on in time, it goes out by itself on Saturday, 16 January 2027 at 10:00",
    [GOES_OUT_STOPPED] =
        "nothing goes out while this channel is stopped, `alerts` says why; "
        "when it runs again in time, it goes out by itself on Saturday, 16 January 2027 at 10:00",
    [GOES_OUT_NO_PLACE] =
        "nothing goes out while no place is set for this post, `route_ids_set` sets one; "
        "when that is done in time, it goes out by itself on Saturday, 16 January 2027 at 10:00",
    [GOES_OUT_OLD_ONLINE] =
        "nothing goes out while the old message of this post may still be online, `alerts` says what to do; "
        "when it is gone in time, it goes out by itself on Saturday, 16 January 2027 at 10:00",
    [GOES_OUT_QUIET_DAY] =
        "nothing goes out: its day became a quiet day after its time was set, so it does not go out on that day",
    [GOES_OUT_PAUSED] =
        "nothing goes out for it: this channel asked for a pause until Friday, 15 January 2027 at 11:00, "
        "and that is too late for this post",
    [GOES_OUT_NO_YES] = "",
    [GOES_OUT_TOO_LONG] =
        "nothing goes out: the text is longer than this channel takes now; "
        "call `withdraw`, then `edit` with a shorter text, then `approve` and `schedule`",
    [GOES_OUT_NO_KEY] =
        "nothing goes out while the key of this channel is missing on the server; "
        "when it is set in time, it goes out by itself on Saturday, 16 January 2027 at 10:00",
    [GOES_OUT_BY_HAND] =
        "this channel is not posted through its API, so somebody has to put it up there",
    [GOES_OUT_AT_THE_DESK] =
        "this channel is not posted through its API, so somebody has to put it up there",
    [GOES_OUT_NOT_ALLOWED] =
        "nothing goes out: the club's rules do not allow a word or a price in this text now; "
        "call `withdraw`, then `edit` with another text, then `approve` and `schedule`",
    [GOES_OUT_LATER] =
        "it goes out later than planned: this channel asked for a pause until Friday, 15 January 2027 at 11:00",
    [GOES_OUT_HANDED_OVER] =
        "nothing goes out: this channel was set to be worked by hand before it left, `alerts` says in a moment what to do"};

static const char *const STANDS_SCHED_EXPECTED[GOES_OUT_WHYS] = {
    [GOES_OUT_BY_ITSELF] = "",
    [GOES_OUT_DISABLED] =
        "nothing goes out while this channel is switched off in its settings; "
        "when it is switched on in time, it goes out by itself at that time.",
    [GOES_OUT_OFF] =
        "nothing goes out while publishing is switched off; "
        "when it is switched on in time, it goes out by itself at that time.",
    [GOES_OUT_STOPPED] =
        "nothing goes out while this channel is stopped, `alerts` says why; "
        "when it runs again in time, it goes out by itself at that time.",
    [GOES_OUT_NO_PLACE] =
        "nothing goes out while no place is set for this post, `route_ids_set` sets one; "
        "when that is done in time, it goes out by itself at that time.",
    [GOES_OUT_OLD_ONLINE] =
        "nothing goes out while the old message of this post may still be online, `alerts` says what to do; "
        "when it is gone in time, it goes out by itself at that time.",
    [GOES_OUT_QUIET_DAY] =
        "nothing goes out: its day became a quiet day after its time was set, so it does not go out on that day",
    [GOES_OUT_PAUSED] =
        "nothing goes out for it: this channel asked for a pause until Friday, 15 January 2027 at 11:00, "
        "and that is too late for this post",
    [GOES_OUT_NO_YES] = "",
    [GOES_OUT_TOO_LONG] =
        "nothing goes out: the text is longer than this channel takes now; "
        "call `withdraw`, then `edit` with a shorter text, then `approve` and `schedule`",
    [GOES_OUT_NO_KEY] =
        "nothing goes out while the key of this channel is missing on the server; "
        "when it is set in time, it goes out by itself at that time.",
    [GOES_OUT_BY_HAND] =
        "this channel is not posted through its API, so somebody has to put it up there",
    [GOES_OUT_AT_THE_DESK] =
        "this channel is not posted through its API, so somebody has to put it up there",
    [GOES_OUT_NOT_ALLOWED] =
        "nothing goes out: the club's rules do not allow a word or a price in this text now; "
        "call `withdraw`, then `edit` with another text, then `approve` and `schedule`",
    [GOES_OUT_LATER] =
        "it goes out later than planned: this channel asked for a pause until Friday, 15 January 2027 at 11:00",
    [GOES_OUT_HANDED_OVER] = ""};

static void stands_open(ctest_t *test) {
    static const posting_route_ids place = {.present = 1u, .count = 1u, .channel = STANDS_CHANNEL,
                                            .items = {{.kind = 1u, .len = 14u, .value = "-1001234567890"}}};
    const editorial_rule_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    const editorial_post_drafted fact = {.post_id = {9}, .event_id = {7}, .event_start_utc = STANDS_START,
                                         .revision = 1u, .text_bytes = 4u, .channel = STANDS_CHANNEL,
                                         .brand = 1u, .lang = {'e', 'n'}};
    memset(&stands_content, 0, sizeof stands_content);
    memset(stands_channels, 0, sizeof stands_channels);
    posting_alerts_init(&stands_alerts);
    posting_alerts_note_switch(&stands_alerts, STANDS_CHANNEL, true);
    stands_channels[STANDS_CHANNEL - 1u] = (publications_channel){
        .channel = STANDS_CHANNEL, .mode = EDITORIAL_MODE_API, .enabled = 1u, .has_desc = 1u};
    stands_content.zone = zone;
    stands_content.has_zone = 1u;
    CHECK(test, posting_content_kit_event(&stands_content, STANDS_EVENT, STANDS_START));
    stands_content.channels[STANDS_CHANNEL - 1u].has_desc = 1u;
    stands_content.channels[STANDS_CHANNEL - 1u].desc = (editorial_channel_desc){
        .mode = EDITORIAL_MODE_API, .service = 1u, .enabled = 1u};
    CHECK(test, posting_route_take_ids(&stands_content.places, &place));
    CHECK(test, posting_content_kit_post(&stands_content, &fact, "Text"));
    CHECK(test, posting_content_kit_approve(&stands_content, STANDS_POST));
    stands_content.posts[0].state = POSTING_BOOK_POST_SCHEDULED;
    stands_facts = (goes_out_facts){
        .content = &stands_content,
        .held = {.alerts = &stands_alerts, .channels = stands_channels, .now_utc = STANDS_NOW}};
    stands_plan = (goes_out_plan){.post_id = STANDS_POST, .due_utc = STANDS_DUE, .channel = STANDS_CHANNEL};
}

static posting_view_buf stands_reset(void) {
    memset(stands_out, 0, sizeof stands_out);
    return (posting_view_buf){.data = stands_out, .cap = sizeof stands_out - 1u};
}

static void stands_check_buf(ctest_t *test, const posting_view_buf *buf, const char *want) {
    const size_t want_len = strlen(want);
    CHECK_EQ_U64(test, buf->used, want_len);
    CHECK_EQ_MEM(test, buf->data, buf->used, want, want_len);
}

static void stands_forbid_the_text(void) {
    rules_state_init(&stands_rules);
    (void)rules_apply_term_add(&stands_rules, (const uint8_t *)"text", 4u);
    stands_facts.rules = &stands_rules;
    stands_facts.refuses = rules_refuse_text;
}

static void stands_hand_it_over(void) {
    stands_content.pubs[0] = (posting_content_pub){.pub_id = {4}, .post_id = {9}, .revision = 1u,
                                                   .channel = STANDS_CHANNEL, .used = 1u, .is_handed = 1u,
                                                   .mode = EDITORIAL_MODE_API, .state = POSTING_BOOK_PUB_DUE};
}

static void stands_make_more(goes_out_why why) {
    if (why == GOES_OUT_PAUSED || why == GOES_OUT_LATER) {
        posting_stops_pause(&stands_alerts.stops, STANDS_CHANNEL, (int64_t)STANDS_NOW * 1000000, STANDS_PAUSE_S);
        stands_plan.due_utc = STANDS_NOW + STANDS_SOON_S;
        stands_alerts.missed_limit_s = why == GOES_OUT_PAUSED ? 600u : 21600u;
    } else if (why == GOES_OUT_NO_YES) {
        stands_content.posts[0].has_approval = 0u;
    } else if (why == GOES_OUT_TOO_LONG) {
        stands_content.channels[STANDS_CHANNEL - 1u].desc.text_max_chars = 3u;
    } else if (why == GOES_OUT_NOT_ALLOWED) {
        stands_forbid_the_text();
    } else if (why == GOES_OUT_NO_KEY) {
        stands_facts.keys_gone = goes_out_key_bit(STANDS_LIVE_KEY);
    } else if (why == GOES_OUT_BY_HAND) {
        stands_channels[STANDS_CHANNEL - 1u].mode = EDITORIAL_MODE_MANUAL;
    } else if (why == GOES_OUT_AT_THE_DESK) {
        stands_channels[STANDS_CHANNEL - 1u].mode = EDITORIAL_MODE_DESK;
    }
}

static void stands_make_reason(ctest_t *test, goes_out_why why) {
    stands_open(test);
    if (why == GOES_OUT_HANDED_OVER) stands_hand_it_over();
    if (why == GOES_OUT_DISABLED) {
        stands_channels[STANDS_CHANNEL - 1u].enabled = 0u;
    } else if (why == GOES_OUT_OFF) {
        posting_alerts_note_switch(&stands_alerts, STANDS_CHANNEL, false);
    } else if (why == GOES_OUT_STOPPED) {
        uint8_t subject[EDITORIAL_ID_BYTES];
        posting_alerts_channel_id(STANDS_CHANNEL, subject);
        posting_alerts_raise(&stands_alerts, &(posting_alert_raise_req){
            .subject = subject, .kind = POSTING_ALERT_CHANNEL_HALTED,
            .channel = STANDS_CHANNEL, .http_status = 500u,
            .time_us = (int64_t)STANDS_NOW * 1000000});
    } else if (why == GOES_OUT_NO_PLACE) {
        memset(stands_content.places.channel_route_ids, 0, sizeof stands_content.places.channel_route_ids);
    } else if (why == GOES_OUT_OLD_ONLINE) {
        stands_content.pubs[0] = (posting_content_pub){.pub_id = {3}, .post_id = {9}, .revision = 7u,
                                                       .channel = STANDS_CHANNEL, .used = 1u,
                                                       .mode = EDITORIAL_MODE_API, .state = POSTING_BOOK_PUB_LIVE};
    } else if (why == GOES_OUT_QUIET_DAY) {
        stands_plan.is_quiet = 1u;
    } else {
        stands_make_more(why);
    }
}

static void t_all_reasons_are_accounted_for(ctest_t *test) {
    for (uint32_t why = 0u; why < GOES_OUT_WHYS; why++) {
        posting_view_buf buf = stands_reset();
        stands_now_outcome outcome;
        stands_make_reason(test, (goes_out_why)why);
        CHECK_EQ_U64(test, goes_out_as_things_stand(&stands_facts, &stands_plan), why);
        outcome = stands_now_write(&buf, &stands_facts, &stands_plan, false);
        CHECK_EQ_U64(test, outcome, STANDS_EXPECTED[why][0] != '\0' ? STANDS_NOW_WRITTEN : STANDS_NOW_NONE);
        stands_check_buf(test, &buf, STANDS_EXPECTED[why]);
    }
    CHECK_EQ_U64(test, GOES_OUT_WHYS, 16u);
}

static void stands_check_show_and_where(ctest_t *test, goes_out_why why) {
    posting_view_buf show_buf = stands_reset();
    posting_view_buf where_buf = {.data = stands_where_out, .cap = sizeof stands_where_out - 1u};
    const stands_now_outcome show_res = stands_now_put(&show_buf, &stands_facts, &stands_plan, false);
    const stands_now_outcome where_res = stands_now_put(&where_buf, &stands_facts, &stands_plan, true);
    const char *body = STANDS_EXPECTED[why];
    const size_t body_len = strlen(body);
    CHECK_EQ_U64(test, show_res, body_len > 0u ? STANDS_NOW_WRITTEN : STANDS_NOW_NONE);
    CHECK_EQ_U64(test, where_res, show_res);
    if (body_len == 0u) {
        CHECK_EQ_U64(test, show_buf.used, 0u);
        CHECK_EQ_U64(test, where_buf.used, 0u);
        return;
    }
    CHECK_EQ_U64(test, show_buf.used, 17u + body_len + 1u);
    CHECK_EQ_MEM(test, show_buf.data + 17u, body_len, body, body_len);
    CHECK_EQ_U64(test, where_buf.used, 17u + body_len);
    CHECK_EQ_MEM(test, where_buf.data + 17u, body_len, body, body_len);
}

static void stands_set_key_state(uint8_t state, bool is_bot) {
    posting_alerts_state *alerts = &stands_alerts;
    stands_content.channels[STANDS_CHANNEL - 1u].desc.service = is_bot ? 1u : 2u;
    if (state == POSTING_ALERTS_KEY_UNKNOWN) {
        alerts->keys[STANDS_LIVE_KEY - 1u].state = POSTING_ALERTS_KEY_UNKNOWN;
    } else if (state == POSTING_ALERTS_KEY_THERE) {
        alerts->keys[STANDS_LIVE_KEY - 1u].state = POSTING_ALERTS_KEY_THERE;
    } else {
        alerts->keys[STANDS_LIVE_KEY - 1u].state = POSTING_ALERTS_KEY_MISSING;
    }
}

static void t_all_compare_show_where_and_schedule(ctest_t *test) {
    for (uint32_t why = 0u; why < GOES_OUT_WHYS; why++) {
        posting_view_buf sched_buf;
        stands_now_outcome sched_res;
        stands_make_reason(test, (goes_out_why)why);
        if (why != GOES_OUT_NO_KEY) stands_set_key_state(POSTING_ALERTS_KEY_THERE, true);
        stands_check_show_and_where(test, (goes_out_why)why);
        sched_buf = stands_reset();
        sched_res = stands_now_write(&sched_buf, &stands_facts, &stands_plan, true);
        CHECK_EQ_U64(test, sched_res, STANDS_SCHED_EXPECTED[why][0] != '\0' ? STANDS_NOW_WRITTEN : STANDS_NOW_NONE);
        stands_check_buf(test, &sched_buf, STANDS_SCHED_EXPECTED[why]);
    }
    CHECK_EQ_U64(test, GOES_OUT_WHYS, 16u);
}

static void t_key_states_drive_promise_and_words(ctest_t *test) {
    static const uint8_t STATES[4] = {POSTING_ALERTS_KEY_MISSING, POSTING_ALERTS_KEY_UNKNOWN,
                                      POSTING_ALERTS_KEY_THERE, POSTING_ALERTS_KEY_UNKNOWN};
    static const bool IS_BOT[4] = {true, true, true, false};
    static const goes_out_say WANT_PROMISE[4] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_PLANNED,
                                                 GOES_OUT_SAY_GOES, GOES_OUT_SAY_PLANNED};
    for (uint32_t idx = 0u; idx < 4u; idx++) {
        posting_view_buf buf = stands_reset();
        stands_now_ask ask;
        stands_now_answer answer;
        stands_now_outcome res;
        stands_open(test);
        stands_set_key_state(STATES[idx], IS_BOT[idx]);
        ask = (stands_now_ask){.facts = &stands_facts, .plan = &stands_plan, .for_schedule = true};
        res = stands_now_answer_of(&buf, &ask, &answer);
        CHECK_EQ_U64(test, answer.promise, WANT_PROMISE[idx]);
        CHECK_EQ_I64(test, answer.moment_utc, idx == 0u ? 0 : STANDS_DUE);
        if (idx == 0u) CHECK_EQ_U64(test, res, STANDS_NOW_WRITTEN);
        if (idx == 1u || idx == 3u) {
            CHECK_EQ_U64(test, res, STANDS_NOW_WRITTEN);
            CHECK(test, strstr(stands_out, stands_now_key_unknown_words()) != NULL);
            buf = stands_reset();
            CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_NONE);
            CHECK_EQ_U64(test, buf.used, 0u);
        }
        if (idx == 2u) CHECK_EQ_U64(test, res, STANDS_NOW_NONE);
    }
}

static void t_what_was_not_checked_is_no_promise(ctest_t *test) {
    static const uint8_t OTHER_POST[EDITORIAL_ID_BYTES] = {0xEEu};
    posting_view_buf buf = stands_reset();
    posting_when_promise promise;
    goes_out_plan plan;
    stands_now_ask ask;
    stands_open(test);
    stands_set_key_state(POSTING_ALERTS_KEY_THERE, true);
    plan = stands_plan;
    ask = (stands_now_ask){.facts = &stands_facts, .plan = &plan, .for_schedule = true};
    CHECK(test, stands_now_promise_of(&buf, &ask, &promise));
    CHECK_EQ_U64(test, promise.kind, POSTING_WHEN_PROMISE_GOES);
    plan.post_id = OTHER_POST;
    CHECK(test, stands_now_promise_of(&buf, &ask, &promise));
    CHECK_EQ_U64(test, promise.kind, POSTING_WHEN_PROMISE_PLANNED);
    CHECK_EQ_U64(test, stands_now_to_promise(NULL).kind, POSTING_WHEN_PROMISE_PLANNED);
}

static void t_show_and_where_wrappers_and_non_scheduled(ctest_t *test) {
    static const uint8_t STATES[] = {POSTING_BOOK_POST_DRAFT, POSTING_BOOK_POST_STALE, POSTING_BOOK_POST_APPROVED,
                                     POSTING_BOOK_POST_REJECTED, POSTING_BOOK_POST_WITHDRAWN};
    posting_view_buf buf;
    stands_make_reason(test, GOES_OUT_OFF);
    for (uint32_t idx = 0u; idx < sizeof STATES; idx++) {
        stands_content.posts[0].state = STATES[idx];
        buf = stands_reset();
        CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_NONE);
        CHECK_EQ_U64(test, buf.used, 0u);
    }
    stands_content.posts[0].state = POSTING_BOOK_POST_SCHEDULED;
    buf = stands_reset();
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_WRITTEN);
    stands_check_buf(test, &buf,
                     "as things stand: nothing goes out while publishing is switched off; "
                     "when it is switched on in time, it goes out by itself on Saturday, 16 January 2027 at 10:00\n");
    buf = stands_reset();
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, true), STANDS_NOW_WRITTEN);
    stands_check_buf(test, &buf,
                     " as_things_stand=nothing goes out while publishing is switched off; "
                     "when it is switched on in time, it goes out by itself on Saturday, 16 January 2027 at 10:00");
}

static void t_own_pub_and_overflow_suppress_output(ctest_t *test) {
    char tiny[20];
    posting_view_buf buf;
    stands_make_reason(test, GOES_OUT_OFF);
    stands_content.pubs[0] = (posting_content_pub){.pub_id = {4}, .post_id = {9}, .revision = 1u,
                                                   .channel = STANDS_CHANNEL, .used = 1u,
                                                   .mode = EDITORIAL_MODE_API, .state = POSTING_BOOK_PUB_DUE};
    buf = stands_reset();
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_NONE);
    CHECK_EQ_U64(test, buf.used, 0u);
    stands_content.pubs[0].state = POSTING_BOOK_PUB_IN_FLIGHT;
    buf = stands_reset();
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_NONE);
    CHECK_EQ_U64(test, buf.used, 0u);
    stands_content.pubs[0].state = POSTING_BOOK_PUB_LIVE;
    buf = stands_reset();
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_NONE);
    CHECK_EQ_U64(test, buf.used, 0u);
    stands_content.pubs[0].used = 0u;
    memset(tiny, 0, sizeof tiny);
    buf = (posting_view_buf){.data = tiny, .cap = sizeof tiny - 1u};
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_NO_ROOM);
    CHECK_EQ_U64(test, buf.used, 0u);
    CHECK(test, buf.overflow);
}

static void t_no_room_edge_and_earlier_overflow_kept(ctest_t *test) {
    static const char FULL[] =
        "as things stand: nothing goes out while publishing is switched off; "
        "when it is switched on in time, it goes out by itself on Saturday, 16 January 2027 at 10:00\n";
    const size_t full_len = strlen(FULL);
    char room[256];
    posting_view_buf buf;
    stands_make_reason(test, GOES_OUT_OFF);
    buf = (posting_view_buf){.data = room, .cap = full_len};
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_WRITTEN);
    CHECK_EQ_U64(test, buf.used, full_len);
    CHECK(test, !buf.overflow);
    buf = (posting_view_buf){.data = room, .cap = full_len - 1u};
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_NO_ROOM);
    CHECK_EQ_U64(test, buf.used, 0u);
    CHECK(test, buf.overflow);
    buf = (posting_view_buf){.data = room, .cap = sizeof room, .used = 5u, .overflow = true};
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_NO_ROOM);
    CHECK_EQ_U64(test, buf.used, 5u);
    CHECK(test, buf.overflow);
    stands_make_reason(test, GOES_OUT_BY_ITSELF);
    CHECK_EQ_U64(test, stands_now_write(&buf, &stands_facts, &stands_plan, true), STANDS_NOW_NO_ROOM);
    CHECK_EQ_U64(test, buf.used, 5u);
    CHECK(test, buf.overflow);
    CHECK_EQ_U64(test, stands_now_write(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_NO_ROOM);
    CHECK(test, buf.overflow);
}

static void t_schedule_asks_before_the_post_is_planned(ctest_t *test) {
    posting_view_buf buf;
    stands_make_reason(test, GOES_OUT_STOPPED);
    stands_content.posts[0].state = POSTING_BOOK_POST_APPROVED;
    buf = stands_reset();
    CHECK_EQ_U64(test, stands_now_write(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_NONE);
    CHECK_EQ_U64(test, stands_now_write(&buf, &stands_facts, &stands_plan, true), STANDS_NOW_WRITTEN);
    stands_check_buf(test, &buf, STANDS_SCHED_EXPECTED[GOES_OUT_STOPPED]);
}

static void t_a_pause_and_an_unknown_key_are_both_said(ctest_t *test) {
    posting_view_buf buf = stands_reset();
    stands_make_reason(test, GOES_OUT_LATER);
    stands_set_key_state(POSTING_ALERTS_KEY_UNKNOWN, true);
    CHECK_EQ_U64(test, stands_now_write(&buf, &stands_facts, &stands_plan, true), STANDS_NOW_WRITTEN);
    stands_check_buf(test, &buf, "it goes out later than planned: this channel asked for a pause until "
                                 "Friday, 15 January 2027 at 11:00; it is not known whether the key is there");
    buf = stands_reset();
    CHECK_EQ_U64(test, stands_now_write(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_WRITTEN);
    stands_check_buf(test, &buf, STANDS_EXPECTED[GOES_OUT_LATER]);
}

static void t_pause_over_before_due_writes_nothing(ctest_t *test) {
    posting_view_buf buf = stands_reset();
    stands_open(test);
    posting_stops_pause(&stands_alerts.stops, STANDS_CHANNEL, (int64_t)STANDS_NOW * 1000000, STANDS_PAUSE_S);
    stands_plan.due_utc = STANDS_NOW + STANDS_PAUSE_S;
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_NONE);
    CHECK_EQ_U64(test, buf.used, 0u);
    stands_plan.due_utc = STANDS_NOW + STANDS_PAUSE_S - 1;
    stands_alerts.missed_limit_s = 21600u;
    buf = stands_reset();
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_WRITTEN);
    stands_check_buf(test, &buf,
                     "as things stand: it goes out later than planned: this channel asked for a pause until "
                     "Friday, 15 January 2027 at 11:00\n");
    stands_content.posts[0].event_start_utc = STANDS_NOW + STANDS_PAUSE_S - 1;
    stands_plan.due_utc = STANDS_NOW + STANDS_SOON_S;
    buf = stands_reset();
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_WRITTEN);
    stands_check_buf(test, &buf,
                     "as things stand: nothing goes out for it: this channel asked for a pause until "
                     "Friday, 15 January 2027 at 11:00, and that is too late for this post\n");
}

static void t_null_tables_and_invalid_asks(ctest_t *test) {
    posting_view_buf buf = stands_reset();
    stands_make_reason(test, GOES_OUT_OFF);
    CHECK_EQ_U64(test, stands_now_put(NULL, &stands_facts, &stands_plan, false), STANDS_NOW_NONE);
    CHECK_EQ_U64(test, stands_now_put(&buf, NULL, &stands_plan, false), STANDS_NOW_NONE);
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, NULL, false), STANDS_NOW_NONE);
    CHECK_EQ_U64(test, stands_now_write_with(&buf, &stands_facts, &stands_plan, NULL), STANDS_NOW_NONE);
    stands_facts.held.alerts = NULL;
    stands_facts.held.channels = NULL;
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_NONE);
    CHECK_EQ_U64(test, buf.used, 0u);
    stands_facts.content = NULL;
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_NONE);
    CHECK_EQ_U64(test, buf.used, 0u);
}

static void t_full_pubs_table_stays_bounded(ctest_t *test) {
    posting_view_buf buf = stands_reset();
    stands_make_reason(test, GOES_OUT_OFF);
    for (uint32_t slot = 0u; slot < POSTING_BOOK_PUBS; slot++) {
        stands_content.pubs[slot] = (posting_content_pub){
            .used = 1u, .post_id = {1}, .revision = 2u, .channel = STANDS_CHANNEL, .state = POSTING_BOOK_PUB_LIVE};
    }
    CHECK_EQ_U64(test, stands_now_put(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_WRITTEN);
    stands_check_buf(test, &buf,
                     "as things stand: nothing goes out while publishing is switched off; "
                     "when it is switched on in time, it goes out by itself on Saturday, 16 January 2027 at 10:00\n");
    CHECK_EQ_U64(test, POSTING_BOOK_PUBS, 4096u);
}

static void t_no_day_left_names_no_schedule(ctest_t *test) {
    static const char ending[] = "then `approve`; every day left before the event is a quiet day";
    const goes_out_why whys[] = {GOES_OUT_TOO_LONG, GOES_OUT_NOT_ALLOWED};
    for (size_t index = 0u; index < sizeof whys / sizeof whys[0]; index++) {
        posting_view_buf buf = stands_reset();
        stands_make_reason(test, whys[index]);
        stands_plan.all_quiet = 1u;
        CHECK_EQ_U64(test, stands_now_write(&buf, &stands_facts, &stands_plan, false), STANDS_NOW_WRITTEN);
        CHECK(test, buf.used > sizeof ending - 1u);
        CHECK_EQ_STR(test, buf.data + buf.used - (sizeof ending - 1u), ending);
        CHECK(test, strstr(stands_out, "`schedule`") == NULL);
    }
}

CTEST_SUITE("stands_now",
            {"no_day_left_names_no_schedule", t_no_day_left_names_no_schedule},
            {"all_reasons_are_accounted_for", t_all_reasons_are_accounted_for},
            {"all_compare_show_where_and_schedule", t_all_compare_show_where_and_schedule},
            {"key_states_drive_promise_and_words", t_key_states_drive_promise_and_words},
            {"what_was_not_checked_is_no_promise", t_what_was_not_checked_is_no_promise},
            {"show_and_where_wrappers_and_non_scheduled", t_show_and_where_wrappers_and_non_scheduled},
            {"own_pub_and_overflow_suppress_output", t_own_pub_and_overflow_suppress_output},
            {"no_room_edge_and_earlier_overflow_kept", t_no_room_edge_and_earlier_overflow_kept},
            {"schedule_asks_before_the_post_is_planned", t_schedule_asks_before_the_post_is_planned},
            {"a_pause_and_an_unknown_key_are_both_said", t_a_pause_and_an_unknown_key_are_both_said},
            {"pause_over_before_due_writes_nothing", t_pause_over_before_due_writes_nothing},
            {"null_tables_and_invalid_asks", t_null_tables_and_invalid_asks},
            {"full_pubs_table_stays_bounded", t_full_pubs_table_stays_bounded})

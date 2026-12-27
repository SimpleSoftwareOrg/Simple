#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/notices/tests/notices_bench.h"

enum { SHOWN_PHASES = 3, SHOWN_REASONS = 5, SHOWN_HOUR = 3600 };

_Static_assert(SHOWN_REASONS == 5, "every reason has its case below");

static notices_bench shown_bench;
static notice_words_list shown_list;

static int64_t shown_now(void) { return posting_view_utc(POSTING_VIEW_BENCH_BASE_US); }

static uint32_t shown_rows(const char *text) {
    uint32_t count = 0u;
    for (const char *place = strstr(text, "alert kind="); place != NULL; place = strstr(place + 1, "alert kind=")) count += 1u;
    return count;
}

static void shown_move(posting_content_event *event, int64_t start_utc) {
    event->start_utc = start_utc;
    event->end_utc = start_utc + SHOWN_HOUR;
}

static void shown_pick(int64_t utc) {
    const notices_facts facts = notices_bench_facts(utc);
    notices_pick(&facts, NOTICES_CLASS_NEVER, &shown_list);
}

static bool shown_is_silent(uint8_t kind, uint8_t reason) {
    if (kind == POSTING_ALERT_WEEK_CHANGED) return reason == 2u;
    return kind == POSTING_ALERT_DESK_JOB || kind == POSTING_ALERT_STAFF_BOT;
}

static void shown_check(ctest_t *test, uint8_t kind, uint8_t reason) {
    static const int64_t starts[SHOWN_PHASES] = {2 * SHOWN_HOUR, -SHOWN_HOUR / 2, -2 * SHOWN_HOUR};
    for (uint32_t phase = 0u; phase < SHOWN_PHASES; phase++) {
        posting_alert_record *record;
        uint32_t rows;
        notice_bench_clear(&shown_bench.words);
        shown_move(notice_bench_event(1u, "Winter ball"), shown_now() + starts[phase]);
        record = notices_bench_alert(&shown_bench, kind, shown_now());
        record->reason = reason;
        record->post_id[0] = 0x10u;
        rows = shown_rows(notice_bench_tool(&shown_bench.words));
        shown_pick(shown_now());
        CHECK_EQ_U64(test, shown_list.open_total, rows);
        CHECK_EQ_U64(test, shown_list.count, shown_is_silent(kind, reason) ? 0u : rows);
    }
}

static void shown_check_kinds(ctest_t *test, uint8_t reason) {
    CHECK(test, reason < SHOWN_REASONS);
    notices_bench_open(&shown_bench);
    for (uint8_t kind = 1u; kind <= POSTING_ALERT_MAX; kind++) shown_check(test, kind, reason);
}

static void t_notices_take_what_the_tool_shows_0(ctest_t *test) { shown_check_kinds(test, 0u); }
static void t_notices_take_what_the_tool_shows_1(ctest_t *test) { shown_check_kinds(test, 1u); }
static void t_notices_take_what_the_tool_shows_2(ctest_t *test) { shown_check_kinds(test, 2u); }
static void t_notices_take_what_the_tool_shows_3(ctest_t *test) { shown_check_kinds(test, 3u); }
static void t_notices_take_what_the_tool_shows_4(ctest_t *test) { shown_check_kinds(test, 4u); }

static void t_notices_a_moved_event_brings_its_alert_back(ctest_t *test) {
    posting_content_event *event;
    notices_bench_open(&shown_bench);
    event = notice_bench_event(1u, "Winter ball");
    (void)notices_bench_alert(&shown_bench, POSTING_ALERT_POST_FAILED, shown_now());
    shown_move(event, shown_now() - 2 * SHOWN_HOUR);
    shown_pick(shown_now());
    CHECK_EQ_U64(test, shown_list.count, 0u);
    shown_move(event, shown_now() + 2 * SHOWN_HOUR);
    shown_pick(shown_now());
    CHECK_EQ_U64(test, shown_list.count, 1u);
}

static void t_notices_of_a_past_event_send_nothing(ctest_t *test) {
    posting_content_event *event;
    notices_facts facts;
    int64_t later = NOTICES_BENCH_NOON;
    notices_bench_open(&shown_bench);
    event = notice_bench_event(1u, "Winter ball");
    shown_move(event, later - 2 * SHOWN_HOUR);
    (void)notices_bench_alert(&shown_bench, POSTING_ALERT_POST_FAILED, later - 600);
    notices_bench_switch(&shown_bench, 1u, later - 600);
    facts = notices_bench_facts(later);
    CHECK_EQ_U64(test, notices_plan_of(&facts).is_due, 0u);
    CHECK(test, !notices_bench_tick(&shown_bench, later));
    shown_move(event, later + 2 * SHOWN_HOUR);
    CHECK(test, notices_bench_tick(&shown_bench, later));
}

static void t_notices_with_nothing_to_do_wait_for_the_daily_one(ctest_t *test) {
    posting_alert_record *record;
    notices_facts facts;
    notices_bench_open(&shown_bench);
    shown_move(notice_bench_event(1u, "Winter ball"), shown_now() - SHOWN_HOUR / 2);
    record = notices_bench_alert(&shown_bench, POSTING_ALERT_POST_FAILED, shown_now());
    facts = notices_bench_facts(shown_now());
    CHECK_EQ_I64(test, notices_class_of(&facts, record), NOTICES_CLASS_DAILY);
    CHECK(test, strstr(notice_bench_write(&shown_bench.words), "Next: the event has begun, nothing to do.") != NULL);
}

static posting_alert_record *shown_not_sent(uint32_t channel) {
    posting_alert_record *record = notices_bench_alert(&shown_bench, POSTING_ALERT_POST_MISSED, shown_now());
    record->reason = MISSED_WORDS_CHANNEL_OFF;
    record->channel = channel & 0x0Fu;
    return record;
}

static void t_notices_posts_not_sent_are_one_line_a_channel(ctest_t *test) {
    const char *text;
    notices_bench_open(&shown_bench);
    shown_move(notice_bench_event(1u, "Winter ball"), shown_now() + 2 * SHOWN_HOUR);
    for (uint32_t index = 0u; index < 3u; index++) (void)shown_not_sent(NOTICE_BENCH_CHANNEL);
    (void)shown_not_sent(NOTICE_BENCH_CHANNEL + 1u);
    shown_pick(shown_now());
    CHECK_EQ_U64(test, shown_list.count, 4u);
    CHECK_EQ_U64(test, shown_list.open_total, 2u);
    CHECK_EQ_U64(test, shown_rows(notice_bench_tool(&shown_bench.words)), 2u);
    shown_bench.words.list = shown_list;
    text = notice_bench_write(&shown_bench.words);
    CHECK(test, strstr(text, "test_a: 3 approved posts were not sent, because the channel was switched off at the planned time. "
                             "Next: look at waiting, 3 can still be scheduled again.\n") != NULL);
    CHECK(test, strstr(text, ": 1 approved post was not sent") != NULL && strstr(text, "more") == NULL);
    CHECK(test, strstr(text, "Winter ball") == NULL && strstr(text, "Open in all: 2.") != NULL);
    shown_pick(shown_now() + POSTING_ALERT_NOT_SENT_S);
    CHECK_EQ_U64(test, shown_list.count, 0u);
}

static void t_notices_a_line_without_room_counts_once(ctest_t *test) {
    notices_bench_open(&shown_bench);
    for (uint32_t index = 0u; index < 3u; index++) (void)shown_not_sent(NOTICE_BENCH_CHANNEL);
    for (uint8_t channel = 3u; channel < 3u + NOTICE_WORDS_LINES_MAX; channel++) {
        notices_bench_alert(&shown_bench, POSTING_ALERT_CHANNEL_HALTED, shown_now())->channel = channel;
    }
    shown_pick(shown_now());
    shown_bench.words.list = shown_list;
    CHECK(test, strstr(notice_bench_write(&shown_bench.words), "\nAnd 1 more: ask for alerts.\nOpen in all: 6.") != NULL);
}

static void t_notices_a_line_is_told_once_until_it_grows(ctest_t *test) {
    int64_t evening = shown_now();
    notices_bench_open(&shown_bench);
    (void)shown_not_sent(NOTICE_BENCH_CHANNEL);
    (void)shown_not_sent(NOTICE_BENCH_CHANNEL);
    notices_bench_switch(&shown_bench, 1u, evening);
    CHECK_EQ_U64(test, notices_bench_run(&shown_bench, evening, evening + 3 * NOTICES_BENCH_DAY), 1u);
    CHECK(test, strstr(shown_bench.sent, "2 approved posts") != NULL);
    (void)shown_not_sent(NOTICE_BENCH_CHANNEL);
    CHECK_EQ_U64(test, notices_bench_run(&shown_bench, evening + 3 * NOTICES_BENCH_DAY, evening + 5 * NOTICES_BENCH_DAY), 1u);
    CHECK(test, strstr(shown_bench.sent, "3 approved posts") != NULL);
}

static void t_notices_a_lost_deletion_has_the_step_of_alerts(ctest_t *test) {
    pub_follow_state *follow = posting_view_bench_follow();
    posting_alert_record *record;
    const char *advice;
    notices_bench_open(&shown_bench);
    shown_move(notice_bench_event(1u, "Winter ball"), shown_now() + 2 * SHOWN_HOUR);
    record = notices_bench_alert(&shown_bench, POSTING_ALERT_UNKNOWN_GAVE_UP, shown_now());
    follow->actions[0] = (pub_follow_action){.channel = record->channel, .operation = CHANNELS_OP_DELETE, .status = PUB_FOLLOW_STATUS_UNKNOWN};
    memcpy(follow->actions[0].pub_id, record->subject, sizeof record->subject);
    follow->action_count = 1u;
    advice = strstr(notice_bench_tool(&shown_bench.words), "delete it by hand; then call resolve with outcome not_online");
    notices_bench_switch(&shown_bench, 1u, shown_now());
    CHECK(test, notices_bench_tick(&shown_bench, shown_now() + 3600));
    CHECK(test, advice != NULL);
    CHECK(test, strstr(shown_bench.sent, "delete it by hand; then call resolve with outcome not_online") != NULL);
    follow->action_count = 0u;
}

CTEST_SUITE("notices_shown",
            {"a_lost_deletion_has_the_step_of_alerts", t_notices_a_lost_deletion_has_the_step_of_alerts},
            {"take_what_the_tool_shows_0", t_notices_take_what_the_tool_shows_0},
            {"take_what_the_tool_shows_1", t_notices_take_what_the_tool_shows_1},
            {"take_what_the_tool_shows_2", t_notices_take_what_the_tool_shows_2},
            {"take_what_the_tool_shows_3", t_notices_take_what_the_tool_shows_3},
            {"take_what_the_tool_shows_4", t_notices_take_what_the_tool_shows_4},
            {"a_moved_event_brings_its_alert_back", t_notices_a_moved_event_brings_its_alert_back},
            {"of_a_past_event_send_nothing", t_notices_of_a_past_event_send_nothing},
            {"with_nothing_to_do_wait_for_the_daily_one", t_notices_with_nothing_to_do_wait_for_the_daily_one},
            {"posts_not_sent_are_one_line_a_channel", t_notices_posts_not_sent_are_one_line_a_channel},
            {"a_line_without_room_counts_once", t_notices_a_line_without_room_counts_once},
            {"a_line_is_told_once_until_it_grows", t_notices_a_line_is_told_once_until_it_grows})

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/shared/posting_route/posting_route.h"

static const int64_t PLANNED_DUE_UTC = POSTING_VIEW_BENCH_BASE_US / 1000000 + 3600;
static const int64_t PLANNED_START_UTC = POSTING_VIEW_BENCH_BASE_US / 1000000 + 86400;

enum {
    PLANNED_EVENT = 1,
    PLANNED_MAX_TEXT = 16
};

typedef struct planned_case {
    goes_out_why why;
    uint8_t key_state;
    uint8_t has_stop;
    uint8_t expect_rows;
    uint8_t reserved;
    const char *want_kind;
    const char *want_text;
} planned_case;

static posting_view_bench planned_bench;

__attribute__((noinline)) static void planned_reset(ctest_t *test, uint8_t key_state) {
    CHECK(test, posting_view_bench_open(&planned_bench));
    posting_view_bench_alerts()->keys[POSTING_KEYS_TELEGRAM_BOT_LIVE - 1u].state = key_state;
    posting_view_bench_alerts()->keys[POSTING_KEYS_TELEGRAM_BOT_TEST - 1u].state = key_state;
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, true);
    posting_view_bench_content()->events[0] = (posting_content_event){
        .used = 1u, .has_core = 1u, .has_name = 1u, .start_utc = PLANNED_START_UTC,
        .end_utc = PLANNED_START_UTC + 7200, .status = POSTING_CONTENT_STATUS_PUBLISHED, .name_len = 4u};
    posting_view_bench_id(posting_view_bench_content()->events[0].event_id, 0x20u, PLANNED_EVENT);
    memcpy(posting_view_bench_content()->events[0].name, "Show", 4u);
}

static void planned_channel(uint8_t channel, uint8_t mode, uint8_t enabled, uint32_t max_chars) {
    posting_content_channel *chan = &posting_view_bench_content()->channels[channel - 1u];
    publications_channel *pub_chan = &posting_view_bench_pubs()->channels[channel - 1u];
    chan->has_desc = 1u;
    chan->desc = (editorial_channel_desc){.channel = channel, .service = CHANNELS_SERVICE_BOT, .mode = mode,
                                          .enabled = enabled, .text_max_chars = max_chars};
    pub_chan->channel = channel;
    pub_chan->mode = mode;
    pub_chan->enabled = enabled;
    pub_chan->has_desc = 1u;
    posting_alerts_note_switch(posting_view_bench_alerts(), channel, true);
}

static void planned_route(uint8_t channel) {
    const posting_route_ids place = {.present = 1u, .count = 1u, .channel = channel,
                                     .items = {{.kind = 1u, .len = 14u, .value = "-1009998887776"}}};
    (void)posting_route_take_ids(&posting_view_bench_content()->places, &place);
}

static void planned_add_post(uint32_t number, uint8_t channel, int64_t due_utc, const char *text) {
    const size_t len = strlen(text);
    posting_view_bench_post_spec spec = {.num = number, .channel = channel,
                                         .state = EDITORIAL_POST_SCHEDULED_STATE, .text = text,
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US, .event_start_utc = PLANNED_START_UTC};
    editorial_post_drafted fact = {.event_start_utc = PLANNED_START_UTC, .revision = 1u, .text_bytes = (uint16_t)len,
                                   .channel = channel, .brand = 1u, .lang = {'e', 'n'}};
    posting_view_bench_seed_post(&spec);
    posting_view_bench_id(posting_view_bench_posts()->entries[number - 1u].event_id, 0x20u, PLANNED_EVENT);
    posting_view_bench_posts()->entries[number - 1u].due_utc = due_utc;
    memcpy(fact.post_id, posting_view_bench_posts()->entries[number - 1u].post_id, EDITORIAL_ID_BYTES);
    posting_view_bench_id(fact.event_id, 0x20u, PLANNED_EVENT);
    (void)posting_content_kit_post(posting_view_bench_content(), &fact, text);
    posting_view_bench_content()->posts[number - 1u].state = POSTING_BOOK_POST_SCHEDULED;
}

static void planned_approve(uint32_t slot) {
    posting_book_post *cpost = &posting_view_bench_content()->posts[slot];
    (void)posting_content_kit_approve(posting_view_bench_content(), cpost->post_id);
    cpost->state = POSTING_BOOK_POST_SCHEDULED;
}

static void planned_seed_stop(uint8_t channel, uint8_t reason) {
    posting_alert_record *rec = &posting_view_bench_alerts()->records[channel];
    *rec = (posting_alert_record){.kind = POSTING_ALERT_CHANNEL_HALTED, .channel = channel, .reason = reason,
                                  .severity = POSTING_ALERT_SEVERITY_PERSON, .active = 1u, .count = 1u,
                                  .first_us = POSTING_VIEW_BENCH_BASE_US, .last_us = POSTING_VIEW_BENCH_BASE_US};
    rec->subject[0] = 0x50u;
    rec->subject[EDITORIAL_ID_BYTES - 1u] = channel;
    posting_view_bench_alerts()->stops.channels[channel - 1u].since_us = POSTING_VIEW_BENCH_BASE_US;
    posting_view_bench_alerts()->stops.channels[channel - 1u].cause = POSTING_STOPS_HALTED;
}

static void planned_seed_quiet(void) {
    editorial_post_approved approved = {.revision = 1u, .person = 1u};
    editorial_post_scheduled planned = {.revision = 1u, .channel = 1u, .due_utc = PLANNED_DUE_UTC};
    editorial_rule_quiet_date quiet = {.local_day = rules_local_day(&posting_view_bench_rules()->zone, PLANNED_DUE_UTC)};
    ev_head app_head = {.kind = EDITORIAL_POST_APPROVED, .len = sizeof approved, .seq = 5u, .time_us = 1};
    ev_head plan_head = {.kind = EDITORIAL_POST_SCHEDULED, .len = sizeof planned, .seq = 10u, .time_us = 2};
    ev_head date_head = {.kind = EDITORIAL_RULE_QUIET_DATE_SET, .len = sizeof quiet, .seq = 50u, .time_us = 3};
    posting_view_bench_id(approved.post_id, 0x10u, 1u);
    posting_view_bench_id(planned.post_id, 0x10u, 1u);
    (void)schedule_fold(posting_view_bench_schedule(), &app_head, &approved);
    (void)schedule_fold(posting_view_bench_schedule(), &plan_head, &planned);
    (void)rules_fold(posting_view_bench_rules(), &date_head, &quiet);
}

static void planned_seed_old_online(void) {
    posting_view_bench_content()->posts[0].older_live = POSTING_CONTENT_LIVE_KEPT;
    posting_view_bench_content()->posts[0].revision = 2u;
    posting_view_bench_posts()->entries[0].revision = 2u;
    posting_view_bench_content()->channels[0].desc.flags = 0u;
    posting_view_bench_content()->pubs[0] = (posting_book_pub){
        .pub_id = {0x30u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u},
        .used = 1u, .channel = 1u, .revision = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
        .mode = EDITORIAL_MODE_API, .due_utc = PLANNED_DUE_UTC};
    memcpy(posting_view_bench_content()->pubs[0].post_id,
           posting_view_bench_posts()->entries[0].post_id, EDITORIAL_ID_BYTES);
}

static void planned_apply_channel_state(const planned_case *item) {
    if (item->why == GOES_OUT_BY_HAND) planned_channel(1u, EDITORIAL_MODE_MANUAL, 1u, 100u);
    if (item->why == GOES_OUT_AT_THE_DESK) planned_channel(1u, EDITORIAL_MODE_DESK, 1u, 100u);
    if (item->why == GOES_OUT_DISABLED) planned_channel(1u, EDITORIAL_MODE_API, 0u, 100u);
    if (item->why == GOES_OUT_OFF) posting_alerts_note_switch(posting_view_bench_alerts(), 1u, false);
    if (item->why == GOES_OUT_STOPPED) planned_seed_stop(1u, POSTING_HALT_REPEATED_FAILURE);
    if (item->why == GOES_OUT_NO_PLACE) memset(&posting_view_bench_content()->places, 0, sizeof posting_view_bench_content()->places);
    if (item->why == GOES_OUT_NOT_ALLOWED) (void)rules_apply_term_add(posting_view_bench_rules(), (const uint8_t *)"hello", 5u);
    if (item->why == GOES_OUT_TOO_LONG) planned_channel(1u, EDITORIAL_MODE_API, 1u, PLANNED_MAX_TEXT);
}

static void planned_apply_post_state(const planned_case *item) {
    if (item->why == GOES_OUT_PAUSED) {
        posting_view_bench_alerts()->stops.channels[0].paused_until_us = (PLANNED_START_UTC + 100) * 1000000LL;
    }
    if (item->why == GOES_OUT_NO_KEY && item->has_stop != 0u) planned_seed_stop(1u, POSTING_HALT_NOT_CONFIGURED);
    if (item->why == GOES_OUT_OLD_ONLINE) planned_seed_old_online();
    if (item->why != GOES_OUT_NO_YES) planned_approve(0u);
    if (item->why == GOES_OUT_OLD_ONLINE) {
        posting_view_bench_content()->posts[0].has_approval = 1u;
        posting_view_bench_content()->posts[0].older_live = POSTING_CONTENT_LIVE_KEPT;
    }
    if (item->why == GOES_OUT_NO_YES) posting_view_bench_content()->posts[0].has_approval = 0u;
    if (item->why == GOES_OUT_QUIET_DAY) planned_seed_quiet();
}

__attribute__((noinline)) static void planned_apply_case(const planned_case *item) {
    const char *text = item->why == GOES_OUT_TOO_LONG ? "A text much longer than sixteen bytes" : "Hello";
    planned_channel(1u, EDITORIAL_MODE_API, 1u, 100u);
    planned_route(1u);
    planned_apply_channel_state(item);
    planned_add_post(1u, 1u, PLANNED_DUE_UTC, text);
    planned_apply_post_state(item);
}

static bool planned_alerts(ctest_t *test, uint32_t offset, uint16_t limit) {
    editorial_posting_answered ans = {0};
    ans.call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    ans.call.address = (call_address){.system = 1u, .slot = 1u};
    ans.action = POSTING_TOOL_ALERTS;
    ans.outcome = 1u;
    ans.revision = offset;
    ans.count = limit;
    CHECK_EQ_I64(test, posting_view_bench_render(&planned_bench, &ans, NULL, 0u), EVTEST_OK);
    return true;
}

__attribute__((noinline)) static void planned_check_one(ctest_t *test, const planned_case *item) {
    char head[32];
    planned_reset(test, item->key_state);
    planned_apply_case(item);
    CHECK(test, planned_alerts(test, 0u, 16u));
    (void)snprintf(head, sizeof head, "alerts: %u ", (unsigned)item->expect_rows);
    CHECK(test, strstr(planned_bench.rendered, head) != NULL);
    CHECK(test, strstr(planned_bench.rendered, item->want_kind) != NULL);
    CHECK(test, strstr(planned_bench.rendered, item->want_text) != NULL);
}

static void t_planned_table_over_every_goes_out_reason(ctest_t *test) {
    static const planned_case cases[] = {
        {GOES_OUT_BY_ITSELF, POSTING_ALERTS_KEY_THERE, 0u, 0u, 0u, "alerts: 0 ", ""},
        {GOES_OUT_BY_ITSELF, POSTING_ALERTS_KEY_UNKNOWN, 0u, 1u, 0u, "kind=planned_key_unknown", "it is not known whether the key is there"},
        {GOES_OUT_DISABLED, POSTING_ALERTS_KEY_THERE, 0u, 1u, 0u, "kind=planned_not_going", "switched off in its settings"},
        {GOES_OUT_OFF, POSTING_ALERTS_KEY_THERE, 0u, 1u, 0u, "kind=planned_not_going", "publishing is switched off"},
        {GOES_OUT_STOPPED, POSTING_ALERTS_KEY_THERE, 1u, 1u, 0u, "kind=channel_halted", "planned_posts=1"},
        {GOES_OUT_NO_PLACE, POSTING_ALERTS_KEY_THERE, 0u, 1u, 0u, "kind=no_destination", ""},
        {GOES_OUT_OLD_ONLINE, POSTING_ALERTS_KEY_THERE, 0u, 1u, 0u, "kind=held_back", ""},
        {GOES_OUT_QUIET_DAY, POSTING_ALERTS_KEY_THERE, 0u, 0u, 0u, "alerts: 0 ", ""},
        {GOES_OUT_PAUSED, POSTING_ALERTS_KEY_THERE, 0u, 1u, 0u, "kind=planned_not_going", "asked for a pause"},
        {GOES_OUT_NO_YES, POSTING_ALERTS_KEY_THERE, 0u, 1u, 0u, "kind=planned_not_going", "needs a new yes"},
        {GOES_OUT_TOO_LONG, POSTING_ALERTS_KEY_THERE, 0u, 1u, 0u, "kind=planned_not_going", "longer than this channel takes"},
        {GOES_OUT_NOT_ALLOWED, POSTING_ALERTS_KEY_THERE, 0u, 1u, 0u, "kind=planned_not_going", "do not allow a word or a price"},
        {GOES_OUT_NO_KEY, POSTING_ALERTS_KEY_MISSING, 0u, 1u, 0u, "kind=planned_not_going", "key of this channel is missing"},
        {GOES_OUT_NO_KEY, POSTING_ALERTS_KEY_MISSING, 1u, 1u, 0u, "kind=channel_halted", "planned_posts=1"},
        {GOES_OUT_BY_HAND, POSTING_ALERTS_KEY_THERE, 0u, 0u, 0u, "alerts: 0 ", ""},
        {GOES_OUT_AT_THE_DESK, POSTING_ALERTS_KEY_THERE, 0u, 1u, 0u, "kind=planned_not_going", "not posted through its API"}};
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        planned_check_one(test, &cases[index]);
    }
}

static void planned_check_four_pages(ctest_t *test) {
    CHECK(test, planned_alerts(test, 0u, 16u));
    CHECK(test, strstr(planned_bench.rendered, "alerts: 4 ") != NULL);
    CHECK(test, strstr(planned_bench.rendered, "count=10") != NULL);
    CHECK(test, planned_alerts(test, 1u, 2u));
    CHECK(test, strstr(planned_bench.rendered, "alerts: 4 ") != NULL);
    CHECK(test, strstr(planned_bench.rendered, "count=10") != NULL);
}

static void t_planned_forty_posts_on_four_channels_group_and_page(ctest_t *test) {
    planned_reset(test, POSTING_ALERTS_KEY_THERE);
    for (uint8_t channel = 1u; channel <= 4u; channel++) {
        planned_channel(channel, channel == 4u ? EDITORIAL_MODE_DESK : EDITORIAL_MODE_API,
                        channel == 2u ? 0u : 1u, channel == 3u ? PLANNED_MAX_TEXT : 100u);
        planned_route(channel);
    }
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, false);
    for (uint32_t idx = 0u; idx < 40u; idx++) {
        uint8_t channel = (uint8_t)((idx % 4u) + 1u);
        planned_add_post(idx + 1u, channel, PLANNED_DUE_UTC + (int64_t)idx * 60,
                         channel == 3u ? "A text much longer than sixteen bytes" : "Hello");
        planned_approve(idx);
    }
    planned_check_four_pages(test);
}

CTEST_SUITE("posting_watch_planned",
            {"table_over_every_goes_out_reason", t_planned_table_over_every_goes_out_reason},
            {"forty_posts_on_four_channels_group_and_page", t_planned_forty_posts_on_four_channels_group_and_page})

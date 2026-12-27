#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"
#include "systems/posting/editorial/posting_watch/posting_watch.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/shared/posting_route/posting_route.h"

enum {
    WATCH_PERSON_OWNER = 1,
    WATCH_PERSON_APPROVER = 2,
    WATCH_PERSON_EDITOR = 3,
    WATCH_PERSON_VIEWER = 4,
    WATCH_PERSON_STRANGER = 5,
    WATCH_TEST_CHANNEL = 1,
    WATCH_TEST_EVENT = 1
};

static const int64_t WATCH_NOW_UTC = POSTING_VIEW_BENCH_BASE_US / 1000000;
static const int64_t WATCH_NOW_US = POSTING_VIEW_BENCH_BASE_US;

static posting_view_bench watch_bench;
static posting_ask_access watch_access;
static posting_setup_state watch_owners;
static posting_watch_needs_room watch_room;
static posting_view_facts watch_view;
static posting_watch_needs_facts watch_facts;

static void watch_grant_editor(uint32_t person, uint8_t role) {
    ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof(editorial_posting_editor_set)};
    editorial_posting_editor_set event = {.person = person, .role = role};
    posting_ask_access_on_editor_set(&watch_access, &head, &event);
}

static void watch_grant_approver(uint32_t person) {
    ev_head head = {.kind = EDITORIAL_POSTING_APPROVER_SET, .len = sizeof(editorial_posting_approver_set)};
    editorial_posting_approver_set event = {.person = person, .enabled = 1u};
    posting_ask_access_on_approver_set(&watch_access, &head, &event);
}

static void watch_seed_owner(uint32_t person) {
    static const char email[] = "owner@venue.example.test";
    size_t len = strlen(email);
    watch_owners.people[person - 1u].number = person;
    watch_owners.people[person - 1u].active = 1u;
    watch_owners.people[person - 1u].email_bytes = (uint8_t)len;
    memcpy(watch_owners.people[person - 1u].email, email, len);
    watch_owners.owner_count = 1u;
    watch_owners.owner_bytes[0] = (uint8_t)len;
    memcpy(watch_owners.owner_emails, email, len);
}

static void watch_open_roles(void) {
    posting_ask_init(&watch_access);
    memset(&watch_owners, 0, sizeof watch_owners);
    watch_grant_editor(WATCH_PERSON_OWNER, POSTING_ROLE_EDITOR);
    watch_grant_approver(WATCH_PERSON_OWNER);
    watch_seed_owner(WATCH_PERSON_OWNER);
    watch_grant_editor(WATCH_PERSON_APPROVER, POSTING_ROLE_READER);
    watch_grant_approver(WATCH_PERSON_APPROVER);
    watch_grant_editor(WATCH_PERSON_EDITOR, POSTING_ROLE_EDITOR);
    watch_grant_editor(WATCH_PERSON_VIEWER, POSTING_ROLE_READER);
}

static void watch_open(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&watch_bench));
    posting_view_bench_reset_facts(&watch_bench);
    watch_open_roles();
    posting_alerts_note_switch(posting_view_bench_alerts(), WATCH_TEST_CHANNEL, true);
    watch_view = (posting_view_facts){
        .posts = posting_view_bench_posts(),
        .pubs = posting_view_bench_pubs(),
        .drafting = posting_view_bench_drafting(),
        .alerts = posting_view_bench_alerts(),
        .marks = posting_view_bench_marks(),
        .content = posting_view_bench_content(),
        .follow = posting_view_bench_follow(),
        .rules = posting_view_bench_rules(),
        .week_batch = posting_view_bench_week_batch(),
        .schedule = posting_view_bench_schedule(),
        .owners = &watch_owners,
        .now_utc = WATCH_NOW_UTC,
    };
    watch_facts = (posting_watch_needs_facts){.view = &watch_view, .access = &watch_access, .room = &watch_room};
}

static void watch_seed_post(uint32_t num, uint8_t state, uint8_t channel, int64_t start_utc) {
    posting_view_bench_post_spec spec = {.num = num, .channel = channel, .state = state,
                                         .text = "Draft text", .stamp_us = WATCH_NOW_US,
                                         .event_start_utc = start_utc};
    posting_view_bench_seed_post(&spec);
}

static posting_alert_record *watch_put_alert(uint32_t slot, uint8_t kind, uint32_t post_num, int64_t due_utc) {
    posting_alert_record *record = &posting_view_bench_alerts()->records[slot];
    memset(record, 0, sizeof *record);
    record->active = 1u;
    record->kind = kind;
    record->severity = posting_alerts_severity(kind);
    record->channel = WATCH_TEST_CHANNEL;
    record->first_us = WATCH_NOW_US - 60000000;
    record->last_us = WATCH_NOW_US - 1000000;
    record->count = 1u;
    record->due_utc = due_utc;
    posting_view_bench_id(record->subject, 0x33u, slot + 1u);
    if (post_num > 0u) posting_view_bench_id(record->post_id, 0x10u, post_num);
    return record;
}

static void watch_count_for(uint32_t person, posting_watch_needs_out *out) {
    posting_watch_needs_you(&watch_facts, person, out);
}

static void watch_seed_channel(uint8_t channel, uint8_t mode, uint8_t enabled, uint32_t max_chars) {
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

static void watch_seed_route(uint8_t channel) {
    const posting_route_ids place = {.present = 1u, .count = 1u, .channel = channel,
                                     .items = {{.kind = 1u, .len = 14u, .value = "-1009998887776"}}};
    (void)posting_route_take_ids(&posting_view_bench_content()->places, &place);
}

static void watch_seed_event(void) {
    posting_view_bench_content()->events[0] = (posting_content_event){
        .used = 1u, .has_core = 1u, .has_name = 1u, .start_utc = WATCH_NOW_UTC + 86400,
        .end_utc = WATCH_NOW_UTC + 93600, .status = POSTING_CONTENT_STATUS_PUBLISHED, .name_len = 4u};
    posting_view_bench_id(posting_view_bench_content()->events[0].event_id, 0x20u, WATCH_TEST_EVENT);
    memcpy(posting_view_bench_content()->events[0].name, "Show", 4u);
}

static void watch_seed_planned_post(uint32_t number, uint8_t channel, int64_t due_utc, const char *text) {
    size_t len = strlen(text);
    editorial_post_drafted fact = {.event_start_utc = WATCH_NOW_UTC + 86400, .revision = 1u,
                                   .text_bytes = (uint16_t)len, .channel = channel, .brand = 1u, .lang = {'e', 'n'}};
    posting_book_post *cpost;
    watch_seed_post(number, EDITORIAL_POST_SCHEDULED_STATE, channel, WATCH_NOW_UTC + 86400);
    posting_view_bench_id(posting_view_bench_posts()->entries[number - 1u].event_id, 0x20u, WATCH_TEST_EVENT);
    posting_view_bench_posts()->entries[number - 1u].due_utc = due_utc;
    memcpy(fact.post_id, posting_view_bench_posts()->entries[number - 1u].post_id, EDITORIAL_ID_BYTES);
    posting_view_bench_id(fact.event_id, 0x20u, WATCH_TEST_EVENT);
    (void)posting_content_kit_post(posting_view_bench_content(), &fact, text);
    cpost = &posting_view_bench_content()->posts[number - 1u];
    (void)posting_content_kit_approve(posting_view_bench_content(), cpost->post_id);
    cpost->state = POSTING_BOOK_POST_SCHEDULED;
}

static void watch_check_one_kind(ctest_t *test, uint8_t kind, uint8_t expect_total) {
    posting_alert_record *record;
    posting_watch_needs_out out;
    memset(posting_view_bench_alerts()->records, 0, sizeof posting_view_bench_alerts()->records);
    record = watch_put_alert(0u, kind, 1u, WATCH_NOW_UTC + 14400);
    if (kind == POSTING_ALERT_STAFF_BOT) memset(record->post_id, 0, sizeof record->post_id);
    watch_count_for(WATCH_PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, expect_total);
    record->active = 0u;
    watch_count_for(WATCH_PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 0u);
}

static void t_all_alert_kinds_open_and_closed(ctest_t *test) {
    static const uint8_t EXPECT[POSTING_ALERT_MAX + 1] = {
        0u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 0u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    watch_open(test);
    CHECK_EQ_U64(test, POSTING_ALERT_MAX, 19u);
    watch_seed_post(1u, EDITORIAL_POST_DRAFT, WATCH_TEST_CHANNEL, WATCH_NOW_UTC + 86400);
    for (uint8_t kind = 1u; kind <= POSTING_ALERT_MAX; kind++) {
        watch_check_one_kind(test, kind, EXPECT[kind]);
    }
}

static void watch_seed_leaving_action(uint8_t paused) {
    pub_follow_action *action = &posting_view_bench_follow()->actions[0];
    memset(action, 0, sizeof *action);
    action->channel = WATCH_TEST_CHANNEL;
    action->operation = EDITORIAL_FOLLOW_OP_DELETE;
    action->status = PUB_FOLLOW_STATUS_PENDING;
    action->changed_us = WATCH_NOW_US;
    memcpy(action->pub_id, posting_view_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    memcpy(action->post_id, posting_view_bench_pubs()->records[0].post_id, EDITORIAL_ID_BYTES);
    posting_view_bench_follow()->action_count = 1u;
    if (paused != 0u) {
        posting_view_bench_alerts()->stops.channels[0].paused_until_us = (WATCH_NOW_UTC + 3600) * 1000000LL;
    } else {
        posting_alerts_note_switch(posting_view_bench_alerts(), WATCH_TEST_CHANNEL, false);
    }
}

static void watch_setup_leaving(uint8_t paused) {
    posting_view_bench_pub_spec pub = {.num = 1u, .channel = WATCH_TEST_CHANNEL, .state = EDITORIAL_PUB_LIVE_STATE,
                                       .stamp_us = WATCH_NOW_US};
    watch_seed_event();
    watch_seed_channel(WATCH_TEST_CHANNEL, EDITORIAL_MODE_API, 1u, 100u);
    posting_view_bench_content()->channels[0].desc.flags = EDITORIAL_CHAN_CAN_DELETE;
    watch_seed_route(WATCH_TEST_CHANNEL);
    watch_seed_planned_post(1u, WATCH_TEST_CHANNEL, WATCH_NOW_UTC + 3600, "Withdrawn");
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    posting_view_bench_seed_pub(&pub);
    posting_view_bench_pubs()->records[0].mode = EDITORIAL_MODE_API;
    posting_view_bench_content()->pubs[0] = (posting_book_pub){
        .used = 1u, .channel = WATCH_TEST_CHANNEL, .revision = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
        .mode = EDITORIAL_MODE_API};
    memcpy(posting_view_bench_content()->pubs[0].pub_id, posting_view_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    memcpy(posting_view_bench_content()->pubs[0].post_id, posting_view_bench_pubs()->records[0].post_id, EDITORIAL_ID_BYTES);
    posting_content_kit_sent_here(posting_view_bench_content());
    watch_seed_leaving_action(paused);
}

static void t_computed_rows_nowhere_leaving_and_planned(ctest_t *test) {
    posting_watch_needs_out owner_out;
    posting_watch_needs_out approver_out;
    posting_watch_needs_out editor_out;
    watch_open(test);
    watch_seed_event();
    watch_seed_channel(WATCH_TEST_CHANNEL, EDITORIAL_MODE_API, 1u, 100u);
    watch_seed_planned_post(1u, WATCH_TEST_CHANNEL, WATCH_NOW_UTC + 3600, "No route");
    watch_count_for(WATCH_PERSON_OWNER, &owner_out);
    watch_count_for(WATCH_PERSON_APPROVER, &approver_out);
    watch_count_for(WATCH_PERSON_EDITOR, &editor_out);
    CHECK_EQ_U64(test, owner_out.total, 1u);
    CHECK_EQ_U64(test, approver_out.total, 0u);
    CHECK_EQ_U64(test, editor_out.total, 0u);
    watch_open(test);
    watch_setup_leaving(0u);
    watch_count_for(WATCH_PERSON_APPROVER, &approver_out);
    watch_count_for(WATCH_PERSON_EDITOR, &editor_out);
    CHECK_EQ_U64(test, approver_out.total, 1u);
    CHECK_EQ_U64(test, editor_out.total, 0u);
    watch_open(test);
    watch_setup_leaving(1u);
    watch_count_for(WATCH_PERSON_OWNER, &owner_out);
    CHECK_EQ_U64(test, owner_out.total, 0u);
}

static void t_planned_computed_rows_and_key_unknown(ctest_t *test) {
    posting_watch_needs_out owner_out;
    posting_watch_needs_out editor_out;
    watch_open(test);
    watch_seed_event();
    watch_seed_channel(WATCH_TEST_CHANNEL, EDITORIAL_MODE_API, 1u, 100u);
    watch_seed_route(WATCH_TEST_CHANNEL);
    watch_seed_planned_post(1u, WATCH_TEST_CHANNEL, WATCH_NOW_UTC + 3600, "Hello");
    posting_view_bench_alerts()->keys[POSTING_KEYS_TELEGRAM_BOT_LIVE - 1u].state = POSTING_ALERTS_KEY_UNKNOWN;
    posting_view_bench_alerts()->keys[POSTING_KEYS_TELEGRAM_BOT_TEST - 1u].state = POSTING_ALERTS_KEY_UNKNOWN;
    watch_count_for(WATCH_PERSON_OWNER, &owner_out);
    watch_count_for(WATCH_PERSON_EDITOR, &editor_out);
    CHECK_EQ_U64(test, owner_out.total, 1u);
    CHECK_EQ_U64(test, editor_out.total, 1u);
    posting_view_bench_alerts()->keys[POSTING_KEYS_TELEGRAM_BOT_LIVE - 1u].state = POSTING_ALERTS_KEY_THERE;
    posting_view_bench_alerts()->keys[POSTING_KEYS_TELEGRAM_BOT_TEST - 1u].state = POSTING_ALERTS_KEY_THERE;
    posting_alerts_note_switch(posting_view_bench_alerts(), WATCH_TEST_CHANNEL, false);
    watch_count_for(WATCH_PERSON_OWNER, &owner_out);
    watch_count_for(WATCH_PERSON_EDITOR, &editor_out);
    CHECK_EQ_U64(test, owner_out.total, 1u);
    CHECK_EQ_U64(test, editor_out.total, 0u);
}

static void t_informing_rows_are_not_counted(ctest_t *test) {
    posting_alert_record *record;
    posting_watch_needs_out out;
    posting_view_bench_pub_spec pub = {.num = 1u, .channel = WATCH_TEST_CHANNEL, .state = EDITORIAL_PUB_DUE_STATE,
                                       .stamp_us = WATCH_NOW_US};
    watch_open(test);
    watch_seed_post(1u, EDITORIAL_POST_STALE_STATE, WATCH_TEST_CHANNEL, WATCH_NOW_UTC + 86400);
    (void)watch_put_alert(0u, POSTING_ALERT_DESK_JOB, 0u, 0);
    record = watch_put_alert(1u, POSTING_ALERT_POST_MISSED, 1u, WATCH_NOW_UTC - 60);
    record->reason = MISSED_WORDS_CHANNEL_OFF;
    record->severity = POSTING_ALERT_SEVERITY_INFO;
    posting_view_bench_seed_pub(&pub);
    posting_view_bench_pubs()->records[0].mode = EDITORIAL_MODE_API;
    posting_view_bench_pubs()->records[0].due_utc = WATCH_NOW_UTC - 86400;
    posting_alerts_note_switch(posting_view_bench_alerts(), WATCH_TEST_CHANNEL, false);
    watch_count_for(WATCH_PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 0u);
    CHECK_EQ_U64(test, out.missed, 0u);
    CHECK_EQ_I64(test, out.first_utc, 0);
}

static void t_rights_filter_by_role(ctest_t *test) {
    posting_watch_needs_out owner_out;
    posting_watch_needs_out approver_out;
    posting_watch_needs_out editor_out;
    posting_watch_needs_out viewer_out;
    posting_watch_needs_out stranger_out;
    watch_open(test);
    watch_seed_post(1u, EDITORIAL_POST_DRAFT, WATCH_TEST_CHANNEL, WATCH_NOW_UTC + 86400);
    watch_seed_post(2u, EDITORIAL_POST_APPROVED_STATE, WATCH_TEST_CHANNEL, WATCH_NOW_UTC + 86400);
    (void)watch_put_alert(0u, POSTING_ALERT_DRAFT_WAIT, 1u, 0);
    (void)watch_put_alert(1u, POSTING_ALERT_POST_FAILED, 2u, WATCH_NOW_UTC + 14400);
    (void)watch_put_alert(2u, POSTING_ALERT_STAFF_BOT, 0u, 0);
    watch_count_for(WATCH_PERSON_OWNER, &owner_out);
    watch_count_for(WATCH_PERSON_APPROVER, &approver_out);
    watch_count_for(WATCH_PERSON_EDITOR, &editor_out);
    watch_count_for(WATCH_PERSON_VIEWER, &viewer_out);
    watch_count_for(WATCH_PERSON_STRANGER, &stranger_out);
    CHECK_EQ_U64(test, owner_out.total, 3u);
    CHECK_EQ_U64(test, approver_out.total, 1u);
    CHECK_EQ_U64(test, editor_out.total, 1u);
    CHECK_EQ_U64(test, viewer_out.total, 0u);
    CHECK_EQ_U64(test, stranger_out.total, 0u);
    CHECK_EQ_I64(test, stranger_out.first_utc, 0);
    CHECK_EQ_U64(test, stranger_out.alert_steps, 0u);
}

static void t_viewer_gets_zero_even_on_show_row(ctest_t *test) {
    posting_watch_needs_out owner_out;
    posting_watch_needs_out viewer_out;
    watch_open(test);
    watch_seed_post(1u, EDITORIAL_POST_DRAFT, WATCH_TEST_CHANNEL, WATCH_NOW_UTC + 86400);
    (void)watch_put_alert(0u, POSTING_ALERT_WEEK_CHANGED, 1u, WATCH_NOW_UTC + 14400);
    watch_count_for(WATCH_PERSON_OWNER, &owner_out);
    watch_count_for(WATCH_PERSON_VIEWER, &viewer_out);
    CHECK_EQ_U64(test, owner_out.total, 1u);
    CHECK_EQ_U64(test, viewer_out.total, 0u);
    CHECK_EQ_I64(test, viewer_out.first_utc, 0);
}

static void watch_check_edge(ctest_t *test, int64_t offset_s, uint32_t expect_soon, uint32_t expect_missed) {
    posting_watch_needs_out out;
    memset(posting_view_bench_alerts()->records, 0, sizeof posting_view_bench_alerts()->records);
    (void)watch_put_alert(0u, POSTING_ALERT_APPROVAL_LOST, 1u, WATCH_NOW_UTC + offset_s);
    watch_count_for(WATCH_PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 1u);
    CHECK_EQ_U64(test, out.soon, expect_soon);
    CHECK_EQ_U64(test, out.missed, expect_missed);
    CHECK_EQ_I64(test, out.first_utc, WATCH_NOW_UTC + offset_s);
}

static void t_two_hour_boundary(ctest_t *test) {
    watch_open(test);
    watch_seed_post(1u, EDITORIAL_POST_STALE_STATE, WATCH_TEST_CHANNEL, WATCH_NOW_UTC + 86400);
    watch_check_edge(test, 7201, 0u, 0u);
    watch_check_edge(test, 7200, 0u, 0u);
    watch_check_edge(test, 7199, 1u, 0u);
    watch_check_edge(test, 0, 0u, 1u);
    watch_check_edge(test, -1, 0u, 1u);
}

static void t_empty_duplicate_and_forty_drafts(ctest_t *test) {
    posting_watch_needs_out out;
    watch_open(test);
    watch_count_for(WATCH_PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 0u);
    CHECK_EQ_U64(test, out.alert_steps, 512u);
    CHECK_EQ_U64(test, out.post_steps, 2048u);
    CHECK_EQ_U64(test, out.pub_steps, 4096u);
    CHECK_EQ_U64(test, out.planned_steps, POSTING_WATCH_PLANNED_GROUPS);
    watch_seed_post(1u, EDITORIAL_POST_DRAFT, WATCH_TEST_CHANNEL, WATCH_NOW_UTC + 86400);
    (void)watch_put_alert(0u, POSTING_ALERT_DRAFT_WAIT, 1u, 0);
    (void)watch_put_alert(1u, POSTING_ALERT_WEEK_CHANGED, 1u, WATCH_NOW_UTC + 3600);
    watch_count_for(WATCH_PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 1u);
    CHECK_EQ_I64(test, out.first_utc, WATCH_NOW_UTC + 3600);
    memset(posting_view_bench_alerts()->records, 0, sizeof posting_view_bench_alerts()->records);
    for (uint32_t idx = 0u; idx < 40u; idx++) {
        watch_seed_post(10u + idx, EDITORIAL_POST_DRAFT, WATCH_TEST_CHANNEL, WATCH_NOW_UTC + 172800);
        (void)watch_put_alert(idx, POSTING_ALERT_DRAFT_WAIT, 10u + idx, 0);
    }
    watch_count_for(WATCH_PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 40u);
}

static void t_channel_row_counts_all_posts_with_other_row(ctest_t *test) {
    posting_watch_needs_out owner_out;
    posting_watch_needs_out editor_out;
    watch_open(test);
    watch_seed_event();
    watch_seed_channel(WATCH_TEST_CHANNEL, EDITORIAL_MODE_API, 1u, 100u);
    watch_seed_route(WATCH_TEST_CHANNEL);
    posting_view_bench_alerts()->keys[POSTING_KEYS_TELEGRAM_BOT_LIVE - 1u].state = POSTING_ALERTS_KEY_THERE;
    posting_view_bench_alerts()->keys[POSTING_KEYS_TELEGRAM_BOT_TEST - 1u].state = POSTING_ALERTS_KEY_THERE;
    for (uint32_t idx = 0u; idx < 3u; idx++) {
        watch_seed_planned_post(1u + idx, WATCH_TEST_CHANNEL, WATCH_NOW_UTC + 3600 + (int64_t)idx * 60, "Hello");
    }
    posting_alerts_note_switch(posting_view_bench_alerts(), WATCH_TEST_CHANNEL, false);
    (void)watch_put_alert(0u, POSTING_ALERT_WEEK_CHANGED, 1u, WATCH_NOW_UTC + 14400);
    watch_count_for(WATCH_PERSON_OWNER, &owner_out);
    watch_count_for(WATCH_PERSON_EDITOR, &editor_out);
    CHECK_EQ_U64(test, owner_out.total, 4u);
    CHECK_EQ_U64(test, editor_out.total, 1u);
    CHECK_EQ_U64(test, owner_out.first_kind, POSTING_WATCH_FIRST_CHANNEL);
    CHECK_EQ_I64(test, owner_out.first_utc, WATCH_NOW_UTC + 3600);
}

static void t_full_512_alerts_and_cost(ctest_t *test) {
    posting_watch_needs_out out;
    watch_open(test);
    for (uint32_t idx = 0u; idx < 512u; idx++) {
        watch_seed_post(1u + idx, EDITORIAL_POST_DRAFT, WATCH_TEST_CHANNEL, WATCH_NOW_UTC + 172800);
        (void)watch_put_alert(idx, POSTING_ALERT_DRAFT_WAIT, 1u + idx, 0);
    }
    watch_count_for(WATCH_PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 512u);
    CHECK_EQ_U64(test, out.alert_steps, 512u);
    CHECK_EQ_U64(test, out.post_steps, 2048u);
    CHECK_EQ_U64(test, out.pub_steps, 4096u);
    CHECK_EQ_U64(test, out.planned_steps, POSTING_WATCH_PLANNED_GROUPS);
}

static void watch_say_text(const posting_watch_needs_out *out, const posting_when_moment *moment, char room[160]) {
    posting_view_buf buf = {.data = room, .cap = 159u};
    memset(room, 0, 160u);
    posting_watch_say_needs_you(out, moment, &buf);
}

static void t_say_sentences(ctest_t *test) {
    posting_when_moment friday = {.utc = WATCH_NOW_UTC + 3600, .year = 2027u, .month = 1u, .day = 8u,
                                  .hour = 18u, .minute = 0u, .weekday = 4u, .is_local = 1u};
    posting_watch_needs_out out = {0};
    char room[160];
    watch_say_text(&out, &friday, room);
    CHECK_EQ_STR(test, room, "");
    out.total = 1u;
    watch_say_text(&out, &friday, room);
    CHECK_EQ_STR(test, room, "1 post needs you.");
    out.first_utc = friday.utc;
    out.first_is_soon = 1u;
    watch_say_text(&out, &friday, room);
    CHECK_EQ_STR(test, room, "1 post needs you before Friday, 8 January 2027 at 18:00: it has no yes yet.");
    out.total = 2u;
    watch_say_text(&out, &friday, room);
    CHECK_EQ_STR(test, room, "2 posts need you, the first by Friday, 8 January 2027 at 18:00.");
    out.first_utc = 0;
    watch_say_text(&out, &friday, room);
    CHECK_EQ_STR(test, room, "2 posts need you.");
}

CTEST_SUITE("posting_watch_needs_you",
            {"all_alert_kinds_open_and_closed", t_all_alert_kinds_open_and_closed},
            {"computed_rows_nowhere_leaving_and_planned", t_computed_rows_nowhere_leaving_and_planned},
            {"planned_computed_rows_and_key_unknown", t_planned_computed_rows_and_key_unknown},
            {"informing_rows_are_not_counted", t_informing_rows_are_not_counted},
            {"rights_filter_by_role", t_rights_filter_by_role},
            {"viewer_gets_zero_even_on_show_row", t_viewer_gets_zero_even_on_show_row},
            {"two_hour_boundary", t_two_hour_boundary},
            {"empty_duplicate_and_forty_drafts", t_empty_duplicate_and_forty_drafts},
            {"channel_row_counts_all_posts_with_other_row", t_channel_row_counts_all_posts_with_other_row},
            {"full_512_alerts_and_cost", t_full_512_alerts_and_cost},
            {"say_sentences", t_say_sentences})

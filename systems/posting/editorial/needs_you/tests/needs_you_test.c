#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/needs_you/needs_you.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

enum {
    PERSON_OWNER = 1,
    PERSON_APPROVER = 2,
    PERSON_EDITOR = 3,
    PERSON_VIEWER = 4,
    PERSON_STRANGER = 5,
    NEED_TEST_CHANNEL = 1
};

static const int64_t NEED_NOW_UTC = 1800000000;
static const int64_t NEED_NOW_US = 1800000000000000;

static posting_view_bench need_bench;
static posting_ask_access need_access;
static posting_setup_state need_owners;
static needs_you_room need_room;
static posting_view_facts need_view;
static needs_you_facts need_facts;

static void need_grant_editor(uint32_t person, uint8_t role) {
    ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof(editorial_posting_editor_set)};
    editorial_posting_editor_set event = {.person = person, .role = role};
    posting_ask_access_on_editor_set(&need_access, &head, &event);
}

static void need_grant_approver(uint32_t person) {
    ev_head head = {.kind = EDITORIAL_POSTING_APPROVER_SET, .len = sizeof(editorial_posting_approver_set)};
    editorial_posting_approver_set event = {.person = person, .enabled = 1u};
    posting_ask_access_on_approver_set(&need_access, &head, &event);
}

static void need_seed_owner(uint32_t person) {
    static const char email[] = "owner@venue.example.test";
    size_t len = strlen(email);
    if (len > POSTING_SETUP_EMAIL_MAX) return;
    need_owners.people[person - 1u].number = person;
    need_owners.people[person - 1u].active = 1u;
    need_owners.people[person - 1u].email_bytes = (uint8_t)len;
    memcpy(need_owners.people[person - 1u].email, email, len);
    need_owners.owner_count = 1u;
    need_owners.owner_bytes[0] = (uint8_t)len;
    memcpy(need_owners.owner_emails, email, len);
}

static void need_open(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&need_bench));
    posting_view_bench_reset_facts(&need_bench);
    posting_ask_init(&need_access);
    memset(&need_owners, 0, sizeof need_owners);
    need_grant_editor(PERSON_OWNER, POSTING_ROLE_EDITOR);
    need_grant_approver(PERSON_OWNER);
    need_seed_owner(PERSON_OWNER);
    need_grant_editor(PERSON_APPROVER, POSTING_ROLE_READER);
    need_grant_approver(PERSON_APPROVER);
    need_grant_editor(PERSON_EDITOR, POSTING_ROLE_EDITOR);
    need_grant_editor(PERSON_VIEWER, POSTING_ROLE_READER);
    need_view = (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                     .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                     .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                     .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                     .week_batch = posting_view_bench_week_batch(),
                                     .schedule = posting_view_bench_schedule(), .owners = &need_owners,
                                     .now_utc = NEED_NOW_UTC};
    need_facts = (needs_you_facts){.view = &need_view, .access = &need_access, .room = &need_room};
}

static void need_seed_post(uint32_t num, uint8_t state, uint8_t channel, int64_t start_utc) {
    posting_view_bench_post_spec spec = {.num = num, .channel = channel, .state = state,
                                         .text = "Draft text", .stamp_us = NEED_NOW_US,
                                         .event_start_utc = start_utc};
    posting_view_bench_seed_post(&spec);
}

static posting_alert_record *need_put_alert(uint32_t slot, uint8_t kind, uint32_t post_num, int64_t due_utc) {
    posting_alert_record *record = &posting_view_bench_alerts()->records[slot];
    memset(record, 0, sizeof *record);
    record->active = 1u;
    record->kind = kind;
    record->severity = posting_alerts_severity(kind);
    record->channel = NEED_TEST_CHANNEL;
    record->first_us = NEED_NOW_US - 60000000;
    record->last_us = NEED_NOW_US - 1000000;
    record->count = 1u;
    record->due_utc = due_utc;
    posting_view_bench_id(record->subject, 0x33u, slot + 1u);
    if (post_num > 0u) posting_view_bench_id(record->post_id, 0x10u, post_num);
    return record;
}

static void need_count_for(uint32_t person, needs_you_out *out) {
    needs_you_count(&need_facts, person, out);
}

static void need_check_one_kind(ctest_t *test, uint8_t kind, uint8_t expect_total) {
    posting_alert_record *record;
    needs_you_out out;
    memset(posting_view_bench_alerts()->records, 0, sizeof posting_view_bench_alerts()->records);
    record = need_put_alert(0u, kind, 1u, NEED_NOW_UTC + 14400);
    if (kind == POSTING_ALERT_STAFF_BOT) memset(record->post_id, 0, sizeof record->post_id);
    need_count_for(PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, expect_total);
    record->active = 0u;
    need_count_for(PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 0u);
}

static void t_all_alert_kinds_open_and_closed(ctest_t *test) {
    static const uint8_t EXPECT[POSTING_ALERT_MAX + 1] = {
        0u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 0u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    need_open(test);
    CHECK_EQ_U64(test, POSTING_ALERT_MAX, 19u);
    need_seed_post(1u, EDITORIAL_POST_DRAFT, NEED_TEST_CHANNEL, NEED_NOW_UTC + 86400);
    for (uint8_t kind = 1u; kind <= POSTING_ALERT_MAX; kind++) {
        need_check_one_kind(test, kind, EXPECT[kind]);
    }
}

static void t_informing_rows_are_not_counted(ctest_t *test) {
    posting_alert_record *record;
    needs_you_out out;
    need_open(test);
    need_seed_post(1u, EDITORIAL_POST_STALE_STATE, NEED_TEST_CHANNEL, NEED_NOW_UTC + 86400);
    (void)need_put_alert(0u, POSTING_ALERT_DESK_JOB, 0u, 0);
    record = need_put_alert(1u, POSTING_ALERT_POST_MISSED, 1u, NEED_NOW_UTC - 60);
    record->reason = MISSED_WORDS_CHANNEL_OFF;
    record->severity = POSTING_ALERT_SEVERITY_INFO;
    need_count_for(PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 0u);
    CHECK_EQ_U64(test, out.missed, 0u);
    CHECK_EQ_I64(test, out.first_utc, 0);
}

static void t_rights_filter_by_role(ctest_t *test) {
    needs_you_out owner_out;
    needs_you_out approver_out;
    needs_you_out editor_out;
    needs_you_out viewer_out;
    needs_you_out stranger_out;
    need_open(test);
    need_seed_post(1u, EDITORIAL_POST_DRAFT, NEED_TEST_CHANNEL, NEED_NOW_UTC + 86400);
    need_seed_post(2u, EDITORIAL_POST_APPROVED_STATE, NEED_TEST_CHANNEL, NEED_NOW_UTC + 86400);
    (void)need_put_alert(0u, POSTING_ALERT_DRAFT_WAIT, 1u, 0);
    (void)need_put_alert(1u, POSTING_ALERT_POST_FAILED, 2u, NEED_NOW_UTC + 14400);
    (void)need_put_alert(2u, POSTING_ALERT_STAFF_BOT, 0u, 0);
    need_count_for(PERSON_OWNER, &owner_out);
    need_count_for(PERSON_APPROVER, &approver_out);
    need_count_for(PERSON_EDITOR, &editor_out);
    need_count_for(PERSON_VIEWER, &viewer_out);
    need_count_for(PERSON_STRANGER, &stranger_out);
    CHECK_EQ_U64(test, owner_out.total, 3u);
    CHECK_EQ_U64(test, approver_out.total, 1u);
    CHECK_EQ_U64(test, editor_out.total, 1u);
    CHECK_EQ_U64(test, viewer_out.total, 0u);
    CHECK_EQ_U64(test, stranger_out.total, 0u);
    CHECK_EQ_I64(test, stranger_out.first_utc, 0);
    CHECK_EQ_U64(test, stranger_out.alert_steps, 0u);
}

static void need_check_edge(ctest_t *test, int64_t offset_s, uint32_t expect_soon, uint32_t expect_missed) {
    needs_you_out out;
    memset(posting_view_bench_alerts()->records, 0, sizeof posting_view_bench_alerts()->records);
    (void)need_put_alert(0u, POSTING_ALERT_APPROVAL_LOST, 1u, NEED_NOW_UTC + offset_s);
    need_count_for(PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 1u);
    CHECK_EQ_U64(test, out.soon, expect_soon);
    CHECK_EQ_U64(test, out.missed, expect_missed);
    CHECK_EQ_I64(test, out.first_utc, NEED_NOW_UTC + offset_s);
}

static void t_two_hour_boundary(ctest_t *test) {
    need_open(test);
    need_seed_post(1u, EDITORIAL_POST_STALE_STATE, NEED_TEST_CHANNEL, NEED_NOW_UTC + 86400);
    need_check_edge(test, 7201, 0u, 0u);
    need_check_edge(test, 7200, 0u, 0u);
    need_check_edge(test, 7199, 1u, 0u);
    need_check_edge(test, 0, 0u, 1u);
    need_check_edge(test, -1, 0u, 1u);
}

static void t_empty_duplicate_and_forty_drafts(ctest_t *test) {
    needs_you_out out;
    need_open(test);
    need_count_for(PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 0u);
    CHECK_EQ_U64(test, out.alert_steps, 512u);
    CHECK_EQ_U64(test, out.post_steps, 2048u);
    CHECK_EQ_U64(test, out.pub_steps, 4096u);
    need_seed_post(1u, EDITORIAL_POST_DRAFT, NEED_TEST_CHANNEL, NEED_NOW_UTC + 86400);
    (void)need_put_alert(0u, POSTING_ALERT_DRAFT_WAIT, 1u, 0);
    (void)need_put_alert(1u, POSTING_ALERT_WEEK_CHANGED, 1u, NEED_NOW_UTC + 3600);
    need_count_for(PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 1u);
    CHECK_EQ_I64(test, out.first_utc, NEED_NOW_UTC + 3600);
    memset(posting_view_bench_alerts()->records, 0, sizeof posting_view_bench_alerts()->records);
    for (uint32_t idx = 0u; idx < 40u; idx++) {
        need_seed_post(10u + idx, EDITORIAL_POST_DRAFT, NEED_TEST_CHANNEL, NEED_NOW_UTC + 172800);
        (void)need_put_alert(idx, POSTING_ALERT_DRAFT_WAIT, 10u + idx, 0);
    }
    need_count_for(PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 40u);
}

static void t_full_512_alerts_and_cost(ctest_t *test) {
    needs_you_out out;
    need_open(test);
    for (uint32_t idx = 0u; idx < 512u; idx++) {
        need_seed_post(1u + idx, EDITORIAL_POST_DRAFT, NEED_TEST_CHANNEL, NEED_NOW_UTC + 172800);
        (void)need_put_alert(idx, POSTING_ALERT_DRAFT_WAIT, 1u + idx, 0);
    }
    need_count_for(PERSON_OWNER, &out);
    CHECK_EQ_U64(test, out.total, 512u);
    CHECK_EQ_U64(test, out.alert_steps, 512u);
    CHECK_EQ_U64(test, out.post_steps, 2048u);
    CHECK_EQ_U64(test, out.pub_steps, 4096u);
}

static void need_say_text(const needs_you_out *out, const posting_when_moment *moment, char room[160]) {
    posting_view_buf buf = {.data = room, .cap = 159u};
    memset(room, 0, 160u);
    needs_you_say(out, moment, &buf);
}

static void t_say_sentences(ctest_t *test) {
    posting_when_moment friday = {.utc = NEED_NOW_UTC + 3600, .year = 2027u, .month = 1u, .day = 8u,
                                  .hour = 18u, .minute = 0u, .weekday = 4u, .is_local = 1u};
    needs_you_out out = {0};
    char room[160];
    need_say_text(&out, &friday, room);
    CHECK_EQ_STR(test, room, "");
    out.total = 1u;
    need_say_text(&out, &friday, room);
    CHECK_EQ_STR(test, room, "1 post needs you.");
    out.first_utc = friday.utc;
    out.first_is_soon = 1u;
    need_say_text(&out, &friday, room);
    CHECK_EQ_STR(test, room, "1 post needs you before Friday, 8 January 2027 at 18:00: it has no yes yet.");
    out.total = 2u;
    need_say_text(&out, &friday, room);
    CHECK_EQ_STR(test, room, "2 posts need you, the first by Friday, 8 January 2027 at 18:00.");
    out.first_utc = 0;
    need_say_text(&out, &friday, room);
    CHECK_EQ_STR(test, room, "2 posts need you.");
}

CTEST_SUITE("needs_you",
            {"all_alert_kinds_open_and_closed", t_all_alert_kinds_open_and_closed},
            {"informing_rows_are_not_counted", t_informing_rows_are_not_counted},
            {"rights_filter_by_role", t_rights_filter_by_role},
            {"two_hour_boundary", t_two_hour_boundary},
            {"empty_duplicate_and_forty_drafts", t_empty_duplicate_and_forty_drafts},
            {"full_512_alerts_and_cost", t_full_512_alerts_and_cost},
            {"say_sentences", t_say_sentences})

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

static posts_state facts_marks_posts;
static publications_book facts_marks_pubs;
static drafting_state facts_marks_drafting;
static posting_alerts_state facts_marks_alerts;
static pub_marks_state facts_marks_pub_marks;
static posting_content_state facts_marks_content;
static pub_follow_state facts_marks_follow;
static rules_state facts_marks_rules;
static schedule_state facts_marks_schedule;
static posting_view_order facts_marks_order;
static char facts_marks_text[1024];
static posting_parts facts_marks_parts;
static uint8_t facts_marks_post_id[EDITORIAL_ID_BYTES];
static uint8_t facts_marks_event_id[EDITORIAL_ID_BYTES];
static uint8_t facts_marks_pub_id[EDITORIAL_ID_BYTES];

static posting_view_facts facts_marks_facts(void) {
    return (posting_view_facts){
        .posts = &facts_marks_posts, .pubs = &facts_marks_pubs,
        .drafting = &facts_marks_drafting, .alerts = &facts_marks_alerts,
        .marks = &facts_marks_pub_marks, .content = &facts_marks_content,
        .follow = &facts_marks_follow, .rules = &facts_marks_rules,
        .schedule = &facts_marks_schedule, .order = &facts_marks_order,
        .now_utc = 1800000000};
}

static posting_view_buf facts_marks_buf(void) {
    memset(&facts_marks_parts, 0, sizeof facts_marks_parts);
    memset(facts_marks_text, 0, sizeof facts_marks_text);
    return (posting_view_buf){.data = facts_marks_text,
                              .cap = sizeof facts_marks_text - 1u,
                              .parts = &facts_marks_parts};
}

static void facts_marks_reset_books(void) {
    memset(&facts_marks_posts, 0, sizeof facts_marks_posts);
    memset(&facts_marks_pubs, 0, sizeof facts_marks_pubs);
    memset(&facts_marks_drafting, 0, sizeof facts_marks_drafting);
    memset(&facts_marks_alerts, 0, sizeof facts_marks_alerts);
    memset(&facts_marks_pub_marks, 0, sizeof facts_marks_pub_marks);
    memset(&facts_marks_content, 0, sizeof facts_marks_content);
    memset(&facts_marks_follow, 0, sizeof facts_marks_follow);
    memset(&facts_marks_rules, 0, sizeof facts_marks_rules);
    memset(&facts_marks_schedule, 0, sizeof facts_marks_schedule);
    memset(&facts_marks_order, 0, sizeof facts_marks_order);
    memset(facts_marks_post_id, 0x12u, EDITORIAL_ID_BYTES);
    memset(facts_marks_event_id, 0x22u, EDITORIAL_ID_BYTES);
    memset(facts_marks_pub_id, 0x32u, EDITORIAL_ID_BYTES);
}

static void facts_marks_reset_pub(uint8_t pub_state, uint8_t pub_mode) {
    facts_marks_pubs.records[0] = (publications_record){
        .channel = 1u, .revision = 2u, .state = pub_state, .mode = pub_mode,
        .due_utc = 1800003600, .changed_us = 1800000000LL * 1000000LL};
    memcpy(facts_marks_pubs.records[0].post_id, facts_marks_post_id, EDITORIAL_ID_BYTES);
    memcpy(facts_marks_pubs.records[0].pub_id, facts_marks_pub_id, EDITORIAL_ID_BYTES);
    facts_marks_pubs.count = 1u;
    (void)posting_pub_index_insert(facts_marks_pubs.index, facts_marks_pub_id, 0u);
    facts_marks_content.pubs[0] = (posting_content_pub){
        .used = 1u, .channel = 1u, .revision = 2u, .state = pub_state,
        .mode = pub_mode == EDITORIAL_MODE_API ? POSTING_BOOK_MODE_API : POSTING_BOOK_MODE_DESK};
    memcpy(facts_marks_content.pubs[0].post_id, facts_marks_post_id, EDITORIAL_ID_BYTES);
    memcpy(facts_marks_content.pubs[0].pub_id, facts_marks_pub_id, EDITORIAL_ID_BYTES);
}

static void facts_marks_reset(uint8_t post_state, uint8_t pub_state, uint8_t pub_mode) {
    facts_marks_reset_books();
    facts_marks_posts.entries[0] = (posts_entry){
        .channel = 1u, .revision = 2u, .state = post_state,
        .event_start_utc = 1800864000, .text_bytes = 5u};
    memcpy(facts_marks_posts.entries[0].post_id, facts_marks_post_id, EDITORIAL_ID_BYTES);
    memcpy(facts_marks_posts.entries[0].event_id, facts_marks_event_id, EDITORIAL_ID_BYTES);
    memcpy(facts_marks_posts.texts[0], "Hello", 5u);
    facts_marks_posts.count = 1u;
    facts_marks_content.posts[0] = (posting_content_post){
        .used = 1u, .channel = 1u, .revision = 2u, .state = post_state,
        .event_start_utc = 1800864000, .text_bytes = 5u};
    memcpy(facts_marks_content.posts[0].post_id, facts_marks_post_id, EDITORIAL_ID_BYTES);
    memcpy(facts_marks_content.posts[0].event_id, facts_marks_event_id, EDITORIAL_ID_BYTES);
    memcpy(facts_marks_content.posts[0].text, "Hello", 5u);
    facts_marks_reset_pub(pub_state, pub_mode);
}

static void facts_marks_check(ctest_t *test, const posting_view_buf *buf, uint8_t want_mark) {
    CHECK(test, posting_view_buf_part_of(buf, POSTING_PART_DO).len > 0u);
    CHECK_EQ_U64(test, buf->parts->against_yes, want_mark);
    CHECK(test, buf->parts->against_yes != 0u);
}

static void t_facts_marks_settle_and_answer(ctest_t *test) {
    posting_view_facts facts = facts_marks_facts();
    const post_known_books books = posting_facts_books(&facts);
    posting_view_buf buf;
    posting_alert_record alert = {.active = 1u, .channel = 1u, .kind = POSTING_ALERT_APPROVAL_LOST};
    facts_marks_reset(EDITORIAL_POST_DRAFT, EDITORIAL_PUB_UNKNOWN_STATE, EDITORIAL_MODE_API);
    memcpy(alert.post_id, facts_marks_post_id, EDITORIAL_ID_BYTES);
    memcpy(alert.subject, facts_marks_pub_id, EDITORIAL_ID_BYTES);
    buf = facts_marks_buf();
    CHECK(test, posting_facts_put_settle_first(&buf, &facts, &alert, facts_marks_pub_id));
    facts_marks_check(test, &buf, 2u);
    facts_marks_reset(EDITORIAL_POST_DRAFT, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_MODE_MANUAL);
    facts_marks_pubs.records[0].reason = EDITORIAL_WAIT_UNKNOWN;
    facts_marks_alerts.records[0] = (posting_alert_record){
        .active = 1u, .channel = 1u, .kind = POSTING_ALERT_PUB_WAIT};
    memcpy(facts_marks_alerts.records[0].subject, facts_marks_pub_id, EDITORIAL_ID_BYTES);
    buf = facts_marks_buf();
    CHECK(test, posting_facts_put_settle_first(&buf, &facts, &alert, facts_marks_pub_id));
    facts_marks_check(test, &buf, 2u);
    alert.kind = POSTING_ALERT_UNKNOWN_GAVE_UP;
    facts_marks_pubs.records[0].state = EDITORIAL_PUB_UNKNOWN_STATE;
    facts_marks_pubs.records[0].mode = EDITORIAL_MODE_API;
    buf = facts_marks_buf();
    CHECK(test, post_known_put_answer_step(&books, &buf, &alert));
    facts_marks_check(test, &buf, 2u);
}

static void t_facts_marks_quiet_nowhere_need(ctest_t *test) {
    posting_view_facts facts = facts_marks_facts();
    posting_view_buf buf;
    facts_marks_reset(EDITORIAL_POST_DRAFT, EDITORIAL_PUB_LIVE_STATE, EDITORIAL_MODE_API);
    facts_marks_content.channels[0].has_desc = 1u;
    facts_marks_content.channels[0].enabled = 1u;
    facts_marks_content.channels[0].mode = EDITORIAL_MODE_API;
    facts_marks_content.channels[0].desc = (editorial_channel_desc){
        .channel = 1u, .mode = EDITORIAL_MODE_API, .enabled = 1u};
    facts_marks_content.places.routes[0] = (posting_route_row){
        .used = 1u, .enabled = 1u, .channel = 1u, .route_id = 1u, .kind_mask = 15u};
    buf = facts_marks_buf();
    posting_facts_put_quiet_row(&buf, &facts, &facts_marks_posts.entries[0]);
    facts_marks_check(test, &buf, 2u);
    buf = facts_marks_buf();
    posting_facts_put_nowhere_row(&buf, &facts, &facts_marks_posts.entries[0]);
    facts_marks_check(test, &buf, 2u);
    facts_marks_posts.entries[0].text_bytes = 0u;
    facts_marks_content.posts[0].text_bytes = 0u;
    buf = facts_marks_buf();
    posting_facts_put_need_wait(&buf, &facts, &facts_marks_posts.entries[0], false);
    facts_marks_check(test, &buf, 2u);
}

static void facts_marks_seed_stand(void) {
    facts_marks_reset(EDITORIAL_POST_APPROVED_STATE, EDITORIAL_PUB_LIVE_STATE, EDITORIAL_MODE_API);
    facts_marks_pubs.records[0].revision = 1u;
    facts_marks_pubs.records[0].due_utc = 0;
    facts_marks_content.pubs[0].revision = 1u;
    facts_marks_content.pubs[0].remote_id_bytes = 2u;
    memcpy(facts_marks_content.pubs[0].remote_id, "42", 2u);
    facts_marks_pubs.channels[0].channel = 1u;
    facts_marks_pubs.channels[0].enabled = 1u;
    facts_marks_content.posts[0].approval_form = 2u;
    facts_marks_content.posts[0].approved_hash[0] = 1u;
    facts_marks_content.posts[0].older_live = POSTING_CONTENT_LIVE_KEPT;
    facts_marks_content.channels[0].has_desc = 1u;
    facts_marks_content.channels[0].enabled = 1u;
    facts_marks_content.channels[0].mode = EDITORIAL_MODE_API;
    facts_marks_content.channels[0].desc = (editorial_channel_desc){
        .channel = 1u, .mode = EDITORIAL_MODE_API, .flags = 0u, .enabled = 1u};
    facts_marks_content.events[0] = (posting_content_event){
        .used = 1u, .has_core = 1u, .status = POSTING_CONTENT_STATUS_PUBLISHED,
        .start_utc = 1800864000};
    memcpy(facts_marks_content.events[0].event_id, facts_marks_event_id, EDITORIAL_ID_BYTES);
    facts_marks_content.places.routes[0] = (posting_route_row){
        .used = 1u, .enabled = 1u, .channel = 1u, .route_id = 1u, .kind_mask = 15u};
    facts_marks_content.places.channel_route_ids[0].present = 1u;
    facts_marks_content.places.channel_route_ids[0].channel = 1u;
    facts_marks_content.places.channel_route_ids[0].count = 1u;
    facts_marks_content.places.channel_route_ids[0].items[0] = (posting_route_id){
        .kind = EDITORIAL_ROUTE_ID_CHAT, .len = 3u, .value = {'1', '2', '3'}};
}

static void t_facts_marks_stand_and_held(ctest_t *test) {
    posting_view_facts facts = facts_marks_facts();
    posting_view_buf buf;
    posting_alert_record alert = {.active = 1u, .channel = 1u,
                                  .kind = POSTING_ALERT_PUB_ATTENTION,
                                  .reason = POSTING_ALERT_REASON_CHANGE_REFUSED};
    facts_marks_seed_stand();
    facts_marks_posts.entries[0].state = EDITORIAL_POST_DRAFT;
    facts_marks_content.posts[0].state = EDITORIAL_POST_DRAFT;
    memcpy(alert.post_id, facts_marks_post_id, EDITORIAL_ID_BYTES);
    memcpy(alert.subject, facts_marks_pub_id, EDITORIAL_ID_BYTES);
    buf = facts_marks_buf();
    CHECK(test, posting_facts_put_stand_action(&buf, &facts, &alert));
    facts_marks_check(test, &buf, 2u);
    facts_marks_posts.entries[0].state = EDITORIAL_POST_APPROVED_STATE;
    facts_marks_content.posts[0].state = EDITORIAL_POST_APPROVED_STATE;
    buf = facts_marks_buf();
    CHECK(test, posting_facts_put_held_action(&buf, &facts, &alert));
    facts_marks_check(test, &buf, 2u);
}

static void t_facts_marks_wait_pack_and_stopped(ctest_t *test) {
    posting_view_facts facts = facts_marks_facts();
    posting_when_plan plan = {0};
    posting_order_key item = {.kind = POSTING_VIEW_ROW_PUB, .slot = 0u};
    posting_view_buf buf;
    facts_marks_reset(EDITORIAL_POST_APPROVED_STATE, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_MODE_MANUAL);
    facts_marks_order.pub_waits[0] = POSTING_VIEW_GROUP_PACKS;
    buf = facts_marks_buf();
    posting_view_fill_wait_row(&facts, &item, &plan, &buf);
    facts_marks_check(test, &buf, 2u);
    facts_marks_reset(EDITORIAL_POST_APPROVED_STATE, EDITORIAL_PUB_DUE_STATE, EDITORIAL_MODE_API);
    facts_marks_pubs.channels[0].channel = 1u;
    facts_marks_pubs.channels[0].enabled = 0u;
    facts_marks_content.channels[0].has_desc = 1u;
    facts_marks_content.channels[0].enabled = 0u;
    facts_marks_content.channels[0].mode = EDITORIAL_MODE_API;
    facts_marks_content.channels[0].desc = (editorial_channel_desc){
        .channel = 1u, .mode = EDITORIAL_MODE_API, .enabled = 0u};
    facts_marks_alerts.records[0] = (posting_alert_record){
        .active = 1u, .channel = 1u, .kind = POSTING_ALERT_CHANNEL_HALTED, .http_status = 500u};
    facts_marks_alerts.records[0].subject[0] = 1u;
    facts_marks_order.pub_waits[0] = POSTING_VIEW_GROUP_STOPPED;
    buf = facts_marks_buf();
    posting_view_fill_wait_row(&facts, &item, &plan, &buf);
    facts_marks_check(test, &buf, 2u);
}

CTEST_SUITE("posting_facts_marks",
            {"settle_and_answer", t_facts_marks_settle_and_answer},
            {"quiet_nowhere_need", t_facts_marks_quiet_nowhere_need},
            {"stand_and_held", t_facts_marks_stand_and_held},
            {"wait_pack_and_stopped", t_facts_marks_wait_pack_and_stopped})

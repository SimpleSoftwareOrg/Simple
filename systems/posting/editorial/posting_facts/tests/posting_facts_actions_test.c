#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

static posts_state facts_act_posts;
static publications_book facts_act_pubs;
static drafting_state facts_act_drafting;
static posting_alerts_state facts_act_alerts;
static pub_marks_state facts_act_marks;
static posting_content_state facts_act_content;
static pub_follow_state facts_act_follow;
static rules_state facts_act_rules;
static schedule_state facts_act_schedule;
static week_batch_state facts_act_batch;
static posting_view_order facts_act_order;
static posting_approve_ask facts_act_ask;
static posting_parts facts_act_parts;
static posting_alert_record facts_act_alert;
static char facts_act_text[1024];
static uint8_t facts_act_post_id[EDITORIAL_ID_BYTES];
static uint8_t facts_act_event_id[EDITORIAL_ID_BYTES];
static uint8_t facts_act_pub_id[EDITORIAL_ID_BYTES];
static uint8_t facts_act_new_pub_id[EDITORIAL_ID_BYTES];

static posting_view_facts facts_act_facts(void) {
    return (posting_view_facts){
        .posts = &facts_act_posts, .pubs = &facts_act_pubs,
        .drafting = &facts_act_drafting, .alerts = &facts_act_alerts,
        .marks = &facts_act_marks, .content = &facts_act_content,
        .follow = &facts_act_follow, .rules = &facts_act_rules,
        .week_batch = &facts_act_batch, .schedule = &facts_act_schedule,
        .order = &facts_act_order, .now_utc = 1800000000};
}

static posting_view_buf facts_act_buf(void) {
    memset(&facts_act_parts, 0, sizeof facts_act_parts);
    memset(facts_act_text, 0, sizeof facts_act_text);
    return (posting_view_buf){.data = facts_act_text,
                              .cap = sizeof facts_act_text - 1u,
                              .parts = &facts_act_parts};
}

static void facts_act_seed_post(uint8_t post_state) {
    facts_act_posts.entries[0] = (posts_entry){
        .channel = 1u, .revision = 1u, .state = post_state,
        .event_start_utc = 1800864000, .text_bytes = 5u};
    memcpy(facts_act_posts.entries[0].post_id, facts_act_post_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_posts.entries[0].event_id, facts_act_event_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_posts.texts[0], "Hello", 5u);
    facts_act_posts.count = 1u;
    facts_act_content.posts[0] = (posting_content_post){
        .used = 1u, .channel = 1u, .revision = 1u, .state = post_state,
        .event_start_utc = 1800864000, .text_bytes = 5u};
    memcpy(facts_act_content.posts[0].post_id, facts_act_post_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_content.posts[0].event_id, facts_act_event_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_content.posts[0].text, "Hello", 5u);
    facts_act_content.channels[0] = (posting_content_channel){
        .has_desc = 1u, .has_set = 0u, .enabled = 1u, .mode = EDITORIAL_MODE_API,
        .desc = {.channel = 1u, .mode = EDITORIAL_MODE_API, .enabled = 1u}};
    facts_act_pubs.channels[0] = (publications_channel){.channel = 1u, .enabled = 1u};
}

static void facts_act_reset(uint8_t post_state) {
    memset(&facts_act_posts, 0, sizeof facts_act_posts);
    memset(&facts_act_pubs, 0, sizeof facts_act_pubs);
    memset(&facts_act_drafting, 0, sizeof facts_act_drafting);
    memset(&facts_act_alerts, 0, sizeof facts_act_alerts);
    memset(&facts_act_marks, 0, sizeof facts_act_marks);
    memset(&facts_act_content, 0, sizeof facts_act_content);
    memset(&facts_act_follow, 0, sizeof facts_act_follow);
    memset(&facts_act_rules, 0, sizeof facts_act_rules);
    memset(&facts_act_schedule, 0, sizeof facts_act_schedule);
    memset(&facts_act_batch, 0, sizeof facts_act_batch);
    memset(&facts_act_order, 0, sizeof facts_act_order);
    memset(facts_act_post_id, 0x14u, sizeof facts_act_post_id);
    memset(facts_act_event_id, 0x24u, sizeof facts_act_event_id);
    (void)publications_key(facts_act_post_id, 1u, 1u, facts_act_pub_id);
    (void)publications_key(facts_act_post_id, 2u, 1u, facts_act_new_pub_id);
    facts_act_seed_post(post_state);
}

static void facts_act_add_pub(uint32_t slot, uint32_t rev, uint8_t state, int64_t due_utc) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    (void)publications_key(facts_act_post_id, rev, 1u, pub_id);
    facts_act_pubs.records[slot] = (publications_record){
        .channel = 1u, .revision = rev, .state = state, .mode = EDITORIAL_MODE_API,
        .due_utc = due_utc, .changed_us = 1800000000LL * 1000000LL};
    memcpy(facts_act_pubs.records[slot].post_id, facts_act_post_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_pubs.records[slot].pub_id, pub_id, EDITORIAL_ID_BYTES);
    (void)posting_pub_index_insert(facts_act_pubs.index, pub_id, slot);
    if (slot >= facts_act_pubs.count) facts_act_pubs.count = slot + 1u;
    facts_act_content.pubs[slot] = (posting_content_pub){
        .used = 1u, .channel = 1u, .revision = rev, .state = state,
        .due_utc = due_utc, .mode = POSTING_BOOK_MODE_API};
    memcpy(facts_act_content.pubs[slot].post_id, facts_act_post_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_content.pubs[slot].pub_id, pub_id, EDITORIAL_ID_BYTES);
}

static void facts_act_check_name(ctest_t *test, const char *action) {
    CHECK(test, action != NULL);
    CHECK(test, posting_lines_action_verdict_cstr(action) != POSTING_ACTION_UNKNOWN);
}

static void facts_act_check_buf(ctest_t *test, posting_view_buf *buf) {
    core_str_t action;
    posting_view_buf_part_end(buf);
    CHECK(test, (buf->parts->flags & POSTING_PARTS_FLAG_UNKNOWN_ACTION) == 0u);
    action = posting_view_buf_part_of(buf, POSTING_PART_ACTION);
    CHECK(test, action.len > 0u);
    CHECK(test, posting_lines_action_verdict(action) != POSTING_ACTION_UNKNOWN);
}

static void t_facts_act_settle_and_answer_lines(ctest_t *test) {
    posting_view_facts facts = facts_act_facts();
    posting_alert_record alert = {.active = 1u, .channel = 1u, .kind = POSTING_ALERT_APPROVAL_LOST};
    posting_view_buf buf;
    facts_act_reset(EDITORIAL_POST_DRAFT);
    facts_act_add_pub(0u, 1u, EDITORIAL_PUB_UNKNOWN_STATE, 1800003600);
    memcpy(alert.post_id, facts_act_post_id, EDITORIAL_ID_BYTES);
    memcpy(alert.subject, facts_act_pub_id, EDITORIAL_ID_BYTES);
    buf = facts_act_buf();
    CHECK(test, posting_facts_put_settle_first(&buf, &facts, &alert, facts_act_pub_id));
    facts_act_check_buf(test, &buf);
    facts_act_pubs.records[0].state = EDITORIAL_PUB_WAITS_PERSON_STATE;
    facts_act_pubs.records[0].mode = EDITORIAL_MODE_MANUAL;
    facts_act_pubs.records[0].reason = EDITORIAL_WAIT_UNKNOWN;
    facts_act_alerts.records[0] = (posting_alert_record){
        .active = 1u, .channel = 1u, .kind = POSTING_ALERT_PUB_WAIT};
    memcpy(facts_act_alerts.records[0].subject, facts_act_pub_id, EDITORIAL_ID_BYTES);
    buf = facts_act_buf();
    CHECK(test, posting_facts_put_settle_first(&buf, &facts, &alert, facts_act_pub_id));
    facts_act_check_buf(test, &buf);
}

static void t_facts_act_answer_steps(ctest_t *test) {
    posting_view_facts facts = facts_act_facts();
    const post_known_books books = posting_facts_books(&facts);
    posting_alert_record alert = {.active = 1u, .channel = 1u, .kind = POSTING_ALERT_UNKNOWN_GAVE_UP};
    posting_view_buf buf;
    facts_act_reset(EDITORIAL_POST_DRAFT);
    facts_act_add_pub(0u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE, 1800003600);
    memcpy(alert.post_id, facts_act_post_id, EDITORIAL_ID_BYTES);
    memcpy(alert.subject, facts_act_pub_id, EDITORIAL_ID_BYTES);
    facts_act_pubs.records[0].mode = EDITORIAL_MODE_MANUAL;
    facts_act_pubs.records[0].reason = EDITORIAL_WAIT_UNKNOWN;
    buf = facts_act_buf();
    CHECK(test, post_known_put_answer_step(&books, &buf, &alert));
    facts_act_check_buf(test, &buf);
    facts_act_pubs.records[0].state = EDITORIAL_PUB_UNKNOWN_STATE;
    facts_act_pubs.records[0].mode = EDITORIAL_MODE_API;
    buf = facts_act_buf();
    CHECK(test, post_known_put_answer_step(&books, &buf, &alert));
    facts_act_check_buf(test, &buf);
}

static void facts_act_check_pub_wait_rows(ctest_t *test, const posting_view_facts *facts) {
    posting_order_key item = {.kind = POSTING_VIEW_ROW_PUB, .slot = 0u, .active = 1u};
    posting_when_plan none = {0};
    posting_view_buf buf;
    facts_act_add_pub(0u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE, 1800003600);
    facts_act_pubs.records[0].reason = EDITORIAL_WAIT_MANUAL;
    facts_act_order.pub_waits[0] = POSTING_VIEW_GROUP_PACKS;
    buf = facts_act_buf();
    posting_view_fill_wait_row(facts, &item, &none, &buf);
    facts_act_check_buf(test, &buf);
    facts_act_order.pub_waits[0] = POSTING_VIEW_GROUP_STOPPED;
    facts_act_posts.entries[0].state = EDITORIAL_POST_SCHEDULED_STATE;
    facts_act_alerts.records[0] = (posting_alert_record){
        .active = 1u, .channel = 1u, .kind = POSTING_ALERT_CHANNEL_HALTED, .reason = 1u};
    facts_act_pubs.records[0].state = EDITORIAL_PUB_DUE_STATE;
    facts_act_pubs.records[0].mode = EDITORIAL_MODE_API;
    facts_act_pubs.records[0].due_utc = 1799900000;
    buf = facts_act_buf();
    posting_view_fill_wait_row(facts, &item, &none, &buf);
    CHECK(test, (buf.parts->flags & POSTING_PARTS_FLAG_UNKNOWN_ACTION) == 0u);
    CHECK_EQ_U64(test, buf.parts->against_yes, 2u);
}

static void t_facts_act_wait_and_group_steps(ctest_t *test) {
    posting_view_facts facts = facts_act_facts();
    facts_act_reset(EDITORIAL_POST_STALE_STATE);
    facts_act_posts.entries[0].origin = EDITORIAL_ORIGIN_PERSON;
    facts_act_posts.entries[0].reason = EDITORIAL_STALE_EVENT_CHANGED;
    facts_act_drafting.events[0].used = 1u;
    memcpy(facts_act_drafting.events[0].event_id, facts_act_event_id, EDITORIAL_ID_BYTES);
    facts_act_check_name(test, posting_facts_wait_step(&facts, &facts_act_posts.entries[0]).action);
    facts_act_order.post_waits[0] = POSTING_VIEW_GROUP_NOWHERE;
    facts_act_posts.entries[0].state = EDITORIAL_POST_DRAFT;
    facts_act_check_name(test, posting_facts_list_step(&facts, &facts_act_posts.entries[0]).action);
    facts_act_order.post_waits[0] = POSTING_VIEW_GROUP_HELD;
    facts_act_check_name(test, posting_facts_list_step(&facts, &facts_act_posts.entries[0]).action);
    facts_act_order.post_waits[0] = POSTING_VIEW_GROUP_BEGUN;
    facts_act_check_name(test, posting_facts_list_step(&facts, &facts_act_posts.entries[0]).action);
    facts_act_check_pub_wait_rows(test, &facts);
}

static void facts_act_seed_leaving(void) {
    facts_act_posts.entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    facts_act_pubs.records[0].state = EDITORIAL_PUB_LIVE_STATE;
    facts_act_pubs.records[0].remote_id_bytes = 2u;
    memcpy(facts_act_pubs.remote_ids[0], "42", 2u);
    facts_act_content.pubs[0].state = EDITORIAL_PUB_LIVE_STATE;
    facts_act_content.pubs[0].remote_id_bytes = 2u;
    memcpy(facts_act_content.pubs[0].remote_id, "42", 2u);
    facts_act_alerts.switched_on = 1u;
    facts_act_follow.action_count = 1u;
    facts_act_follow.actions[0] = (pub_follow_action){.channel = 1u, .operation = EDITORIAL_FOLLOW_OP_DELETE,
                                                      .status = PUB_FOLLOW_STATUS_PENDING};
    memcpy(facts_act_follow.actions[0].pub_id, facts_act_pub_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_alert.post_id, facts_act_post_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_alert.subject, facts_act_pub_id, EDITORIAL_ID_BYTES);
}

static void facts_act_check_leaving(ctest_t *test, const posting_view_facts *facts) {
    CHECK(test, posting_lines_action_verdict_cstr(
                    posting_facts_deletion_step(facts, &facts_act_alert).action) != POSTING_ACTION_UNKNOWN);
    facts_act_posts.entries[0].state = EDITORIAL_POST_APPROVED_STATE;
    facts_act_posts.entries[0].revision = 2u;
    facts_act_content.posts[0].revision = 2u;
    CHECK(test, posting_lines_action_verdict_cstr(
                    posting_facts_kept_step(facts, &facts_act_posts.entries[0]).action) != POSTING_ACTION_UNKNOWN);
    facts_act_posts.entries[0].revision = 1u;
    facts_act_content.posts[0].revision = 1u;
    facts_act_posts.entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    facts_act_follow.actions[0].status = PUB_FOLLOW_STATUS_FAILED;
    facts_act_follow.actions[0].reason = EDITORIAL_FOLLOW_ALERT_REMOVED;
    CHECK(test, posting_lines_action_verdict_cstr(
                    posting_facts_gone_step(facts, &facts_act_alert).action) != POSTING_ACTION_UNKNOWN);
}

static void t_facts_act_kept_held_quiet_hand(ctest_t *test) {
    posting_view_facts facts = facts_act_facts();
    facts_act_reset(EDITORIAL_POST_DRAFT);
    facts_act_alert = (posting_alert_record){.active = 1u, .channel = 1u,
                                             .kind = POSTING_ALERT_PUB_ATTENTION};
    facts_act_check_name(test, posting_answer_lines_quiet_step().action);
    facts_act_check_name(test, posting_answer_lines_quiet_all_step().action);
    facts_act_check_name(test, posting_facts_missing_beside(&facts, &facts_act_posts.entries[0]).step.action);
    facts_act_posts.entries[0].revision = 2u;
    facts_act_content.posts[0].revision = 2u;
    facts_act_add_pub(0u, 1u, EDITORIAL_PUB_IN_FLIGHT_STATE, 1800003600);
    facts_act_content.pubs[0].sent.has_left = 1u;
    facts_act_check_name(test, posting_facts_kept_step(&facts, &facts_act_posts.entries[0]).action);
    facts_act_posts.entries[0].revision = 1u;
    facts_act_content.posts[0].revision = 1u;
    facts_act_content.pubs[0].sent.has_left = 0u;
    facts_act_seed_leaving();
    facts_act_check_leaving(test, &facts);
}

static void facts_act_seed_live_double(void) {
    facts_act_reset(EDITORIAL_POST_APPROVED_STATE);
    facts_act_alert = (posting_alert_record){.active = 1u, .channel = 1u,
                                             .kind = POSTING_ALERT_PUB_ATTENTION};
    facts_act_add_pub(0u, 1u, EDITORIAL_PUB_LIVE_STATE, 1800003600);
    facts_act_add_pub(1u, 2u, EDITORIAL_PUB_LIVE_STATE, 1800003700);
    facts_act_add_pub(2u, 3u, EDITORIAL_PUB_WAITS_PERSON_STATE, 0);
    facts_act_pubs.records[2].reason = EDITORIAL_WAIT_UNKNOWN;
    memcpy(facts_act_alert.post_id, facts_act_post_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_alert.subject, facts_act_pub_id, EDITORIAL_ID_BYTES);
    facts_act_pubs.records[0].remote_id_bytes = 2u;
    facts_act_follow.action_count = 1u;
    facts_act_follow.actions[0] = (pub_follow_action){.channel = 1u, .status = PUB_FOLLOW_STATUS_MANUAL,
                                                      .reason = EDITORIAL_FOLLOW_ALERT_CHANGED};
    memcpy(facts_act_follow.actions[0].pub_id, facts_act_pub_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_pubs.remote_ids[0], "42", 2u);
    facts_act_pubs.records[1].remote_id_bytes = 2u;
    memcpy(facts_act_pubs.remote_ids[1], "43", 2u);
}

static void t_facts_act_hand_and_missed_and_double(ctest_t *test) {
    posting_view_facts facts = facts_act_facts();
    posting_view_buf buf;
    facts_act_reset(EDITORIAL_POST_APPROVED_STATE);
    facts_act_content.channels[0].mode = EDITORIAL_MODE_MANUAL;
    facts_act_content.channels[0].desc.mode = EDITORIAL_MODE_MANUAL;
    facts_act_add_pub(0u, 1u, EDITORIAL_PUB_FAILED_STATE, 1800003600);
    facts_act_pubs.records[0].actor = EDITORIAL_PUB_ACTOR_SYSTEM;
    facts_act_pubs.records[0].outcome = 0u;
    facts_act_check_name(test, posting_facts_hand_step(&facts, &facts_act_posts.entries[0]).action);
    facts_act_reset(EDITORIAL_POST_SCHEDULED_STATE);
    facts_act_check_name(test, posting_facts_missed_step(&facts, &facts_act_posts.entries[0]).action);
    facts_act_posts.entries[0].revision = 2u;
    facts_act_content.posts[0].revision = 2u;
    facts_act_add_pub(0u, 1u, EDITORIAL_PUB_UNKNOWN_STATE, 1800003600);
    facts_act_check_name(test, posting_facts_missed_step(&facts, &facts_act_posts.entries[0]).action);
    facts_act_seed_live_double();
    buf = facts_act_buf();
    posting_view_put_alert_action(&buf, &facts, &facts_act_alert);
    CHECK(test, (buf.parts->flags & POSTING_PARTS_FLAG_UNKNOWN_ACTION) == 0u);
    facts_act_alert.kind = POSTING_ALERT_APPROVAL_LOST;
    buf = facts_act_buf();
    posting_view_put_alert_action(&buf, &facts, &facts_act_alert);
    facts_act_check_buf(test, &buf);
}

static void facts_act_seed_begun_event(void) {
    facts_act_posts.entries[0].event_start_utc = 1799990000;
    facts_act_content.posts[0].event_start_utc = 1799990000;
    facts_act_content.events[0] = (posting_content_event){
        .used = 1u, .has_core = 1u, .status = POSTING_CONTENT_STATUS_PUBLISHED,
        .start_utc = 1799990000, .end_utc = 1799993600};
    memcpy(facts_act_content.events[0].event_id, facts_act_event_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_alert.post_id, facts_act_post_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_alert.subject, facts_act_pub_id, EDITORIAL_ID_BYTES);
}

static void t_facts_act_nowhere_begun_no_action(ctest_t *test) {
    posting_view_facts facts = facts_act_facts();
    posting_view_buf buf;
    facts_act_reset(EDITORIAL_POST_DRAFT);
    facts_act_alert = (posting_alert_record){.active = 1u, .channel = 1u, .kind = POSTING_ALERT_POST_GONE};
    facts_act_content.places.routes[0] = (posting_route_row){
        .used = 1u, .enabled = 1u, .channel = 1u, .route_id = 1u, .kind_mask = 15u};
    buf = facts_act_buf();
    posting_facts_put_nowhere_row(&buf, &facts, &facts_act_posts.entries[0]);
    CHECK(test, (buf.parts->flags & POSTING_PARTS_FLAG_UNKNOWN_ACTION) == 0u);
    CHECK(test, buf.parts->against_yes != 0u);
    facts_act_seed_begun_event();
    buf = facts_act_buf();
    posting_view_put_alert_action(&buf, &facts, &facts_act_alert);
    facts_act_check_buf(test, &buf);
    facts_act_alert.kind = POSTING_ALERT_DRAFT_WAIT;
    buf = facts_act_buf();
    posting_view_put_alert_action(&buf, &facts, &facts_act_alert);
    facts_act_check_buf(test, &buf);
    facts_act_posts.entries[0].state = EDITORIAL_POST_APPROVED_STATE;
    facts_act_content.posts[0].state = EDITORIAL_POST_APPROVED_STATE;
    facts_act_content.posts[0].approval_form = 1u;
    facts_act_content.posts[0].older_live = POSTING_CONTENT_LIVE_LEAVING;
    facts_act_content.events[0].start_utc = 1800864000;
    facts_act_content.events[0].end_utc = 1800867600;
    CHECK(test, posting_lines_action_verdict_cstr(
                    posting_answer_lines_step_on_its_way(&facts_act_content,
                                                         &facts_act_posts.entries[0]).action) != POSTING_ACTION_UNKNOWN);
}

static void t_facts_act_null_books_safe(ctest_t *test) {
    static const posting_view_labels show_labels = {"needs: ", "\ndo: ", "\n", true};
    posting_view_facts facts = {.posts = &facts_act_posts, .content = &facts_act_content,
                                .rules = &facts_act_rules, .now_utc = 1800000000};
    posting_view_buf buf = facts_act_buf();
    facts_act_reset(EDITORIAL_POST_DRAFT);
    posting_view_put_need(&buf, &facts, &facts_act_posts.entries[0], &show_labels);
    CHECK_EQ_U64(test, buf.used, 0u);
    CHECK(test, !buf.overflow);
}

static void t_facts_act_double_left_and_missed_mark(ctest_t *test) {
    posting_alert_record alert = {.active = 1u, .channel = 1u, .kind = POSTING_ALERT_POST_MISSED};
    live_words_case item = {0};
    posting_view_buf buf = facts_act_buf();
    facts_act_reset(EDITORIAL_POST_DRAFT);
    memcpy(alert.post_id, facts_act_post_id, EDITORIAL_ID_BYTES);
    posting_answer_lines_put_double_left(&buf, &item, facts_act_pub_id);
    facts_act_check_buf(test, &buf);
    buf = facts_act_buf();
    CHECK(test, posting_answer_lines_mark_missed(&buf, &alert));
    facts_act_check_buf(test, &buf);
}

static void t_facts_act_nowhere_change_mark(ctest_t *test) {
    posting_view_facts facts = facts_act_facts();
    posting_view_buf buf = facts_act_buf();
    facts_act_reset(EDITORIAL_POST_APPROVED_STATE);
    facts_act_alert = (posting_alert_record){.active = 1u, .channel = 1u,
                                             .kind = POSTING_ALERT_PUB_ATTENTION};
    facts_act_posts.entries[0].revision = 2u;
    facts_act_content.posts[0].revision = 2u;
    facts_act_content.posts[0].older_live = POSTING_CONTENT_LIVE_KEPT;
    facts_act_content.channels[0].desc.flags = EDITORIAL_CHAN_CAN_EDIT;
    facts_act_add_pub(0u, 1u, EDITORIAL_PUB_LIVE_STATE, 1800003600);
    facts_act_add_pub(1u, 2u, EDITORIAL_PUB_FAILED_STATE, 0);
    facts_act_content.pubs[0].sent.known = POSTING_BOOK_SENT_PLACE;
    facts_act_content.pubs[0].sent.place.count = 1u;
    facts_act_content.pubs[0].sent.place.items[0].kind = 1u;
    facts_act_content.pubs[0].sent.place.items[0].len = 3u;
    memcpy(facts_act_content.pubs[0].sent.place.items[0].value, "old", 3u);
    facts_act_pubs.records[0].remote_id_bytes = 2u;
    memcpy(facts_act_pubs.remote_ids[0], "42", 2u);
    memcpy(facts_act_alert.post_id, facts_act_post_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_alert.subject, facts_act_pub_id, EDITORIAL_ID_BYTES);
    CHECK(test, posting_facts_put_nowhere_change(&buf, &facts, &facts_act_alert));
    CHECK(test, (buf.parts->flags & POSTING_PARTS_FLAG_UNKNOWN_ACTION) == 0u);
}

static void facts_act_seed_week_pair(const char *neighbour_text, uint16_t text_len) {
    static const uint8_t other_id[EDITORIAL_ID_BYTES] = {0x15u};
    const int64_t start_utc = 1800864000;
    facts_act_reset(EDITORIAL_POST_APPROVED_STATE);
    facts_act_posts.count = 2u;
    facts_act_posts.entries[0].event_start_utc = start_utc;
    facts_act_posts.entries[1] = (posts_entry){.channel = 1u, .revision = 1u, .state = EDITORIAL_POST_DRAFT,
        .event_start_utc = start_utc, .text_bytes = text_len};
    memcpy(facts_act_posts.entries[1].post_id, other_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_posts.entries[1].event_id, facts_act_event_id, EDITORIAL_ID_BYTES);
    if (text_len > 0u) memcpy(facts_act_posts.texts[1], neighbour_text, text_len);
    facts_act_content.posts[0].event_start_utc = start_utc;
    facts_act_content.posts[1] = (posting_content_post){.used = 1u, .channel = 1u, .revision = 1u,
        .state = EDITORIAL_POST_DRAFT, .event_start_utc = start_utc, .text_bytes = text_len};
    memcpy(facts_act_content.posts[1].post_id, other_id, EDITORIAL_ID_BYTES);
    memcpy(facts_act_content.posts[1].event_id, facts_act_event_id, EDITORIAL_ID_BYTES);
    if (text_len > 0u) memcpy(facts_act_content.posts[1].text, neighbour_text, text_len);
    rules_state_init(&facts_act_rules);
    facts_act_rules.zone_set = 1u;
    facts_act_rules.channels[0] = (rules_cadence_set){.channel = 1u, .max_per_day = 2u};
    facts_act_rules.week_batch[0] = 1u;
    posting_approve_reset(&facts_act_ask);
}

static void t_facts_act_neighbour_forbidden_word_and_empty_text(ctest_t *test) {
    static const char forbidden[] = "ban";
    posting_view_facts facts = facts_act_facts();
    posting_facts_missing missing;
    facts.approve_ask = &facts_act_ask;
    facts_act_seed_week_pair("bad ban text", 12u);
    facts_act_rules.terms[0] = (rules_term_entry){.used = 1u, .length = 3u};
    memcpy(facts_act_rules.terms[0].bytes, forbidden, 3u);
    CHECK_EQ_U64(test, posting_facts_may_approve(&facts, &facts_act_posts.entries[1]), POSTING_APPROVE_REFUSES);
    missing = posting_facts_missing_beside(&facts, &facts_act_posts.entries[0]);
    CHECK_EQ_STR(test, missing.step.action, "edit");
    facts_act_seed_week_pair("", 0u);
    CHECK_EQ_U64(test, posting_facts_may_approve(&facts, &facts_act_posts.entries[1]), POSTING_APPROVE_REFUSES);
    missing = posting_facts_missing_beside(&facts, &facts_act_posts.entries[0]);
    CHECK_EQ_STR(test, missing.step.action, "edit");
}

CTEST_SUITE("posting_facts_actions",
            {"settle_and_answer_lines", t_facts_act_settle_and_answer_lines},
            {"answer_steps", t_facts_act_answer_steps},
            {"wait_and_group_steps", t_facts_act_wait_and_group_steps},
            {"kept_held_quiet_hand", t_facts_act_kept_held_quiet_hand},
            {"hand_and_missed_and_double", t_facts_act_hand_and_missed_and_double},
            {"nowhere_begun_no_action", t_facts_act_nowhere_begun_no_action},
            {"null_books_safe", t_facts_act_null_books_safe},
            {"double_left_and_missed_mark", t_facts_act_double_left_and_missed_mark},
            {"nowhere_change_mark", t_facts_act_nowhere_change_mark},
            {"neighbour_forbidden_word_and_empty_text", t_facts_act_neighbour_forbidden_word_and_empty_text})

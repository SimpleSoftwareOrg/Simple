#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/post_moves/post_moves.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_words/posting_words.h"
#include "systems/posting/editorial/sent_place/sent_place.h"
#include "systems/posting/editorial/stand_words/stand_words.h"
#include "systems/posting/editorial/stopped_words/stopped_words.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static bool table_seen[32];
static posting_content_state table_content;
static posting_content_approval table_found;
static uint8_t table_post_id[EDITORIAL_ID_BYTES];
static uint8_t table_event_id[EDITORIAL_ID_BYTES];
static uint8_t table_pub_id[EDITORIAL_ID_BYTES];
static char table_room[512];

static void table_note(ctest_t *test, const char *action) {
    posting_action_verdict verdict = posting_lines_action_verdict_cstr(action);
    size_t count = posting_lines_action_count();
    CHECK(test, verdict != POSTING_ACTION_UNKNOWN);
    if (action == NULL) {
        return;
    }
    for (size_t idx = 0u; idx < count; idx++) {
        if (strcmp(posting_lines_action_at(idx), action) == 0) {
            table_seen[idx] = true;
            return;
        }
    }
}

static void table_walk_alerts_and_pubs(ctest_t *test) {
    for (uint8_t kind = 0u; kind <= POSTING_ALERT_MAX + 1u; kind++) {
        for (uint8_t reason = 0u; reason <= POSTING_ALERT_REASON_ATTENTION_MAX + 1u; reason++) {
            table_note(test, posting_alerts_action(kind, reason, false).name);
            table_note(test, posting_alerts_action(kind, reason, true).name);
        }
    }
    for (uint8_t state = 0u; state <= EDITORIAL_PUB_WAITS_PERSON_STATE + 1u; state++) {
        for (uint8_t reason = 0u; reason <= EDITORIAL_WAIT_DESK_CONTENT + 1u; reason++) {
            table_note(test, posting_view_pub_action_name(state, reason));
        }
    }
}

static void table_walk_need_held_stand(ctest_t *test) {
    size_t count = 0u;
    const stand_words_step *rows = stand_words_rows(&count);
    for (uint8_t need = 0u; need <= NEED_WORDS_MAX + 1u; need++) {
        table_note(test, need_words_action(need));
    }
    for (uint8_t row = 0u; row < HELD_WORDS_ROWS; row++) {
        const char *action = held_words_step_of((held_words_row)row).action;
        if (action != NULL) table_note(test, action);
    }
    for (size_t idx = 0u; idx < count; idx++) {
        table_note(test, rows[idx].action);
    }
}

static void table_walk_live_cases(ctest_t *test) {
    static const uint8_t reasons[5] = {
        POSTING_ALERT_REASON_EVENT, POSTING_ALERT_REASON_CHANGE_REFUSED,
        POSTING_ALERT_REASON_PLACE_MOVED, POSTING_ALERT_REASON_DELETE_REFUSED, 1u};
    static const uint8_t states[3] = {
        EDITORIAL_POST_DRAFT, EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_STALE_STATE};
    for (size_t ridx = 0u; ridx < 5u; ridx++) {
        for (uint32_t bits = 0u; bits < 64u; bits++) {
            live_words_case item = {
                .number = core_str_from_cstr("42"), .reason = reasons[ridx],
                .post_state = states[(bits & 3u) > 2u ? 2u : (bits & 3u)],
                .can_edit = (uint8_t)((bits >> 2) & 1u),
                .can_delete = (uint8_t)((bits >> 3) & 1u),
                .is_typed = (uint8_t)((bits >> 4) & 1u),
                .is_begun = (uint8_t)((bits >> 5) & 1u)};
            table_note(test, live_words_action(&item));
            table_note(test, live_words_mark(&item));
            table_note(test, live_words_left_action(&item));
            table_note(test, live_words_left_mark(&item));
        }
    }
}

static void table_seed_lost(uint8_t post_state, bool online, uint16_t flags, uint8_t status) {
    memset(&table_content, 0, sizeof table_content);
    memset(table_post_id, 0x11, EDITORIAL_ID_BYTES);
    memset(table_event_id, 0x22, EDITORIAL_ID_BYTES);
    memset(table_pub_id, 0x33, EDITORIAL_ID_BYTES);
    table_content.posts[0] = (posting_content_post){
        .used = 1u, .channel = 1u, .revision = 2u, .state = post_state,
        .event_start_utc = 1800864000, .text_bytes = 4u, .lang = {'e', 'n'}};
    memcpy(table_content.posts[0].post_id, table_post_id, EDITORIAL_ID_BYTES);
    memcpy(table_content.posts[0].event_id, table_event_id, EDITORIAL_ID_BYTES);
    table_content.events[0] = (posting_content_event){
        .used = 1u, .has_core = 1u, .status = status, .start_utc = 1800864000};
    memcpy(table_content.events[0].event_id, table_event_id, EDITORIAL_ID_BYTES);
    table_content.channels[0].has_desc = 1u;
    table_content.channels[0].enabled = 1u;
    table_content.channels[0].mode = EDITORIAL_MODE_API;
    table_content.channels[0].desc = (editorial_channel_desc){
        .channel = 1u, .mode = EDITORIAL_MODE_API, .flags = flags, .enabled = 1u};
    table_content.places.routes[0] = (posting_route_row){
        .route_id = 1u, .channel = 1u, .kind_mask = 15u, .enabled = 1u, .lang = {'e', 'n'}, .used = 1u};
    if (!online) return;
    table_content.pubs[0] = (posting_content_pub){
        .used = 1u, .revision = 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
        .mode = POSTING_BOOK_MODE_API, .remote_id_bytes = 2u};
    memcpy(table_content.pubs[0].post_id, table_post_id, EDITORIAL_ID_BYTES);
    memcpy(table_content.pubs[0].pub_id, table_pub_id, EDITORIAL_ID_BYTES);
}

static void table_note_stopped(ctest_t *test, const stopped_words_case *stopped) {
    posting_parts parts = {0};
    posting_view_buf buf = {.data = table_room, .cap = sizeof table_room - 1u, .parts = &parts};
    core_str_t action;
    char copy[32];
    size_t len;
    stopped_words_put_step(&buf, stopped);
    action = posting_view_buf_part_of(&buf, POSTING_PART_ACTION);
    CHECK(test, action.ptr != NULL);
    if (action.ptr == NULL) {
        return;
    }
    len = action.len < sizeof copy - 1u ? action.len : sizeof copy - 1u;
    memcpy(copy, action.ptr, len);
    copy[len] = '\0';
    table_note(test, copy);
}

static void table_walk_older_pack(ctest_t *test) {
    static posting_parts parts;
    static posting_alert_record record;
    posting_view_buf buf = {.data = table_room, .cap = sizeof table_room - 1u, .parts = &parts};
    const post_known_books books = {.content = &table_content};
    table_seed_lost(EDITORIAL_POST_APPROVED_STATE, true, 0u, POSTING_CONTENT_STATUS_PUBLISHED);
    table_content.pubs[0].state = POSTING_BOOK_PUB_DUE;
    table_content.pubs[0].mode = EDITORIAL_MODE_MANUAL;
    table_content.pubs[0].due_utc = 1800800000;
    record.kind = POSTING_ALERT_MANUAL_PACK;
    memcpy(record.subject, table_pub_id, EDITORIAL_ID_BYTES);
    CHECK(test, post_known_put_left_pack(&books, &buf, &record, 1800000000));
    const core_str_t action = posting_view_buf_part_of(&buf, POSTING_PART_ACTION);
    CHECK(test, core_str_eq(action, core_str_from_cstr("manual_skip")));
    table_note(test, "manual_skip");
}

static void table_walk_stopped(ctest_t *test) {
    stopped_words_case stopped = {.post_id = table_post_id, .limit_s = 3600u, .channel = 1u};
    uint8_t whys[4] = {CHANGE_HELD_PAUSED, CHANGE_HELD_DISABLED, CHANGE_HELD_STOPPED, CHANGE_HELD_QUEUED};
    for (size_t idx = 0u; idx < 4u; idx++) {
        stopped.why = (change_held_why)whys[idx];
        table_note_stopped(test, &stopped);
    }
    stopped.is_late = true;
    table_note_stopped(test, &stopped);
}

static void table_walk_lost_failed_stopped(ctest_t *test) {
    table_seed_lost(EDITORIAL_POST_STALE_STATE, false, EDITORIAL_CHAN_CAN_EDIT, POSTING_CONTENT_STATUS_PUBLISHED);
    table_note(test, lost_words_next(&table_content, table_post_id, EDITORIAL_POST_STALE_STATE).action);
    table_note(test, lost_words_next(&table_content, table_post_id, EDITORIAL_POST_DRAFT).action);
    table_note(test, lost_words_next(&table_content, table_post_id, EDITORIAL_POST_APPROVED_STATE).action);
    table_seed_lost(EDITORIAL_POST_STALE_STATE, true, 0u, POSTING_CONTENT_STATUS_CANCELLED);
    table_note(test, lost_words_next(&table_content, table_post_id, EDITORIAL_POST_STALE_STATE).action);
    table_note(test, lost_words_next(&table_content, table_post_id, EDITORIAL_POST_DRAFT).action);
    table_note(test, failed_words_next(&table_content, table_post_id, EDITORIAL_POST_SCHEDULED_STATE).action);
    table_seed_lost(EDITORIAL_POST_STALE_STATE, false, EDITORIAL_CHAN_CAN_EDIT, 0u);
    table_note(test, lost_words_next(&table_content, table_post_id, EDITORIAL_POST_STALE_STATE).action);
    table_seed_lost(EDITORIAL_POST_STALE_STATE, false, EDITORIAL_CHAN_CAN_EDIT, POSTING_CONTENT_STATUS_PUBLISHED);
    table_content.posts[0].lost_why = POSTING_APPROVAL_SETUP_CHANGED;
    table_content.places.routes[0].enabled = 0u;
    table_note(test, lost_words_next(&table_content, table_post_id, EDITORIAL_POST_STALE_STATE).action);
    table_seed_lost(EDITORIAL_POST_STALE_STATE, false, EDITORIAL_CHAN_CAN_EDIT, POSTING_CONTENT_STATUS_PUBLISHED);
    table_content.posts[0].lost_why = POSTING_APPROVAL_SETUP_CHANGED;
    memcpy(table_content.posts[0].text, "Text", 4u);
    CHECK(test, posting_content_approval_of(&table_content, table_post_id, &table_found));
    table_content.posts[0].setup.route = table_found.route;
    table_content.posts[0].setup.route.place[0] ^= 1u;
    table_note(test, lost_words_next(&table_content, table_post_id, EDITORIAL_POST_STALE_STATE).action);
    table_walk_stopped(test);
}

static void t_action_table_is_whole(ctest_t *test) {
    size_t count = posting_lines_action_count();
    memset(table_seen, 0, sizeof table_seen);
    table_walk_alerts_and_pubs(test);
    table_walk_need_held_stand(test);
    table_walk_live_cases(test);
    table_walk_older_pack(test);
    table_walk_lost_failed_stopped(test);
    for (size_t idx = 0u; idx < count; idx++) {
        CHECK(test, table_seen[idx]);
    }
}

static void t_live_words_mark_draft_and_typed(ctest_t *test) {
    live_words_case item = {
        .number = core_str_from_cstr("42"), .reason = POSTING_ALERT_REASON_CHANGE_REFUSED,
        .post_state = EDITORIAL_POST_DRAFT, .can_edit = 1u, .can_delete = 1u,
        .approve_verdict = LIVE_WORDS_APPROVE_TAKES};
    CHECK_EQ_STR(test, live_words_action(&item), "show");
    CHECK_EQ_STR(test, live_words_mark(&item), "approve");
    CHECK_EQ_STR(test, live_words_left_action(&item), "show");
    CHECK_EQ_STR(test, live_words_left_mark(&item), "approve");
    item.approve_verdict = LIVE_WORDS_APPROVE_NOT_ASKED;
    CHECK_EQ_STR(test, live_words_mark(&item), "show");
    CHECK_EQ_STR(test, live_words_left_mark(&item), "show");
    item.approve_verdict = LIVE_WORDS_APPROVE_REFUSES;
    CHECK_EQ_STR(test, live_words_mark(&item), "show");
    CHECK_EQ_STR(test, live_words_left_mark(&item), "show");
    item.approve_verdict = LIVE_WORDS_APPROVE_TAKES;
    item.is_typed = 1u;
    CHECK_EQ_STR(test, live_words_mark(&item), "withdraw");
    CHECK_EQ_STR(test, live_words_left_mark(&item), "show");
    item.reason = POSTING_ALERT_REASON_EVENT;
    CHECK_EQ_STR(test, live_words_mark(&item), "show");
    CHECK_EQ_STR(test, live_words_left_mark(&item), "show");
    item.reason = POSTING_ALERT_REASON_CHANGE_REFUSED;
    item.is_typed = 0u;
    item.post_state = EDITORIAL_POST_STALE_STATE;
    CHECK_EQ_STR(test, live_words_mark(&item), "show");
    CHECK_EQ_STR(test, live_words_left_mark(&item), "show");
}

CTEST_SUITE("posting_view_table",
            {"action_table_is_whole", t_action_table_is_whole},
            {"live_words_mark_draft_and_typed", t_live_words_mark_draft_and_typed})

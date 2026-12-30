#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_list.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

enum {
    GROUPS_CHANNEL = 1,
    GROUPS_START_UTC = 5000,
    GROUPS_MOVED_UTC = 7000
};

static const uint8_t GROUPS_POST[EDITORIAL_ID_BYTES] = {0x11, 2};
static const uint8_t GROUPS_EVENT[EDITORIAL_ID_BYTES] = {0x12, 2};
static const uint8_t GROUPS_PUB[EDITORIAL_ID_BYTES] = {0x31, 3};

static posting_content_state groups_content;
static posts_state groups_posts;
static publications_book groups_pubs;
static pub_follow_state groups_follow;
static posting_alerts_state groups_alerts;

static post_known_books groups_books(void) {
    memset(&groups_content, 0, sizeof groups_content);
    memset(&groups_posts, 0, sizeof groups_posts);
    memset(&groups_pubs, 0, sizeof groups_pubs);
    memset(&groups_follow, 0, sizeof groups_follow);
    memset(&groups_alerts, 0, sizeof groups_alerts);
    return (post_known_books){.content = &groups_content, .posts = &groups_posts, .pubs = &groups_pubs,
                              .follow = &groups_follow, .alerts = &groups_alerts};
}

static const posts_entry *groups_put_post(uint8_t state) {
    posts_entry *entry = &groups_posts.entries[0];
    memcpy(entry->post_id, GROUPS_POST, EDITORIAL_ID_BYTES);
    memcpy(entry->event_id, GROUPS_EVENT, EDITORIAL_ID_BYTES);
    entry->event_start_utc = GROUPS_START_UTC;
    entry->created_us = 11;
    entry->updated_us = 22;
    entry->revision = 2u;
    entry->state = state;
    entry->channel = GROUPS_CHANNEL;
    groups_posts.count = 1u;
    return entry;
}

static posting_alert_record *groups_put_alert(uint8_t kind) {
    posting_alert_record *record = &groups_alerts.records[0];
    memcpy(record->post_id, GROUPS_POST, EDITORIAL_ID_BYTES);
    memcpy(record->subject, GROUPS_PUB, EDITORIAL_ID_BYTES);
    record->active = 1u;
    record->kind = kind;
    record->channel = GROUPS_CHANNEL;
    return record;
}

static void t_leaving_disabled_channel_holds_a_deletion(ctest_t *test) {
    const post_known_books books = groups_books();
    publications_record live = {.state = EDITORIAL_PUB_LIVE_STATE, .channel = GROUPS_CHANNEL};
    pub_follow_action *action = &groups_follow.actions[0];
    memcpy(live.pub_id, GROUPS_PUB, EDITORIAL_ID_BYTES);
    memcpy(action->pub_id, GROUPS_PUB, EDITORIAL_ID_BYTES);
    action->channel = GROUPS_CHANNEL;
    action->operation = EDITORIAL_FOLLOW_OP_DELETE;
    action->status = PUB_FOLLOW_STATUS_PENDING;
    groups_follow.action_count = 1u;
    groups_alerts.switched_on = UINT16_MAX;
    CHECK(test, post_known_held_deletion(&books, &live, 100) == CHANGE_HELD_NOT);
    CHECK(test, post_known_held_group(&books, &live, 100) == POSTING_VIEW_GROUP_NONE);
    groups_pubs.channels[GROUPS_CHANNEL - 1].channel = GROUPS_CHANNEL;
    CHECK(test, post_known_held_deletion(&books, &live, 100) == CHANGE_HELD_DISABLED);
    CHECK(test, post_known_held_group(&books, &live, 100) == POSTING_VIEW_GROUP_DISABLED);
    CHECK(test, post_known_held_deletion(&books, NULL, 100) == CHANGE_HELD_NOT);
}

static void t_rows_take_the_start_of_the_calendar(ctest_t *test) {
    const post_known_books books = groups_books();
    const posts_entry *entry = groups_put_post(EDITORIAL_POST_DRAFT);
    CHECK_EQ_I64(test, post_known_event_start(&books, entry), GROUPS_START_UTC);
    CHECK_EQ_I64(test, post_known_wait_stamp(entry), 11);
    CHECK(test, post_known_is_ahead(&books, entry, GROUPS_START_UTC - 1));
    CHECK(test, !post_known_is_ahead(&books, entry, GROUPS_MOVED_UTC - 1));
    groups_content.events[0].used = 1u;
    groups_content.events[0].has_core = 1u;
    groups_content.events[0].start_utc = GROUPS_MOVED_UTC;
    memcpy(groups_content.events[0].event_id, GROUPS_EVENT, EDITORIAL_ID_BYTES);
    CHECK_EQ_I64(test, post_known_event_start(&books, entry), GROUPS_MOVED_UTC);
    CHECK(test, post_known_is_ahead(&books, entry, GROUPS_MOVED_UTC - 1));
    CHECK(test, post_known_phase_of(&books, NULL, GROUPS_MOVED_UTC + 1) == POSTING_PHASE_AHEAD);
}

static void t_unsent_reads_the_alerts_of_the_post(ctest_t *test) {
    const post_known_books books = groups_books();
    const posts_entry *entry = groups_put_post(EDITORIAL_POST_APPROVED_STATE);
    posting_alert_record *record;
    CHECK(test, post_known_refused_of(&books, entry) == NULL);
    CHECK(test, post_known_after_live_of(&books, entry, NULL) == NEED_WORDS_MESSAGE_FINE);
    record = groups_put_alert(POSTING_ALERT_PUB_ATTENTION);
    record->reason = POSTING_ALERT_REASON_CHANGE_REFUSED;
    CHECK(test, post_known_refused_of(&books, entry) == record);
    record->kind = POSTING_ALERT_POST_GONE;
    CHECK(test, post_known_after_live_of(&books, entry, NULL) == NEED_WORDS_MESSAGE_GONE);
    CHECK(test, !post_known_failed_too_long(&books, NULL));
}

static void t_message_new_text_and_past(ctest_t *test) {
    const post_known_books books = groups_books();
    const posts_entry *entry = groups_put_post(EDITORIAL_POST_APPROVED_STATE);
    const publications_record older = {.revision = 1u};
    CHECK(test, post_known_is_new_text(entry, &older));
    CHECK(test, !post_known_is_new_text(entry, NULL));
    CHECK(test, !post_known_is_past(&books, GROUPS_POST, GROUPS_START_UTC - 1));
    CHECK(test, post_known_is_past(&books, GROUPS_POST, GROUPS_START_UTC + 1000000));
    groups_posts.entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    CHECK(test, post_known_is_past(&books, GROUPS_POST, GROUPS_START_UTC - 1));
    CHECK(test, !post_known_is_new_text(entry, &older));
}

static void t_alert_row_case_of_a_live_post(ctest_t *test) {
    const post_known_books books = groups_books();
    const posting_alert_record *record;
    const posting_alert_record nobody = {.kind = POSTING_ALERT_PUB_ATTENTION};
    live_words_case item;
    (void)groups_put_post(EDITORIAL_POST_APPROVED_STATE);
    record = groups_put_alert(POSTING_ALERT_PUB_ATTENTION);
    CHECK(test, !post_known_has_live_words(&books, &nobody));
    item = post_known_live_case(&books, record, GROUPS_START_UTC - 1);
    CHECK(test, item.post_state == EDITORIAL_POST_APPROVED_STATE);
    CHECK(test, item.is_begun == 0u && item.is_typed == 0u);
    item = post_known_live_case(&books, record, GROUPS_START_UTC + 1);
    CHECK(test, item.is_begun == 1u);
}

CTEST_SUITE("post_known_groups",
            {"leaving_disabled_channel_holds_a_deletion", t_leaving_disabled_channel_holds_a_deletion},
            {"rows_take_the_start_of_the_calendar", t_rows_take_the_start_of_the_calendar},
            {"unsent_reads_the_alerts_of_the_post", t_unsent_reads_the_alerts_of_the_post},
            {"message_new_text_and_past", t_message_new_text_and_past},
            {"alert_row_case_of_a_live_post", t_alert_row_case_of_a_live_post})

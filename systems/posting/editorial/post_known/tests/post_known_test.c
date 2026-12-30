#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_list.h"
#include "systems/posting/editorial/stand_words/stand_words.h"

enum {
    KNOWN_TEST_CHANNEL = 1,
    KNOWN_TEST_OTHER_CHANNEL = 2,
    KNOWN_TEST_START_UTC = 5000,
    KNOWN_TEST_DUE_UTC = 4000
};

static const uint8_t KNOWN_TEST_POST[EDITORIAL_ID_BYTES] = {0x11, 1};
static const uint8_t KNOWN_TEST_EVENT[EDITORIAL_ID_BYTES] = {0x12, 1};
static const uint8_t KNOWN_TEST_PUB_OLD[EDITORIAL_ID_BYTES] = {0x31, 1};
static const uint8_t KNOWN_TEST_PUB_NEW[EDITORIAL_ID_BYTES] = {0x31, 2};
static const uint8_t KNOWN_TEST_UNKNOWN[EDITORIAL_ID_BYTES] = {0x31, 99};
static const uint8_t KNOWN_TEST_SHA_ABC[EDITORIAL_HASH_BYTES] = {
    0xBA, 0x78, 0x16, 0xBF, 0x8F, 0x01, 0xCF, 0xEA, 0x41, 0x41, 0x40, 0xDE, 0x5D, 0xAE, 0x22, 0x23,
    0xB0, 0x03, 0x61, 0xA3, 0x96, 0x17, 0x7A, 0x9C, 0xB4, 0x10, 0xFF, 0x61, 0xF2, 0x00, 0x15, 0xAD};

static posting_content_state known_test_content;
static posts_state known_test_posts;
static publications_book known_test_pubs;
static pub_follow_state known_test_follow;
static posting_alerts_state known_test_alerts;
static drafting_state known_test_drafting;
static char known_test_buf_data[512];

static void post_known_test_reset(void) {
    memset(&known_test_content, 0, sizeof known_test_content);
    memset(&known_test_posts, 0, sizeof known_test_posts);
    memset(&known_test_pubs, 0, sizeof known_test_pubs);
    memset(&known_test_follow, 0, sizeof known_test_follow);
    memset(&known_test_alerts, 0, sizeof known_test_alerts);
    memset(&known_test_drafting, 0, sizeof known_test_drafting);
    memset(known_test_buf_data, 0, sizeof known_test_buf_data);
}

static post_known_books post_known_test_books(void) {
    return (post_known_books){
        .content = &known_test_content,
        .posts = &known_test_posts,
        .pubs = &known_test_pubs,
        .follow = &known_test_follow,
        .alerts = &known_test_alerts,
        .drafting = &known_test_drafting,
    };
}

static void post_known_test_put_pub(uint32_t slot, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                    uint32_t revision, uint8_t state) {
    publications_record *record = &known_test_pubs.records[slot];
    memset(record, 0, sizeof *record);
    memcpy(record->pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(record->post_id, KNOWN_TEST_POST, EDITORIAL_ID_BYTES);
    record->revision = revision;
    record->state = state;
    record->channel = KNOWN_TEST_CHANNEL;
    record->mode = EDITORIAL_MODE_API;
    record->due_utc = KNOWN_TEST_DUE_UTC;
    (void)posting_pub_index_insert(known_test_pubs.index, pub_id, slot);
    if (slot + 1u > known_test_pubs.count) known_test_pubs.count = slot + 1u;
}

static void post_known_test_put_post(uint8_t state, uint32_t revision) {
    posts_entry *entry = &known_test_posts.entries[0];
    memset(entry, 0, sizeof *entry);
    memcpy(entry->post_id, KNOWN_TEST_POST, EDITORIAL_ID_BYTES);
    memcpy(entry->event_id, KNOWN_TEST_EVENT, EDITORIAL_ID_BYTES);
    entry->revision = revision;
    entry->state = state;
    entry->channel = KNOWN_TEST_CHANNEL;
    entry->lang[0] = 'e';
    entry->lang[1] = 'n';
    known_test_posts.count = 1u;
}

static void post_known_test_put_action(const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t operation, uint8_t status) {
    pub_follow_action *action = &known_test_follow.actions[known_test_follow.action_count];
    memset(action, 0, sizeof *action);
    memcpy(action->pub_id, pub_id, EDITORIAL_ID_BYTES);
    action->channel = KNOWN_TEST_CHANNEL;
    action->operation = operation;
    action->status = status;
    known_test_follow.action_count += 1u;
}

static void post_known_test_unclear_and_moot(ctest_t *test) {
    post_known_books books = post_known_test_books();
    posting_alert_record alert = {.kind = POSTING_ALERT_PUB_WAIT, .channel = KNOWN_TEST_CHANNEL};
    post_known_test_reset();
    post_known_test_put_pub(0u, KNOWN_TEST_PUB_OLD, 1u, EDITORIAL_PUB_UNKNOWN_STATE);
    memcpy(alert.subject, KNOWN_TEST_PUB_OLD, EDITORIAL_ID_BYTES);
    CHECK(test, !pub_follow_lost_is_moot(NULL, &known_test_pubs.records[0]));
    CHECK(test, !pub_follow_lost_is_moot(&known_test_follow, NULL));
    CHECK(test, pub_follow_is_unclear(&known_test_follow, &known_test_pubs.records[0]));
    CHECK(test, !post_known_lost_is_moot(&books, &alert));
    known_test_follow.marks[0].used = 1u;
    known_test_follow.marks[0].channel = KNOWN_TEST_CHANNEL;
    known_test_follow.marks[0].state = PUB_FOLLOW_MARK_WITHDRAWN;
    memcpy(known_test_follow.marks[0].pub_id, KNOWN_TEST_PUB_OLD, EDITORIAL_ID_BYTES);
    known_test_follow.mark_count = 1u;
    CHECK(test, pub_follow_lost_is_moot(&known_test_follow, &known_test_pubs.records[0]));
    CHECK(test, !pub_follow_is_unclear(&known_test_follow, &known_test_pubs.records[0]));
    CHECK(test, post_known_lost_is_moot(&books, &alert));
    CHECK(test, !post_known_lost_is_moot(NULL, &alert));
    alert.kind = POSTING_ALERT_POST_FAILED;
    CHECK(test, !post_known_lost_is_moot(&books, &alert));
}

static void post_known_test_double_and_beside(ctest_t *test) {
    post_known_books books = post_known_test_books();
    posting_alert_record alert = {.kind = POSTING_ALERT_PUB_ATTENTION, .channel = KNOWN_TEST_CHANNEL};
    post_known_test_reset();
    post_known_test_put_post(EDITORIAL_POST_APPROVED_STATE, 2u);
    known_test_posts.entries[0].wanted_revision = 2u;
    post_known_test_put_pub(0u, KNOWN_TEST_PUB_OLD, 1u, EDITORIAL_PUB_LIVE_STATE);
    post_known_test_put_pub(1u, KNOWN_TEST_PUB_NEW, 2u, EDITORIAL_PUB_LIVE_STATE);
    memcpy(alert.subject, KNOWN_TEST_PUB_OLD, EDITORIAL_ID_BYTES);
    CHECK(test, !pub_follow_newer_is_out(&known_test_follow, NULL, &known_test_pubs.records[0]));
    CHECK(test, pub_follow_newer_is_out(&known_test_follow, &known_test_pubs, &known_test_pubs.records[0]));
    CHECK(test, !pub_follow_newer_is_out(&known_test_follow, &known_test_pubs, &known_test_pubs.records[1]));
    CHECK(test, post_known_is_double(&books, &alert));
    CHECK(test, post_known_is_beside_a_new_post(&books, &alert));
    known_test_pubs.records[1].state = EDITORIAL_PUB_FAILED_STATE;
    CHECK(test, !post_known_is_double(&books, &alert));
    known_test_posts.entries[0].revision = 1u;
    known_test_posts.entries[0].wanted_revision = 1u;
    CHECK(test, !post_known_is_beside_a_new_post(&books, &alert));
    CHECK(test, !post_known_is_beside_a_new_post(NULL, &alert));
    memcpy(alert.subject, KNOWN_TEST_UNKNOWN, EDITORIAL_ID_BYTES);
    CHECK(test, !post_known_is_beside_a_new_post(&books, &alert));
}

static void post_known_test_typed_number_and_left(ctest_t *test) {
    post_known_books books = post_known_test_books();
    posting_alert_record alert = {
        .kind = POSTING_ALERT_PUB_ATTENTION, .reason = EDITORIAL_FOLLOW_ALERT_CHANGED, .channel = KNOWN_TEST_CHANNEL};
    core_str_t number;
    post_known_test_reset();
    post_known_test_put_pub(0u, KNOWN_TEST_PUB_OLD, 1u, EDITORIAL_PUB_LIVE_STATE);
    memcpy(known_test_pubs.remote_ids[0], "42", 2u);
    known_test_pubs.records[0].remote_id_bytes = 2u;
    known_test_pubs.records[0].is_number_typed = 1u;
    memcpy(alert.subject, KNOWN_TEST_PUB_OLD, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, post_known_typed_number(NULL, KNOWN_TEST_PUB_OLD).len, 0u);
    CHECK_EQ_U64(test, post_known_typed_number(&books, NULL).len, 0u);
    CHECK_EQ_U64(test, post_known_typed_number(&books, KNOWN_TEST_UNKNOWN).len, 0u);
    number = post_known_typed_number(&books, KNOWN_TEST_PUB_OLD);
    CHECK_EQ_MEM(test, number.ptr, number.len, "42", 2u);
    CHECK(test, post_known_is_left_typed(&books, &alert));
    alert.reason = POSTING_ALERT_REASON_DELETE_REFUSED;
    CHECK(test, !post_known_is_left_typed(&books, &alert));
    known_test_pubs.records[0].is_number_typed = 0u;
    CHECK_EQ_U64(test, post_known_typed_number(&books, KNOWN_TEST_PUB_OLD).len, 0u);
}

static void post_known_test_rights_and_halted(ctest_t *test) {
    post_known_books books = post_known_test_books();
    live_words_case item = {0};
    posting_alert_record alert = {.kind = POSTING_ALERT_CHANNEL_HALTED, .channel = KNOWN_TEST_CHANNEL};
    post_known_test_reset();
    post_known_test_put_pub(0u, KNOWN_TEST_PUB_OLD, 1u, EDITORIAL_PUB_LIVE_STATE);
    known_test_content.channels[0].has_desc = 1u;
    known_test_content.channels[0].desc.mode = EDITORIAL_MODE_API;
    known_test_content.channels[0].desc.flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE;
    memcpy(alert.subject, KNOWN_TEST_UNKNOWN, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, KNOWN_TEST_POST, EDITORIAL_ID_BYTES);
    post_known_note_rights(&books, &item, &alert);
    CHECK_EQ_U64(test, item.can_edit, 1u);
    CHECK_EQ_U64(test, item.can_delete, 1u);
    item = (live_words_case){.is_typed = 1u};
    post_known_note_rights(&books, &item, &alert);
    CHECK_EQ_U64(test, item.can_edit, 1u);
    CHECK_EQ_U64(test, item.can_delete, 0u);
    memcpy(alert.subject, KNOWN_TEST_PUB_OLD, EDITORIAL_ID_BYTES);
    item = (live_words_case){0};
    post_known_note_rights(&books, &item, &alert);
    CHECK_EQ_U64(test, item.is_moved, 2u);
    CHECK(test, !post_known_halted_deletion(&books, &alert));
    post_known_test_put_action(KNOWN_TEST_PUB_OLD, EDITORIAL_FOLLOW_OP_DELETE, PUB_FOLLOW_STATUS_PENDING);
    CHECK(test, post_known_halted_deletion(&books, &alert));
    CHECK(test, !post_known_halted_deletion(NULL, &alert));
}

static void post_known_test_change_ended_and_not_sent(ctest_t *test) {
    post_known_books books = post_known_test_books();
    uint8_t change_id[EDITORIAL_ID_BYTES];
    posting_alert_record alert = {.channel = KNOWN_TEST_CHANNEL};
    post_known_test_reset();
    post_known_test_put_post(EDITORIAL_POST_APPROVED_STATE, 2u);
    CHECK(test, publications_key(KNOWN_TEST_POST, 2u, KNOWN_TEST_CHANNEL, change_id));
    post_known_test_put_pub(0u, change_id, 2u, EDITORIAL_PUB_FAILED_STATE);
    known_test_pubs.records[0].due_utc = 0;
    known_test_pubs.records[0].http_status = 0u;
    memcpy(alert.post_id, KNOWN_TEST_POST, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, post_known_change_is_ended(&books, &known_test_posts.entries[0], KNOWN_TEST_CHANNEL), 1u);
    CHECK(test, post_known_change_was_not_sent(&books, &alert));
    known_test_pubs.records[0].http_status = 500u;
    CHECK(test, !post_known_change_was_not_sent(&books, &alert));
    known_test_pubs.records[0].due_utc = KNOWN_TEST_DUE_UTC;
    CHECK_EQ_U64(test, post_known_change_is_ended(&books, &known_test_posts.entries[0], KNOWN_TEST_CHANNEL), 0u);
    CHECK_EQ_U64(test, post_known_change_is_ended(NULL, &known_test_posts.entries[0], KNOWN_TEST_CHANNEL), 0u);
    CHECK(test, !post_known_change_was_not_sent(NULL, &alert));
}

static void post_known_test_lost_change_and_why(ctest_t *test) {
    post_known_books books = post_known_test_books();
    posting_view_buf buf = {.data = known_test_buf_data, .cap = sizeof known_test_buf_data - 1u};
    posting_alert_record alert = {.kind = POSTING_ALERT_APPROVAL_LOST, .reason = EDITORIAL_STALE_EVENT_CHANGED};
    post_known_test_reset();
    post_known_test_put_post(EDITORIAL_POST_STALE_STATE, 1u);
    post_known_test_put_pub(0u, KNOWN_TEST_PUB_OLD, 1u, EDITORIAL_PUB_UNKNOWN_STATE);
    known_test_pubs.records[0].due_utc = 0;
    memcpy(alert.post_id, KNOWN_TEST_POST, EDITORIAL_ID_BYTES);
    CHECK(test, post_known_lost_change(&books, KNOWN_TEST_POST) == known_test_pubs.records[0].pub_id);
    CHECK(test, post_known_lost_change(&books, KNOWN_TEST_UNKNOWN) == NULL);
    CHECK(test, post_known_lost_change(NULL, KNOWN_TEST_POST) == NULL);
    post_known_put_why(&books, &buf, &alert);
    CHECK(test, buf.used > 0u);
}

static void post_known_test_lost_or_failed_pair(ctest_t *test) {
    post_known_books books = post_known_test_books();
    bool lost = true;
    post_known_test_reset();
    post_known_test_put_post(EDITORIAL_POST_STALE_STATE, 1u);
    CHECK(test, post_known_lost_or_failed(&books, &known_test_posts.entries[0], &lost) == NULL);
    CHECK(test, !lost);
    known_test_alerts.records[0] = (posting_alert_record){.kind = POSTING_ALERT_POST_FAILED, .active = 1u};
    memcpy(known_test_alerts.records[0].post_id, KNOWN_TEST_POST, EDITORIAL_ID_BYTES);
    CHECK(test, post_known_lost_or_failed(&books, &known_test_posts.entries[0], &lost) == &known_test_alerts.records[0]);
    CHECK(test, !lost);
    known_test_alerts.records[1] = (posting_alert_record){.kind = POSTING_ALERT_APPROVAL_LOST, .active = 1u};
    memcpy(known_test_alerts.records[1].post_id, KNOWN_TEST_POST, EDITORIAL_ID_BYTES);
    CHECK(test, post_known_lost_or_failed(&books, &known_test_posts.entries[0], &lost) == &known_test_alerts.records[1]);
    CHECK(test, lost);
    CHECK(test, post_known_lost_or_failed(NULL, &known_test_posts.entries[0], &lost) == NULL);
}

static void post_known_check_lost_edit_words(ctest_t *test, const post_known_books *books,
                                               posting_alert_record *alert) {
    posting_view_buf buf = {.data = known_test_buf_data, .cap = sizeof known_test_buf_data - 1u};
    CHECK(test, post_known_put_answer_reason(books, &buf, alert));
    known_test_buf_data[buf.used] = '\0';
    CHECK_EQ_STR(test, known_test_buf_data,
                 "the channel's answer was lost; the old text is online, the new one may be");
    CHECK(test, post_known_put_answer_step(books, &buf, alert));
    buf = (posting_view_buf){.data = known_test_buf_data, .cap = sizeof known_test_buf_data - 1u};
    alert->kind = POSTING_ALERT_PUB_WAIT;
    alert->reason = EDITORIAL_WAIT_UNKNOWN;
    CHECK(test, post_known_put_answer_reason(books, &buf, alert));
    known_test_buf_data[buf.used] = '\0';
    CHECK_EQ_STR(test, known_test_buf_data,
                 "the channel's answer was lost; the old text is online, the new one may be");
    alert->kind = POSTING_ALERT_UNKNOWN_GAVE_UP;
}

static void post_known_test_undecided_and_answer(ctest_t *test) {
    post_known_books books = post_known_test_books();
    posting_view_buf buf = {.data = known_test_buf_data, .cap = sizeof known_test_buf_data - 1u};
    posting_alert_record alert = {.kind = POSTING_ALERT_UNKNOWN_GAVE_UP};
    post_known_test_reset();
    post_known_test_put_pub(0u, KNOWN_TEST_PUB_OLD, 1u, EDITORIAL_PUB_DUE_STATE);
    post_known_test_put_pub(1u, KNOWN_TEST_PUB_NEW, 2u, EDITORIAL_PUB_WAITS_PERSON_STATE);
    known_test_pubs.records[1].reason = EDITORIAL_WAIT_UNKNOWN;
    known_test_pubs.records[1].due_utc = 0;
    memcpy(alert.subject, KNOWN_TEST_PUB_NEW, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, KNOWN_TEST_POST, EDITORIAL_ID_BYTES);
    CHECK(test, post_known_undecided_of(&books, &alert) == &known_test_pubs.records[1]);
    CHECK(test, post_known_undecided_of(NULL, &alert) == NULL);
    post_known_check_lost_edit_words(test, &books, &alert);
    known_test_pubs.records[0].state = EDITORIAL_PUB_LIVE_STATE;
    memcpy(alert.subject, KNOWN_TEST_PUB_OLD, EDITORIAL_ID_BYTES);
    CHECK(test, post_known_undecided_of(&books, &alert) == NULL);
    CHECK(test, !post_known_put_answer_reason(&books, &buf, &alert));
    CHECK(test, !post_known_put_answer_step(&books, &buf, &alert));
}

static void post_known_test_looked_for_and_settle_shows(ctest_t *test) {
    post_known_books books = post_known_test_books();
    post_known_test_reset();
    post_known_test_put_pub(0u, KNOWN_TEST_PUB_OLD, 1u, EDITORIAL_PUB_LIVE_STATE);
    post_known_test_put_pub(1u, KNOWN_TEST_PUB_NEW, 2u, EDITORIAL_PUB_WAITS_PERSON_STATE);
    known_test_pubs.records[1].reason = EDITORIAL_WAIT_UNKNOWN;
    CHECK(test, !post_known_is_looked_for(NULL));
    CHECK(test, !post_known_is_looked_for(&known_test_pubs.records[1]));
    CHECK(test, !post_known_is_undecided(NULL));
    CHECK(test, post_known_is_undecided(&known_test_pubs.records[1]));
    CHECK(test, !post_known_is_undecided(&known_test_pubs.records[0]));
    known_test_pubs.records[1].state = EDITORIAL_PUB_UNKNOWN_STATE;
    CHECK(test, post_known_is_looked_for(&known_test_pubs.records[1]));
    CHECK(test, post_known_settle_shows(&books, KNOWN_TEST_PUB_NEW));
    CHECK(test, !post_known_settle_shows(&books, KNOWN_TEST_PUB_OLD));
    CHECK(test, !post_known_settle_shows(NULL, KNOWN_TEST_PUB_NEW));
}

static void post_known_test_message_of_post(ctest_t *test) {
    post_known_books books = post_known_test_books();
    post_known_test_reset();
    post_known_test_put_post(EDITORIAL_POST_DRAFT, 1u);
    post_known_test_put_pub(0u, KNOWN_TEST_PUB_OLD, 1u, EDITORIAL_PUB_LIVE_STATE);
    known_test_content.pubs[0] = (posting_book_pub){.used = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
                                                    .channel = KNOWN_TEST_CHANNEL};
    memcpy(known_test_content.pubs[0].pub_id, KNOWN_TEST_PUB_OLD, EDITORIAL_ID_BYTES);
    memcpy(known_test_content.pubs[0].post_id, KNOWN_TEST_POST, EDITORIAL_ID_BYTES);
    CHECK(test, post_known_message_of_post(&books, KNOWN_TEST_POST) == &known_test_pubs.records[0]);
    CHECK(test, post_known_message_of_post(&books, KNOWN_TEST_UNKNOWN) == NULL);
    CHECK(test, post_known_message_of_post(NULL, KNOWN_TEST_POST) == NULL);
}

static void post_known_test_tells_withdrawal(ctest_t *test) {
    post_known_books books = post_known_test_books();
    posting_alert_record alert = {.kind = POSTING_ALERT_PUB_ATTENTION, .channel = KNOWN_TEST_CHANNEL,
                                  .reason = EDITORIAL_FOLLOW_ALERT_PERSON};
    post_known_test_reset();
    memcpy(alert.subject, KNOWN_TEST_PUB_OLD, EDITORIAL_ID_BYTES);
    CHECK(test, post_known_tells_a_withdrawal(EDITORIAL_FOLLOW_ALERT_PERSON));
    CHECK(test, !post_known_tells_a_withdrawal(EDITORIAL_FOLLOW_ALERT_CHANGED));
    CHECK(test, !post_known_tells_withdrawal(&books, &alert));
    post_known_test_put_action(KNOWN_TEST_PUB_OLD, 0u, PUB_FOLLOW_STATUS_MANUAL);
    known_test_follow.actions[0].reason = EDITORIAL_FOLLOW_ALERT_PERSON;
    known_test_follow.actions[0].withdrawn_for = EDITORIAL_FOLLOW_ALERT_PERSON;
    CHECK(test, post_known_tells_withdrawal(&books, &alert));
    CHECK(test, !post_known_tells_withdrawal(NULL, &alert));
}

static void post_known_test_wanted_again(ctest_t *test) {
    post_known_books books = post_known_test_books();
    posting_alert_record alert = {.kind = POSTING_ALERT_PUB_ATTENTION, .channel = KNOWN_TEST_CHANNEL,
                                  .reason = EDITORIAL_FOLLOW_ALERT_PERSON};
    post_known_test_reset();
    memcpy(alert.subject, KNOWN_TEST_PUB_OLD, EDITORIAL_ID_BYTES);
    CHECK(test, !post_known_is_wanted_again(&books, &alert));
    post_known_test_put_action(KNOWN_TEST_PUB_OLD, 0u, PUB_FOLLOW_STATUS_MANUAL);
    known_test_follow.actions[0].reason = EDITORIAL_FOLLOW_ALERT_PERSON;
    known_test_follow.actions[0].withdrawn_for = EDITORIAL_FOLLOW_ALERT_PERSON;
    CHECK(test, !post_known_is_wanted_again(&books, &alert));
    known_test_follow.actions[0].wanted_again = 1u;
    CHECK(test, !post_known_tells_withdrawal(&books, &alert));
    CHECK(test, post_known_is_wanted_again(&books, &alert));
    CHECK(test, !post_known_is_wanted_again(NULL, &alert));
}

static void post_known_test_hidden_and_holds(ctest_t *test) {
    post_known_books books = post_known_test_books();
    post_known_test_reset();
    post_known_test_put_post(EDITORIAL_POST_DRAFT, 1u);
    post_known_test_put_pub(0u, KNOWN_TEST_PUB_OLD, 1u, EDITORIAL_PUB_LIVE_STATE);
    known_test_content.posts[0].used = 1u;
    known_test_content.posts[0].revision = 1u;
    known_test_content.posts[0].channel = KNOWN_TEST_CHANNEL;
    memcpy(known_test_content.posts[0].post_id, KNOWN_TEST_POST, EDITORIAL_ID_BYTES);
    memcpy(known_test_content.posts[0].event_id, KNOWN_TEST_EVENT, EDITORIAL_ID_BYTES);
    known_test_content.events[0].used = 1u;
    known_test_content.events[0].has_core = 1u;
    known_test_content.events[0].status = 4u;
    memcpy(known_test_content.events[0].event_id, KNOWN_TEST_EVENT, EDITORIAL_ID_BYTES);
    known_test_content.pubs[0].used = 1u;
    known_test_content.pubs[0].state = EDITORIAL_PUB_LIVE_STATE;
    known_test_content.pubs[0].channel = KNOWN_TEST_CHANNEL;
    known_test_content.pubs[0].revision = 1u;
    memcpy(known_test_content.pubs[0].pub_id, KNOWN_TEST_PUB_OLD, EDITORIAL_ID_BYTES);
    memcpy(known_test_content.pubs[0].post_id, KNOWN_TEST_POST, EDITORIAL_ID_BYTES);
    CHECK(test, post_known_event_is_hidden(&books, KNOWN_TEST_POST));
    CHECK(test, !post_known_event_is_hidden(NULL, KNOWN_TEST_POST));
    CHECK(test, !post_known_holds_a_new_post(&books, &known_test_posts.entries[0]));
    CHECK(test, !post_known_holds_a_new_post(NULL, &known_test_posts.entries[0]));
}

static void post_known_test_kept_need_and_limit(ctest_t *test) {
    post_known_books books = post_known_test_books();
    stand_words_step words = {.row = POST_STEP_ROW_CHANGE_REFUSED};
    post_known_test_reset();
    post_known_test_put_post(EDITORIAL_POST_DRAFT, 1u);
    post_known_test_put_pub(0u, KNOWN_TEST_PUB_OLD, 1u, EDITORIAL_PUB_LIVE_STATE);
    CHECK(test, !post_known_may_keep_the_old(NULL, &known_test_posts.entries[0], &words));
    CHECK(test, !post_known_may_keep_the_old(&books, &known_test_posts.entries[0], &words));
    CHECK(test, !post_known_is_being_sent(&books, &known_test_posts.entries[0]));
    CHECK(test, !post_known_is_being_sent(NULL, &known_test_posts.entries[0]));
    CHECK(test, !post_known_waits_for_the_deletion(&books, &known_test_pubs.records[0], &known_test_posts.entries[0]));
    CHECK(test, post_known_lacks_text(&books, &known_test_posts.entries[0]));
    CHECK(test, !post_known_lacks_text(NULL, &known_test_posts.entries[0]));
    CHECK_EQ_U64(test, post_known_limit_of(NULL), 21600u);
    known_test_alerts.missed_limit_s = 120u;
    CHECK_EQ_U64(test, post_known_limit_of(&books), 120u);
}

static void post_known_test_stopped_failed_and_unclear_words(ctest_t *test) {
    post_known_books books = post_known_test_books();
    posting_view_buf buf = {.data = known_test_buf_data, .cap = sizeof known_test_buf_data - 1u};
    post_known_test_reset();
    post_known_test_put_post(EDITORIAL_POST_APPROVED_STATE, 1u);
    post_known_test_put_pub(0u, KNOWN_TEST_PUB_OLD, 1u, EDITORIAL_PUB_DUE_STATE);
    CHECK(test, post_known_stop_of_pub(&books, &known_test_pubs.records[0]) == NULL);
    CHECK(test, post_known_stop_of_pub(NULL, &known_test_pubs.records[0]) == NULL);
    CHECK(test, post_known_still_wanted(&books, &known_test_pubs.records[0]));
    CHECK(test, !post_known_still_wanted(NULL, &known_test_pubs.records[0]));
    known_test_posts.entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    CHECK(test, !post_known_still_wanted(&books, &known_test_pubs.records[0]));
    known_test_pubs.records[0].state = EDITORIAL_PUB_FAILED_STATE;
    known_test_pubs.records[0].http_status = 502u;
    post_known_put_failed_why(&books, &buf, &known_test_pubs.records[0]);
    CHECK(test, buf.used > 0u);
    CHECK(test, post_known_unclear_words(&books, KNOWN_TEST_POST) == NULL);
    CHECK(test, post_known_unclear_words(NULL, KNOWN_TEST_POST) == NULL);
}

static void post_known_test_rows_sent_title_source_shown(ctest_t *test) {
    post_known_books books = post_known_test_books();
    posting_alert_record alert = {.kind = POSTING_ALERT_PUB_ATTENTION, .reason = POSTING_ALERT_REASON_EVENT_HIDDEN,
                                  .due_utc = KNOWN_TEST_DUE_UTC};
    uint8_t hash[EDITORIAL_HASH_BYTES];
    post_known_test_reset();
    post_known_test_put_post(EDITORIAL_POST_APPROVED_STATE, 1u);
    memcpy(alert.subject, KNOWN_TEST_PUB_OLD, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, KNOWN_TEST_POST, EDITORIAL_ID_BYTES);
    known_test_content.pubs[0].used = 1u;
    memcpy(known_test_content.pubs[0].pub_id, KNOWN_TEST_PUB_OLD, EDITORIAL_ID_BYTES);
    known_test_content.pubs[0].sent.known = POSTING_BOOK_SENT_START | POSTING_BOOK_SENT_TITLE;
    known_test_content.pubs[0].sent.start_utc = KNOWN_TEST_START_UTC;
    memcpy(known_test_content.pubs[0].sent.title_hash, KNOWN_TEST_SHA_ABC, EDITORIAL_HASH_BYTES);
    known_test_content.events[0].used = 1u;
    known_test_content.events[0].has_name = 1u;
    memcpy(known_test_content.events[0].event_id, KNOWN_TEST_EVENT, EDITORIAL_ID_BYTES);
    memcpy(known_test_content.events[0].name, "abc", 3u);
    known_test_content.events[0].name_len = 3u;
    CHECK(test, post_known_sent_of(&books, &alert) == &known_test_content.pubs[0].sent);
    CHECK(test, post_known_sent_of(NULL, &alert) == NULL);
    CHECK_EQ_I64(test, post_known_start_online(&books, &alert), KNOWN_TEST_START_UTC);
    CHECK(test, !post_known_title_has_changed(&books, &alert, &known_test_posts.entries[0]));
    known_test_content.events[0].name[0] = 'x';
    CHECK(test, post_known_title_has_changed(&books, &alert, &known_test_posts.entries[0]));
    CHECK(test, !post_known_source_of(&books, &known_test_posts.entries[0], hash));
    CHECK(test, !post_known_event_is_shown(&books, &alert));
    CHECK(test, !post_known_is_no_news(&books, &alert));
    CHECK(test, post_known_event_has_changed(&books, &alert));
}

CTEST_SUITE("post_known",
            {"unclear_and_moot", post_known_test_unclear_and_moot},
            {"double_and_beside", post_known_test_double_and_beside},
            {"typed_number_and_left", post_known_test_typed_number_and_left},
            {"rights_and_halted", post_known_test_rights_and_halted},
            {"change_ended_and_not_sent", post_known_test_change_ended_and_not_sent},
            {"lost_change_and_why", post_known_test_lost_change_and_why},
            {"lost_or_failed_pair", post_known_test_lost_or_failed_pair},
            {"undecided_and_answer", post_known_test_undecided_and_answer},
            {"looked_for_and_settle_shows", post_known_test_looked_for_and_settle_shows},
            {"message_of_post", post_known_test_message_of_post},
            {"tells_withdrawal", post_known_test_tells_withdrawal},
            {"wanted_again", post_known_test_wanted_again},
            {"hidden_and_holds", post_known_test_hidden_and_holds},
            {"kept_need_and_limit", post_known_test_kept_need_and_limit},
            {"stopped_failed_and_unclear_words", post_known_test_stopped_failed_and_unclear_words},
            {"rows_sent_title_source_shown", post_known_test_rows_sent_title_source_shown})

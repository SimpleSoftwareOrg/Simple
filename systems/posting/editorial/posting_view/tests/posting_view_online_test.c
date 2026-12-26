#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"

enum { ONLINE_NOW = 1800000000, ONLINE_HOUR = 3600, ONLINE_DAY = 86400, ONLINE_CHANNEL = 3 };

static posts_state online_posts;
static posting_alerts_state online_alerts;
static posting_content_state online_content;
static publications_book online_pubs;
static pub_marks_state online_marks;
static const posting_view_facts online_facts = {.posts = &online_posts, .alerts = &online_alerts, .content = &online_content,
                                                .pubs = &online_pubs, .marks = &online_marks, .now_utc = ONLINE_NOW};

static void online_put_message(void) {
    publications_record *record = &online_pubs.records[0];
    posting_content_pub *pub = &online_content.pubs[0];
    *record = (publications_record){.pub_id = {5u}, .post_id = {1u}, .revision = 1u, .channel = ONLINE_CHANNEL, .state = EDITORIAL_PUB_LIVE_STATE};
    online_pubs.count = 1u;
    for (size_t slot = 0; slot < PUBLICATIONS_INDEX_SLOTS; slot++) online_pubs.index[slot] = 1u;
    pub->used = 1u;
    pub->pub_id[0] = 5u;
    pub->post_id[0] = 1u;
    pub->revision = 1u;
    pub->channel = ONLINE_CHANNEL;
    pub->state = POSTING_BOOK_PUB_LIVE;
}

static posts_entry *online_open(uint8_t state, int64_t start_after_s) {
    posts_entry *entry = &online_posts.entries[1];
    memset(&online_posts, 0, sizeof online_posts);
    memset(&online_alerts, 0, sizeof online_alerts);
    memset(&online_content, 0, sizeof online_content);
    memset(&online_pubs, 0, sizeof online_pubs);
    memset(&online_marks, 0, sizeof online_marks);
    *entry = (posts_entry){.post_id = {1u}, .event_id = {1u}, .state = state, .revision = 2u, .channel = ONLINE_CHANNEL,
                           .event_start_utc = ONLINE_NOW + start_after_s};
    online_put_message();
    return entry;
}

static const posts_entry *online_open_unclear(uint8_t pub_state, int64_t start_after_s) {
    const posts_entry *entry = online_open(EDITORIAL_POST_DRAFT, start_after_s);
    online_content.pubs[0].state = pub_state;
    online_content.pubs[0].wait_reason = POSTING_BOOK_WAIT_UNKNOWN;
    online_content.pubs[0].due_utc = ONLINE_NOW - ONLINE_DAY;
    online_pubs.records[0].state = pub_state == POSTING_BOOK_PUB_UNKNOWN ? EDITORIAL_PUB_UNKNOWN_STATE : EDITORIAL_PUB_WAITS_PERSON_STATE;
    online_pubs.records[0].mode = EDITORIAL_MODE_API;
    online_pubs.records[0].reason = EDITORIAL_WAIT_UNKNOWN;
    online_pubs.records[0].due_utc = ONLINE_NOW - ONLINE_DAY;
    return entry;
}

static const posting_alert_record *online_alert(uint8_t kind, uint8_t reason) {
    posting_alert_record *record = &online_alerts.records[1];
    *record = (posting_alert_record){.post_id = {1u}, .subject = {5u}, .kind = kind, .reason = reason, .channel = ONLINE_CHANNEL, .active = 1u,
                                     .last_us = (int64_t)ONLINE_NOW * 1000000};
    return record;
}

static bool online_shown(uint8_t kind, uint8_t reason) {
    return posting_rows_alert_shown(&online_facts, online_alert(kind, reason));
}

static void t_online_a_draft_stays_open_until_the_event_is_over(ctest_t *test) {
    const posts_entry *entry = online_open(EDITORIAL_POST_DRAFT, -ONLINE_HOUR);
    CHECK(test, !posting_rows_closed(&online_facts, entry, NULL));
    CHECK(test, online_shown(POSTING_ALERT_DRAFT_WAIT, 0u));
    CHECK(test, posting_rows_no_step(&online_facts, online_alert(POSTING_ALERT_DRAFT_WAIT, 0u)) == NULL);
    CHECK(test, posting_view_no_step(&online_facts, entry) == NULL);
    entry = online_open(EDITORIAL_POST_DRAFT, -2 * ONLINE_DAY);
    CHECK(test, posting_rows_closed(&online_facts, entry, NULL));
    CHECK(test, !online_shown(POSTING_ALERT_DRAFT_WAIT, 0u));
}

static void t_online_a_late_correction_says_that_it_was_not_sent(ctest_t *test) {
    static const uint8_t STATES[] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_SCHEDULED_STATE};
    for (size_t index = 0; index < sizeof STATES; index++) {
        const char *words = posting_view_no_step(&online_facts, online_open(STATES[index], -2 * ONLINE_DAY));
        CHECK(test, words != NULL && strstr(words, "the event is over, so this new text was not sent; the old text is still online") != NULL);
    }
}

static void t_online_alerts_about_the_text_end_with_the_event(ctest_t *test) {
    static const uint8_t TEXT[] = {POSTING_ALERT_REASON_EVENT, POSTING_ALERT_REASON_ADDRESS, POSTING_ALERT_REASON_CHANGE_REFUSED};
    static const uint8_t STAYS[] = {POSTING_ALERT_REASON_DELETE_REFUSED, POSTING_ALERT_REASON_CANNOT_DELETE, POSTING_ALERT_REASON_PLACE_MOVED,
                                    POSTING_ALERT_REASON_EVENT_REMOVED, POSTING_ALERT_REASON_EVENT_CANCELLED};
    for (size_t index = 0; index < sizeof TEXT; index++) {
        (void)online_open(EDITORIAL_POST_STALE_STATE, -ONLINE_HOUR);
        CHECK(test, online_shown(POSTING_ALERT_PUB_ATTENTION, TEXT[index]));
        (void)online_open(EDITORIAL_POST_STALE_STATE, -2 * ONLINE_DAY);
        CHECK(test, !online_shown(POSTING_ALERT_PUB_ATTENTION, TEXT[index]));
        (void)online_open(EDITORIAL_POST_WITHDRAWN_STATE, -2 * ONLINE_DAY);
        CHECK(test, online_shown(POSTING_ALERT_PUB_ATTENTION, TEXT[index]));
    }
    for (size_t index = 0; index < sizeof STAYS; index++) {
        (void)online_open(EDITORIAL_POST_STALE_STATE, -2 * ONLINE_DAY);
        CHECK(test, online_shown(POSTING_ALERT_PUB_ATTENTION, STAYS[index]));
    }
}

static void t_online_a_message_that_is_gone_is_told_once(ctest_t *test) {
    (void)online_open(EDITORIAL_POST_DRAFT, ONLINE_HOUR);
    online_marks.records[0] = (pub_marks_record){.pub_id = {5u}, .gone_utc = ONLINE_NOW, .channel = ONLINE_CHANNEL, .used = 1u};
    online_marks.count = 1u;
    for (size_t slot = 0; slot < PUB_MARKS_INDEX_SLOTS; slot++) online_marks.index[slot] = 1u;
    CHECK(test, !online_shown(POSTING_ALERT_DRAFT_WAIT, 0u));
    CHECK(test, !online_shown(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_EVENT));
    CHECK(test, online_shown(POSTING_ALERT_POST_GONE, 0u));
}

static void t_online_an_outstanding_answer_leaves_something_to_do(ctest_t *test) {
    static const uint8_t STATES[] = {POSTING_BOOK_PUB_UNKNOWN, POSTING_BOOK_PUB_WAITS};
    static const char *const WORDS[] = {"nothing yet: Simple is still looking whether the post is online",
                                        "look whether this post is online and call resolve"};
    static const int64_t STARTS[] = {ONLINE_HOUR, -ONLINE_HOUR, -2 * ONLINE_DAY};
    for (size_t index = 0; index < sizeof STATES * (sizeof STARTS / sizeof STARTS[0]); index++) {
        const int64_t start_s = STARTS[index % (sizeof STARTS / sizeof STARTS[0])];
        const posts_entry *entry = online_open_unclear(STATES[index % sizeof STATES], start_s);
        const char *words = posting_view_no_step(&online_facts, entry);
        CHECK(test, posting_rows_no_step(&online_facts, online_alert(POSTING_ALERT_APPROVAL_LOST, 0u)) == NULL);
        CHECK(test, start_s > 0 ? words == NULL : words != NULL && strcmp(words, WORDS[index % sizeof STATES]) == 0);
    }
}

static uint8_t online_way(const posts_entry *entry) {
    const core_str_t told = core_str_from_cstr("correct it there by hand");
    return (uint8_t)failed_words_way_of(&online_content, entry->post_id, entry->state, told);
}

static void t_online_the_way_of_an_unsent_change_agrees_with_the_facts(ctest_t *test) {
    const posts_entry *entry = online_open(EDITORIAL_POST_SCHEDULED_STATE, ONLINE_DAY);
    online_content.posts[0] = (posting_content_post){.used = 1u, .post_id = {1u}, .event_id = {1u}, .state = EDITORIAL_POST_SCHEDULED_STATE,
                                                     .revision = 2u, .channel = ONLINE_CHANNEL};
    CHECK(test, posting_facts_is_online(&online_facts, entry->post_id));
    CHECK_EQ_U64(test, online_way(entry), FAILED_WORDS_SEND_AGAIN_ONLINE);
    online_content.pubs[0].state = POSTING_BOOK_PUB_FAILED;
    CHECK(test, !posting_facts_is_online(&online_facts, entry->post_id));
    CHECK_EQ_U64(test, online_way(entry), FAILED_WORDS_OTHER_WAY);
}

CTEST_SUITE("posting_view_online", {"a_draft_stays_open_until_the_event_is_over", t_online_a_draft_stays_open_until_the_event_is_over},
            {"the_way_of_an_unsent_change_agrees_with_the_facts", t_online_the_way_of_an_unsent_change_agrees_with_the_facts},
            {"a_late_correction_says_that_it_was_not_sent", t_online_a_late_correction_says_that_it_was_not_sent},
            {"alerts_about_the_text_end_with_the_event", t_online_alerts_about_the_text_end_with_the_event},
            {"a_message_that_is_gone_is_told_once", t_online_a_message_that_is_gone_is_told_once},
            {"an_outstanding_answer_leaves_something_to_do", t_online_an_outstanding_answer_leaves_something_to_do})

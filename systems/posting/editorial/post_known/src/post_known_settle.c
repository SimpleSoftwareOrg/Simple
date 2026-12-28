#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/draft_event/draft_event.h"
#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_list.h"

bool post_known_is_looked_for(const publications_record *pub) {
    return pub != NULL && pub->state == EDITORIAL_PUB_UNKNOWN_STATE && pub->mode == EDITORIAL_MODE_API;
}

bool post_known_is_undecided(const publications_record *pub) {
    if (pub == NULL) return false;
    if (pub->state == EDITORIAL_PUB_DUE_STATE || pub->state == EDITORIAL_PUB_IN_FLIGHT_STATE) return true;
    return publications_unclear(pub);
}

const publications_record *post_known_undecided_of(const post_known_books *books, const posting_alert_record *record) {
    const publications_record *pub;
    if (books == NULL || books->pubs == NULL || record == NULL) return NULL;
    if (record->kind != POSTING_ALERT_UNKNOWN_GAVE_UP) return NULL;
    pub = publications_by_id(books->pubs, record->subject);
    return pub != NULL && post_known_is_undecided(pub) ? pub : NULL;
}

const char *post_known_unclear_words(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint8_t *unclear;
    const publications_record *pub;
    if (books == NULL || books->content == NULL || post_id == NULL) return NULL;
    unclear = posting_content_unclear_pub(books->content, post_id, 0u);
    if (unclear == NULL) return NULL;
    pub = books->pubs == NULL ? NULL : publications_by_id(books->pubs, unclear);
    return missed_words_unclear(pub != NULL && post_known_is_looked_for(pub));
}

bool post_known_settle_shows(const post_known_books *books, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *pub;
    if (books == NULL || books->pubs == NULL || pub_id == NULL) return false;
    pub = publications_by_id(books->pubs, pub_id);
    return pub != NULL && pub_follow_is_unclear(books->follow, pub) && post_known_is_looked_for(pub);
}

static const publications_record *lost_answer_pub_of(const post_known_books *books,
                                                       const posting_alert_record *record) {
    const publications_record *pub;
    bool is_wait;
    if (books == NULL || books->pubs == NULL || record == NULL) return NULL;
    is_wait = record->kind == POSTING_ALERT_PUB_WAIT && record->reason == EDITORIAL_WAIT_UNKNOWN;
    if (record->kind != POSTING_ALERT_UNKNOWN_GAVE_UP && !is_wait) return NULL;
    pub = publications_by_id(books->pubs, record->subject);
    return pub != NULL && post_known_is_undecided(pub) ? pub : NULL;
}

static bool is_seen_not_found(const post_known_books *books, const posting_alert_record *record) {
    if (record == NULL || record->kind != POSTING_ALERT_PUB_ATTENTION) return false;
    if (record->reason != EDITORIAL_FOLLOW_ALERT_PERSON) return false;
    return pub_follow_deletion_refused(books->follow, record->subject, record->channel) &&
           pub_follow_seen_by_person(books->follow, record->subject, record->channel);
}

bool post_known_put_answer_reason(const post_known_books *books, posting_view_buf *buf,
                                  const posting_alert_record *record) {
    const publications_record *pub = lost_answer_pub_of(books, record);
    if (buf == NULL || books == NULL) return false;
    if (pub != NULL) {
        posting_view_buf_cstr(buf, posting_alerts_lost_answer_words(pub->due_utc == 0));
        return true;
    }
    if (!is_seen_not_found(books, record)) return false;
    posting_view_buf_cstr(buf, posting_alerts_seen_not_found_words());
    return true;
}

bool post_known_put_answer_step(const post_known_books *books, posting_view_buf *buf,
                                const posting_alert_record *record) {
    const publications_record *pub = post_known_undecided_of(books, record);
    if (pub == NULL || buf == NULL) return false;
    posting_answer_lines_put_answer_step(buf, pub->state, pub->pub_id, record->post_id);
    posting_view_buf_mark_step(buf, pub->state == EDITORIAL_PUB_WAITS_PERSON_STATE ? "resolve" : "show");
    return true;
}

const posting_alert_record *post_known_stop_of_pub(const post_known_books *books, const publications_record *rec) {
    if (books == NULL || books->alerts == NULL || rec == NULL || rec->mode != EDITORIAL_MODE_API) return NULL;
    if (rec->state != EDITORIAL_PUB_DUE_STATE && rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE) return NULL;
    return posting_alerts_stop_of(books->alerts, rec->channel);
}

bool post_known_still_wanted(const post_known_books *books, const publications_record *rec) {
    const posts_entry *entry;
    if (books == NULL || books->posts == NULL || rec == NULL) return false;
    entry = posts_find(books->posts, rec->post_id);
    if (entry == NULL || entry->revision != rec->revision) return false;
    return entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
}

void post_known_put_failed_why(const post_known_books *books, posting_view_buf *buf, const publications_record *rec) {
    failed_words_case item;
    if (books == NULL || buf == NULL || rec == NULL) return;
    item = (failed_words_case){.told = publications_text(books->pubs, rec),
                               .http_status = rec->http_status,
                               .actor = rec->actor,
                               .held_why = posting_content_held_why(books->content, rec->pub_id)};
    failed_words_why(buf, &item);
}

const posting_book_sent *post_known_sent_of(const post_known_books *books, const posting_alert_record *record) {
    uint32_t slot;
    if (books == NULL || books->content == NULL || record == NULL) return NULL;
    slot = posting_book_find_pub(books->content->pubs, record->subject);
    return slot < POSTING_BOOK_PUBS ? &books->content->pubs[slot].sent : NULL;
}

bool post_known_source_of(const post_known_books *books, const posts_entry *entry, uint8_t now[EDITORIAL_HASH_BYTES]) {
    const drafting_event *event;
    draft_form_aim aim;
    if (books == NULL || books->drafting == NULL || entry == NULL || now == NULL) return false;
    event = drafting_event_find(books->drafting, entry->event_id);
    if (event == NULL || event->has_core == 0) return false;
    aim = (draft_form_aim){.content = books->content, .channel = entry->channel};
    memcpy(aim.lang, entry->lang, sizeof aim.lang);
    return drafting_source_hash(event, aim, now);
}

bool post_known_event_is_shown(const post_known_books *books, const posting_alert_record *record) {
    const posts_entry *entry;
    const drafting_event *event;
    if (books == NULL || books->posts == NULL || books->drafting == NULL || record == NULL) return false;
    entry = posts_find(books->posts, record->post_id);
    if (entry == NULL || entry->state == EDITORIAL_POST_WITHDRAWN_STATE) return false;
    event = drafting_event_find(books->drafting, entry->event_id);
    if (event == NULL) return false;
    return event->has_core != 0 && event->core.status == POSTING_CONTENT_STATUS_PUBLISHED;
}

bool post_known_title_has_changed(const post_known_books *books, const posting_alert_record *record,
                                  const posts_entry *entry) {
    const posting_book_sent *sent = post_known_sent_of(books, record);
    const posting_content_event *event;
    uint8_t now[EDITORIAL_HASH_BYTES];
    if (sent == NULL || (sent->known & POSTING_BOOK_SENT_TITLE) == 0 || entry == NULL) return false;
    event = posting_lines_event(books->content, entry->event_id);
    if (event == NULL || event->has_name == 0) return false;
    return sha256_of(event->name, event->name_len, now) && memcmp(now, sent->title_hash, sizeof now) != 0;
}

int64_t post_known_start_online(const post_known_books *books, const posting_alert_record *record) {
    const posting_book_sent *sent = post_known_sent_of(books, record);
    if (record == NULL) return 0;
    return sent != NULL && (sent->known & POSTING_BOOK_SENT_START) != 0 ? sent->start_utc : record->due_utc;
}

static bool post_known_start_has_changed(const post_known_books *books, const posting_alert_record *record) {
    const posts_entry *entry;
    const posting_content_event *event;
    int64_t online_utc;
    if (books == NULL || books->posts == NULL || record == NULL) return false;
    entry = posts_find(books->posts, record->post_id);
    event = entry == NULL ? NULL : posting_lines_event(books->content, entry->event_id);
    online_utc = post_known_start_online(books, record);
    return event != NULL && event->has_core != 0 && online_utc > 0 && event->start_utc != online_utc;
}

static bool post_known_event_is_back(const post_known_books *books, const posting_alert_record *record) {
    const posts_entry *entry;
    uint8_t now[EDITORIAL_HASH_BYTES];
    if (books == NULL || books->posts == NULL || books->alerts == NULL || record == NULL) return false;
    entry = posts_find(books->posts, record->post_id);
    if (!post_known_source_of(books, entry, now) || post_known_start_has_changed(books, record)) return false;
    if (post_known_title_has_changed(books, record, entry)) return false;
    return posting_plans_online_from(&books->alerts->plans, record->post_id, now);
}

bool post_known_event_has_changed(const post_known_books *books, const posting_alert_record *record) {
    const posts_entry *entry;
    const posting_plans *plans;
    uint8_t now[EDITORIAL_HASH_BYTES];
    if (books == NULL || books->posts == NULL || books->alerts == NULL || record == NULL) return false;
    entry = posts_find(books->posts, record->post_id);
    plans = &books->alerts->plans;
    if (post_known_start_has_changed(books, record)) return true;
    if (entry != NULL && post_known_title_has_changed(books, record, entry)) return true;
    return post_known_source_of(books, entry, now) && posting_plans_online_known(plans, record->post_id) &&
           !posting_plans_online_from(plans, record->post_id, now);
}

bool post_known_is_no_news(const post_known_books *books, const posting_alert_record *record) {
    if (books == NULL || record == NULL) return false;
    if (record->kind == POSTING_ALERT_WEEK_CHANGED) return post_known_week_took_the_yes(books, record->post_id);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION) return false;
    if (record->reason == POSTING_ALERT_REASON_EVENT_HIDDEN) return post_known_event_is_shown(books, record);
    return record->reason == POSTING_ALERT_REASON_EVENT && post_known_event_is_back(books, record);
}

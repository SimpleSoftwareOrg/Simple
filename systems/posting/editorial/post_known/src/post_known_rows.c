#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

int64_t post_known_event_start(const post_known_books *books, const posts_entry *entry) {
    const posting_content_event *event = posting_lines_event(books->content, entry->event_id);
    if (event != NULL && event->has_core != 0) return event->start_utc;
    return entry->event_start_utc;
}

int64_t post_known_rank(const post_known_books *books, const posts_entry *entry, int64_t now_utc) {
    return posting_answer_lines_entry_rank(books->content, entry, now_utc);
}

uint8_t post_known_phase(const post_known_books *books, const posts_entry *entry, int64_t now_utc) {
    return posting_answer_lines_entry_phase(books->content, entry, now_utc);
}

uint8_t post_known_phase_of(const post_known_books *books, const posts_entry *entry, int64_t now_utc) {
    return entry == NULL ? POSTING_PHASE_AHEAD : post_known_phase(books, entry, now_utc);
}

bool post_known_is_ahead(const post_known_books *books, const posts_entry *entry, int64_t now_utc) {
    return post_known_phase_of(books, entry, now_utc) == POSTING_PHASE_AHEAD;
}

const posting_alert_record *post_known_missed_of(const post_known_books *books, const posts_entry *entry) {
    if (books->alerts == NULL || entry->state != EDITORIAL_POST_SCHEDULED_STATE) return NULL;
    return posting_alerts_missed_of(books->alerts, entry->post_id);
}

bool post_known_pub_has_begun(const post_known_books *books, const publications_record *rec, int64_t now_utc) {
    const posts_entry *post = rec->due_utc == 0 ? NULL : posts_find(books->posts, rec->post_id);
    if (post == NULL) return false;
    return posting_missed_past_start(rec->due_utc, posting_phase_start_of(post->event_id, post->event_start_utc), now_utc);
}

bool post_known_pub_never_left(const post_known_books *books, const publications_record *rec, int64_t now_utc) {
    if (rec->state == EDITORIAL_PUB_FAILED_STATE) return true;
    return rec->state == EDITORIAL_PUB_DUE_STATE &&
           posting_missed_is_late(rec->due_utc, now_utc, books->alerts->missed_limit_s);
}

bool post_known_put_not_sent(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record,
                             int64_t now_utc) {
    missed_words_old old = {.channel = record->channel};
    if (!posting_alerts_not_sent(record)) return false;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *other = &books->alerts->records[slot];
        if (!posting_alerts_in_line(other, record->channel, now_utc)) continue;
        old.count += 1u;
        if (post_known_is_ahead(books, posts_find(books->posts, other->post_id), now_utc)) old.ahead += 1u;
    }
    missed_words_not_sent(buf, &old);
    return true;
}

int64_t post_known_wait_stamp(const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_DRAFT ? entry->created_us : entry->updated_us;
}

bool post_known_is_kept(const post_known_books *books, const posts_entry *entry) {
    return posting_answer_lines_is_kept(books->drafting, entry);
}

const publications_record *post_known_own_pub(const post_known_books *books, const posts_entry *entry) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (books->pubs == NULL || !publications_key(entry->post_id, entry->revision, entry->channel, pub_id)) return NULL;
    return publications_by_id(books->pubs, pub_id);
}

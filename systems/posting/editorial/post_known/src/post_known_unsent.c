#include "systems/posting/editorial/alert_lines/alert_lines.h"
#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_plans/posting_plans.h"

const posting_alert_record *post_known_refused_of(const post_known_books *books, const posts_entry *entry) {
    return books->alerts == NULL ? NULL : posting_alerts_refused_of(books->alerts, entry->post_id);
}

bool post_known_failed_too_long(const post_known_books *books, const publications_record *rec) {
    const posts_entry *entry = rec == NULL ? NULL : posts_find(books->posts, rec->post_id);
    const publications_channel *channel = entry == NULL || books->pubs == NULL ? NULL : publications_channel_of(books->pubs, entry->channel);
    if (rec == NULL || rec->state != EDITORIAL_PUB_FAILED_STATE || entry == NULL) return false;
    if (posting_content_held_why(books->content, rec->pub_id) == POSTING_CONTENT_NOT_HELD) return false;
    return posting_answer_lines_text_too_long(books->content, entry, posts_text_of(books->posts, entry->post_id),
                                              channel == NULL ? 0u : channel->mode);
}

void post_known_put_side(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry) {
    const publications_record *record = entry == NULL ? NULL : post_known_own_pub(books, entry);
    if (record == NULL || record->state == EDITORIAL_PUB_LIVE_STATE) return;
    posting_answer_lines_side_note(buf, books->content, entry->channel);
}

bool post_known_put_not_changed(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record) {
    const bool is_by_hand = posting_content_by_hand(books->content, record->channel);
    if (!is_by_hand && !post_known_change_was_not_sent(books, record)) return false;
    posting_answer_lines_put_not_changed_words(buf, is_by_hand);
    return true;
}

void post_known_put_failed_plan(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *failed) {
    const posting_plan *plan = posting_plans_of(&books->alerts->plans, failed->post_id);
    const publications_record *rec = plan == NULL ? NULL : publications_by_id(books->pubs, plan->pub_id);
    if (rec == NULL) posting_alerts_put_reason(buf, failed);
    else if (post_known_failed_too_long(books, rec)) posting_view_buf_cstr(buf, posting_answer_lines_too_long_why());
    else post_known_put_failed_why(books, buf, rec);
}

lost_words_step post_known_failed_step(const post_known_books *books, const posts_entry *entry) {
    return post_known_failed_too_long(books, post_known_own_pub(books, entry))
               ? posting_answer_lines_too_long_step(entry->state)
               : failed_words_next(books->content, entry->post_id, entry->state);
}

uint8_t post_known_after_live_of(const post_known_books *books, const posts_entry *entry, const uint8_t **out_gone) {
    const posting_alert_record *after = books->alerts == NULL || entry == NULL ? NULL : posting_alerts_after_live(books->alerts, entry->post_id);
    const bool has_typed = after != NULL && after->kind == POSTING_ALERT_POST_GONE && post_known_typed_number(books, after->subject).len > 0u;
    return posting_answer_lines_after_live_state(after, has_typed, out_gone);
}

static uint8_t message_of(const post_known_books *books, const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_SCHEDULED_STATE ? post_known_after_live_of(books, entry, NULL) : NEED_WORDS_MESSAGE_FINE;
}

bool post_known_is_too_long(const post_known_books *books, const posts_entry *entry) {
    const publications_channel *channel = books == NULL || books->pubs == NULL || entry == NULL ? NULL : publications_channel_of(books->pubs, entry->channel);
    if (books == NULL || entry == NULL || books->posts == NULL) return false;
    return posting_answer_lines_text_too_long(books->content, entry, posts_text_of(books->posts, entry->post_id),
                                              channel == NULL ? 0u : channel->mode);
}

need_words_post post_known_look_at(const post_known_books *books, const posts_entry *entry, int64_t now_utc) {
    const publications_record *own = post_known_own_pub(books, entry);
    need_words_post post = {.state = entry->state, .pictures = entry->image_count, .message = message_of(books, entry),
                            .has_begun = post_known_is_ahead(books, entry, now_utc) ? 0u : 1u};
    if (entry->state == EDITORIAL_POST_DRAFT && (own == NULL || own->state != EDITORIAL_PUB_LIVE_STATE)) {
        post.too_long = post_known_is_too_long(books, entry) ? 1u : 0u;
    }
    if (entry->state == EDITORIAL_POST_DRAFT) post.no_text = post_known_lacks_text(books, entry) ? 1u : 0u;
    posting_answer_lines_fill_need_pictures(books->content, entry, &post);
    return post;
}

void post_known_put_failed_row(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry,
                               const publications_record *rec) {
    if (post_known_failed_too_long(books, rec)) {
        posting_answer_lines_put_too_long_row(buf, entry);
        return;
    }
    const lost_words_step step = failed_words_next(books->content, entry->post_id, entry->state);
    post_known_put_failed_why(books, buf, rec);
    posting_answer_lines_put_step(buf, &step, entry->post_id);
}

void post_known_put_failed_show(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry,
                                const publications_record *rec) {
    const failed_words_case item = {.told = publications_text(books->pubs, rec), .http_status = rec->http_status,
                                    .actor = rec->actor, .held_why = posting_content_held_why(books->content, rec->pub_id)};
    if (post_known_failed_too_long(books, rec)) {
        posting_answer_lines_failed_show(buf, &item, entry->state, true);
        return;
    }
    const lost_words_step step = failed_words_next_shown(books->content, entry->post_id, entry->state);
    failed_words_put_show(buf, &item, &step);
}

#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_words/posting_words.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_list.h"
#include "systems/posting/editorial/sent_place/sent_place.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

bool post_known_looks_at(const post_known_books *books, uint8_t channel, posting_content_channel *found) {
    return posting_content_channel_of(books->content, channel, found) && posting_lines_has_looks(found);
}

bool post_known_is_past(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES], int64_t now_utc) {
    const posts_entry *entry = posts_find(books->posts, post_id);
    if (entry == NULL) return false;
    return entry->state == EDITORIAL_POST_WITHDRAWN_STATE || post_known_phase(books, entry, now_utc) == POSTING_PHASE_OVER;
}

bool post_known_is_live_still(const post_known_books *books, const publications_record *rec, int64_t now_utc) {
    if (rec == NULL || rec->state != EDITORIAL_PUB_LIVE_STATE) return false;
    if (books->follow != NULL && pub_follow_mark_for(books->follow, rec->pub_id, rec->channel) != NULL) return false;
    return !post_known_is_past(books, rec->post_id, now_utc);
}

void post_known_put_follow(const post_known_books *books, posting_view_buf *buf, const publications_channel_view *item) {
    const char *word = pub_follow_word(books->follow, item->pub_id, item->channel);
    if (word == NULL) return;
    posting_view_buf_cstr(buf, " ");
    posting_view_buf_cstr(buf, word);
}

const publications_record *post_known_sent_revision(const post_known_books *books, const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return NULL;
    return books->pubs == NULL ? NULL : post_known_own_pub(books, entry);
}

void post_known_put_what_differs(const post_known_books *books, posting_view_buf *buf,
                                 const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_book_pub *online = posting_book_online(books->content->pubs, post_id);
    posting_answer_lines_put_what_differs(buf, books->content, online->pub_id);
}

uint8_t post_known_withdrawn_for(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const publications_record *online = post_known_message_of_post(books, post_id);
    return online == NULL ? 0 : pub_follow_withdrawn_for(books->follow, online->pub_id, online->channel);
}

bool post_known_only_place_changed(const post_known_books *books, const posts_entry *entry) {
    const publications_record *sent = entry->state == EDITORIAL_POST_STALE_STATE ? post_known_own_pub(books, entry) : NULL;
    posting_content_approval found;
    if (sent == NULL || sent->state != EDITORIAL_PUB_LIVE_STATE) return false;
    if (!posting_content_approval_of(books->content, entry->post_id, &found)) return false;
    return found.lost_why == POSTING_APPROVAL_SETUP_CHANGED && found.place_moved != 0;
}

static approval_words_post words_post(const post_known_books *books, const posts_entry *entry) {
    return (approval_words_post){.content = books->content, .post_id = entry->post_id, .channel = entry->channel,
                                 .state = entry->state};
}

void post_known_put_nowhere_note(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry) {
    const approval_words_post post = words_post(books, entry);
    approval_words_put_nowhere_note(buf, &post);
}

void post_known_put_nowhere_why(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry, bool is_held) {
    const approval_words_post post = words_post(books, entry);
    if (entry->state == EDITORIAL_POST_STALE_STATE) approval_words_nowhere_again(buf, &post);
    else if (post_known_own_pub(books, entry) != NULL) approval_words_nowhere_too_late(buf, &post);
    else if (is_held) approval_words_nowhere_held(buf, &post);
    else approval_words_nowhere_step(buf, &post);
}

bool post_known_rule_refuses(const post_known_books *books, const posts_entry *entry) {
    lost_words_rule rule;
    return books->rule_check != NULL && books->rule_check(books->rule_context, entry, &rule);
}

bool post_known_moved_away(const posts_entry *entry, const live_words_case *item) {
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    return item->is_ended != 0 && item->is_moved == SENT_PLACE_MOVED && (item->is_typed | item->is_begun) == 0;
}

bool post_known_is_new_text(const posts_entry *entry, const publications_record *online) {
    if (entry->state == EDITORIAL_POST_REJECTED_STATE || entry->state == EDITORIAL_POST_WITHDRAWN_STATE) return false;
    return online != NULL && entry->revision > online->revision;
}

bool post_known_quiet_holds(const post_known_books *books, const posts_entry *entry) {
    posting_content_approval found;
    lost_words_rule rule;
    if (books->content != NULL && posting_content_approval_of(books->content, entry->post_id, &found)) {
        if (found.send_why != POSTING_APPROVAL_OK || found.pictures_why != POSTING_APPROVAL_OK) return false;
    }
    return books->rule_check == NULL || !books->rule_check(books->rule_context, entry, &rule);
}

bool post_known_put_seen_row(const post_known_books *books, posting_view_buf *buf, const publications_record *rec) {
    if (rec->state != EDITORIAL_PUB_LIVE_STATE) return false;
    if (!resolve_case_seen_not_found(books->follow, books->alerts, rec->pub_id, rec->channel)) return false;
    posting_lines_put_wait_ids(buf, rec->pub_id, rec->post_id);
    posting_lines_put_wait_head(buf, rec->revision, rec->channel, posting_view_pub_state_name(rec->state));
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "resolve");
    posting_answer_lines_put_seen_not_found(buf, true, true);
    return true;
}

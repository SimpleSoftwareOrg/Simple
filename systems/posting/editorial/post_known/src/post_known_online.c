#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_list.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"

bool post_known_change_was_not_sent(const post_known_books *books, const posting_alert_record *record) {
    const posts_entry *entry;
    const publications_record *change;
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    if (books == NULL || books->posts == NULL || books->pubs == NULL || record == NULL) return false;
    entry = posts_find(books->posts, record->post_id);
    if (entry == NULL || !publications_key(entry->post_id, entry->revision, record->channel, pub_id)) return false;
    change = publications_by_id(books->pubs, pub_id);
    return change != NULL && change->state == EDITORIAL_PUB_FAILED_STATE && change->http_status == 0;
}

const publications_record *post_known_message_of_post(const post_known_books *books,
                                                      const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_book_pub *online;
    if (books == NULL || books->content == NULL || books->pubs == NULL || post_id == NULL) return NULL;
    online = posting_book_online(books->content->pubs, post_id);
    return online == NULL ? NULL : publications_by_id(books->pubs, online->pub_id);
}

bool post_known_event_is_hidden(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    if (books == NULL || books->content == NULL || post_id == NULL) return false;
    return posting_content_approval_of(books->content, post_id, &found) &&
           found.event_why == POSTING_APPROVAL_EVENT_NOT_PUBLIC;
}

bool post_known_lost_is_moot(const post_known_books *books, const posting_alert_record *record) {
    const publications_record *pub;
    if (books == NULL || books->pubs == NULL || record == NULL) return false;
    pub = publications_by_id(books->pubs, record->subject);
    if (record->kind != POSTING_ALERT_PUB_WAIT && record->kind != POSTING_ALERT_UNKNOWN_GAVE_UP) return false;
    return pub != NULL && pub_follow_lost_is_moot(books->follow, pub);
}

bool post_known_holds_a_new_post(const post_known_books *books, const posts_entry *entry) {
    posting_content_approval found;
    if (books == NULL || books->content == NULL || entry == NULL) return false;
    if (!posting_content_approval_of(books->content, entry->post_id, &found)) return false;
    return found.older_live >= POSTING_CONTENT_LIVE_KEPT && found.edits_live == 0;
}

bool post_known_tells_a_withdrawal(uint8_t reason) {
    return (reason > EDITORIAL_FOLLOW_ALERT_CHANGED && reason < POSTING_ALERT_REASON_DELETE_REFUSED) ||
           reason == POSTING_ALERT_REASON_PLACE_MOVED || reason == POSTING_ALERT_REASON_CANNOT_DELETE;
}

bool post_known_tells_withdrawal(const post_known_books *books, const posting_alert_record *record) {
    if (books == NULL || books->follow == NULL || record == NULL) return false;
    return record->kind == POSTING_ALERT_PUB_ATTENTION &&
           pub_follow_withdrawal_stands(books->follow, record->subject, record->channel);
}

bool post_known_is_wanted_again(const post_known_books *books, const posting_alert_record *record) {
    const pub_follow_action *action;
    if (books == NULL || books->follow == NULL || record == NULL) return false;
    action = pub_follow_action_for(books->follow, record->subject, record->channel);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || !post_known_tells_a_withdrawal(record->reason)) return false;
    return action != NULL && action->wanted_again != 0;
}

bool post_known_may_keep_the_old(const post_known_books *books, const posts_entry *entry,
                                 const stand_words_step *words) {
    if (books == NULL || books->content == NULL || entry == NULL || words == NULL) return false;
    if (words->row != POST_STEP_ROW_CHANGE_REFUSED || !posting_content_by_hand(books->content, entry->channel)) {
        return false;
    }
    return posting_out_may_drop_text(books->content, entry->post_id);
}

uint32_t post_known_limit_of(const post_known_books *books) {
    return posting_missed_limit(books == NULL || books->alerts == NULL ? 0u : books->alerts->missed_limit_s);
}

bool post_known_waits_for_the_deletion(const post_known_books *books, const publications_record *record,
                                       const posts_entry *entry) {
    if (books == NULL || books->follow == NULL || record == NULL || entry == NULL) return false;
    return posting_lines_text_is_kept(entry->state) &&
           pub_follow_deletion_waits(books->follow, record->pub_id, record->channel);
}

bool post_known_is_being_sent(const post_known_books *books, const posts_entry *entry) {
    if (books == NULL || books->content == NULL || entry == NULL || posting_lines_text_is_kept(entry->state)) {
        return false;
    }
    return approval_words_is_being_sent(books->content, entry->post_id, entry->state, entry->revision);
}

bool post_known_lacks_text(const post_known_books *books, const posts_entry *entry) {
    core_str_t text;
    if (books == NULL || books->posts == NULL || entry == NULL) return false;
    text = posts_text_of(books->posts, entry->post_id);
    return !posting_utf8_says_something(text.ptr, text.len) && !posting_content_goes_bare(books->content, entry->post_id);
}

#include <string.h>

#include "systems/posting/editorial/posting_facts/posting_facts.h"

static const pub_follow_mark *mark_of(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                      uint8_t channel) {
    return facts->follow == NULL ? NULL : pub_follow_mark_for(facts->follow, pub_id, channel);
}

static bool put_gone(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    int64_t gone_utc = 0;
    if (rec->state != EDITORIAL_PUB_LIVE_STATE || facts->marks == NULL) return false;
    if (!pub_marks_gone_utc(facts->marks, rec->pub_id, rec->channel, &gone_utc)) return false;
    posting_view_buf_cstr(buf, "gone, the message is no longer on the channel");
    return true;
}

static bool is_typed(const posting_view_facts *facts, const publications_record *rec) {
    return facts->follow != NULL && pub_follow_number_is_typed(facts->follow, facts->pubs, rec);
}

static bool message_is_there(const posting_view_facts *facts, const publications_record *rec) {
    if (rec->state != EDITORIAL_PUB_LIVE_STATE || mark_of(facts, rec->pub_id, rec->channel) != NULL) return false;
    if (facts->marks == NULL || is_typed(facts, rec)) return true;
    return !pub_marks_gone_utc(facts->marks, rec->pub_id, rec->channel, NULL);
}

static const char *left_by_hand(const posting_view_facts *facts, const publications_record *rec) {
    if (!is_typed(facts, rec)) return ", the message is still on the channel";
    return ", the message is still on the channel: delete it there by hand, then call withdraw again";
}

static const char *left_of_post(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t total = publications_count(facts->pubs);
    const char *words = "";
    for (uint32_t index = 0; index < total; index++) {
        const publications_record *rec = publications_at(facts->pubs, index);
        if (rec == NULL || memcmp(rec->post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (!message_is_there(facts, rec)) continue;
        if (!pub_follow_deletion_lost(facts->follow, rec->pub_id, rec->channel)) return left_by_hand(facts, rec);
        words = ", it is not known whether the message is still on the channel";
    }
    return words;
}

static const publications_record *sent_revision(const posting_view_facts *facts, const posts_entry *entry) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return NULL;
    if (facts->pubs == NULL || !posting_view_facts_pub_id(entry, pub_id)) return NULL;
    return publications_by_id(facts->pubs, pub_id);
}

const char *posting_view_pub_word(const posting_view_facts *facts, const publications_channel_view *item) {
    const pub_follow_mark *mark = mark_of(facts, item->pub_id, item->channel);
    if (mark != NULL && mark->state == PUB_FOLLOW_MARK_WITHDRAWN) return "withdrawn";
    return posting_view_pub_state_name(item->state);
}

void posting_view_put_post_state(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *rec = sent_revision(facts, entry);
    if (posting_view_missed(facts, entry) != NULL) {
        posting_view_buf_cstr(buf, "missed");
        return;
    }
    if (rec != NULL) {
        if (put_gone(buf, facts, rec) || posting_view_append_stopped(buf, facts, rec->pub_id)) return;
        posting_view_buf_cstr(buf, posting_view_pub_state_name(rec->state));
        return;
    }
    posting_view_buf_cstr(buf, posting_view_post_state_name(entry->state));
    if (entry->state != EDITORIAL_POST_WITHDRAWN_STATE || facts->pubs == NULL) return;
    posting_view_buf_cstr(buf, left_of_post(facts, entry->post_id));
}

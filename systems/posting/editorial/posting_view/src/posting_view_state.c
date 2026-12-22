#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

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

static bool message_is_there(const posting_view_facts *facts, const publications_record *rec) {
    if (rec->state != EDITORIAL_PUB_LIVE_STATE || mark_of(facts, rec->pub_id, rec->channel) != NULL) return false;
    return facts->marks == NULL || !pub_marks_gone_utc(facts->marks, rec->pub_id, rec->channel, NULL);
}

static bool message_of_post_is_there(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t total = publications_count(facts->pubs);
    for (uint32_t index = 0; index < total; index++) {
        const publications_record *rec = publications_at(facts->pubs, index);
        if (rec == NULL || memcmp(rec->post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (message_is_there(facts, rec)) return true;
    }
    return false;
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
    if (message_of_post_is_there(facts, entry->post_id)) {
        posting_view_buf_cstr(buf, ", the message is still on the channel");
    }
}

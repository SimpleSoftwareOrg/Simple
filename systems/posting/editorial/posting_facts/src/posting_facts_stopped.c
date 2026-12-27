#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

bool posting_view_pub_stopped(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *rec = publications_by_id(facts->pubs, pub_id);
    if (rec == NULL || !post_known_still_wanted(&books, rec)) return false;
    return post_known_stop_of_pub(&books, rec) != NULL || posting_facts_held_send(facts, rec) != CHANGE_HELD_NOT;
}

uint8_t posting_view_held_group(const posting_view_facts *facts, const publications_record *rec) {
    change_held_why why = posting_facts_held_deletion(facts, rec);
    if (why == CHANGE_HELD_NOT && !posting_view_pub_stopped(facts, rec->pub_id)) return POSTING_VIEW_GROUP_NONE;
    if (why == CHANGE_HELD_NOT) why = posting_facts_held_send(facts, rec);
    if (why == CHANGE_HELD_DISABLED) return POSTING_VIEW_GROUP_DISABLED;
    return why == CHANGE_HELD_PAUSED || why == CHANGE_HELD_QUEUED ? POSTING_VIEW_GROUP_PAUSED : POSTING_VIEW_GROUP_STOPPED;
}

bool posting_facts_put_unsent_why(posting_view_buf *buf, const posting_view_facts *facts,
                                  const publications_record *rec, const char *label) {
    const post_known_books books = posting_facts_books(facts);
    if (rec == NULL || rec->state != EDITORIAL_PUB_FAILED_STATE || rec->mode != EDITORIAL_MODE_API) return false;
    if (publications_text(facts->pubs, rec).len == 0) return false;
    if (label != NULL) posting_view_buf_cstr(buf, label);
    else posting_view_buf_part(buf, POSTING_PART_REASON, " reason=");
    post_known_put_failed_why(&books, buf, rec);
    return true;
}

bool posting_view_append_stopped(posting_view_buf *buf, const posting_view_facts *facts,
                                 const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *rec = publications_by_id(facts->pubs, pub_id);
    const posting_alert_record *stop = post_known_stop_of_pub(&books, rec);
    const change_held_why why = posting_facts_held_send(facts, rec);
    if (stop == NULL && why == CHANGE_HELD_NOT) return posting_facts_put_unsent_why(buf, facts, rec, "failed, ");
    if (!post_known_still_wanted(&books, rec)) {
        posting_view_buf_cstr(buf, "never sent, the post was withdrawn or changed");
        return true;
    }
    if (stop == NULL || why == CHANGE_HELD_DISABLED || why == CHANGE_HELD_QUEUED) {
        posting_view_buf_cstr(buf, "waits, ");
        posting_view_buf_cstr(buf, change_held_words(why));
        return true;
    }
    posting_view_buf_cstr(buf, "waiting, the channel is stopped: ");
    posting_alerts_put_reason(buf, stop);
    return true;
}

#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

static const posting_alert_record *stop_of_pub(const posting_view_facts *facts, const publications_record *rec) {
    if (rec == NULL || rec->mode != EDITORIAL_MODE_API) return NULL;
    if (rec->state != EDITORIAL_PUB_DUE_STATE && rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE) return NULL;
    return facts->alerts == NULL ? NULL : posting_alerts_stop_of(facts->alerts, rec->channel);
}

static bool still_wanted(const posting_view_facts *facts, const publications_record *rec) {
    const posts_entry *entry = posts_find(facts->posts, rec->post_id);
    if (entry == NULL || entry->revision != rec->revision) return false;
    return entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
}

bool posting_view_pub_stopped(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *rec = publications_by_id(facts->pubs, pub_id);
    if (rec == NULL || !still_wanted(facts, rec)) return false;
    return stop_of_pub(facts, rec) != NULL || posting_facts_held_send(facts, rec) != CHANGE_HELD_NOT;
}

uint8_t posting_view_held_group(const posting_view_facts *facts, const publications_record *rec) {
    change_held_why why = posting_facts_held_deletion(facts, rec);
    if (why == CHANGE_HELD_NOT && !posting_view_pub_stopped(facts, rec->pub_id)) return POSTING_VIEW_GROUP_NONE;
    if (why == CHANGE_HELD_NOT) why = posting_facts_held_send(facts, rec);
    if (why == CHANGE_HELD_DISABLED) return POSTING_VIEW_GROUP_DISABLED;
    return why == CHANGE_HELD_PAUSED || why == CHANGE_HELD_QUEUED ? POSTING_VIEW_GROUP_PAUSED : POSTING_VIEW_GROUP_STOPPED;
}

void posting_view_put_failed_why(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    failed_words_case item = {.told = publications_text(facts->pubs, rec), .http_status = rec->http_status, .actor = rec->actor,
                              .held_why = posting_content_held_why(facts->content, rec->pub_id)};
    failed_words_why(buf, &item);
}

bool posting_facts_put_unsent_why(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec,
                                  const char *label) {
    if (rec == NULL || rec->state != EDITORIAL_PUB_FAILED_STATE || rec->mode != EDITORIAL_MODE_API) return false;
    if (publications_text(facts->pubs, rec).len == 0) return false;
    posting_view_buf_cstr(buf, label);
    posting_view_put_failed_why(buf, facts, rec);
    return true;
}

bool posting_facts_put_unsent_part(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec,
                                   posting_part part) {
    if (rec == NULL || rec->state != EDITORIAL_PUB_FAILED_STATE || rec->mode != EDITORIAL_MODE_API) return false;
    if (publications_text(facts->pubs, rec).len == 0) return false;
    posting_view_buf_part(buf, part, " reason=");
    posting_view_put_failed_why(buf, facts, rec);
    return true;
}

bool posting_view_append_stopped(posting_view_buf *buf, const posting_view_facts *facts,
                                 const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *rec = publications_by_id(facts->pubs, pub_id);
    const posting_alert_record *stop = stop_of_pub(facts, rec);
    const change_held_why why = posting_facts_held_send(facts, rec);
    if (stop == NULL && why == CHANGE_HELD_NOT) return posting_facts_put_unsent_why(buf, facts, rec, "failed, ");
    if (!still_wanted(facts, rec)) {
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

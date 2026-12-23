#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static const posting_alert_record *stop_of_channel(const posting_view_facts *facts, uint8_t channel) {
    if (facts->alerts == NULL) return NULL;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        if (record->active == 0 || posting_alerts_stop_kind(record->kind) != POSTING_ALERT_CHANNEL_HALTED) continue;
        if (record->channel == channel) return record;
    }
    return NULL;
}

static const posting_alert_record *stop_of_pub(const posting_view_facts *facts, const publications_record *rec) {
    if (rec == NULL || rec->mode != EDITORIAL_MODE_API) return NULL;
    if (rec->state != EDITORIAL_PUB_DUE_STATE && rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE) return NULL;
    return stop_of_channel(facts, rec->channel);
}

static bool switched_off(const posting_view_facts *facts, const publications_record *rec) {
    if (facts->alerts == NULL || rec == NULL || rec->mode != EDITORIAL_MODE_API) return false;
    return rec->state == EDITORIAL_PUB_DUE_STATE && posting_alerts_switched_off(facts->alerts, rec->channel);
}

static bool still_wanted(const posting_view_facts *facts, const publications_record *rec) {
    const posts_entry *entry = posts_find(facts->posts, rec->post_id);
    if (entry == NULL || entry->revision != rec->revision) return false;
    return entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
}

bool posting_view_pub_stopped(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *rec = publications_by_id(facts->pubs, pub_id);
    return (stop_of_pub(facts, rec) != NULL || switched_off(facts, rec)) && still_wanted(facts, rec);
}

void posting_view_put_failed_why(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    failed_words_case item = {.told = publications_text(facts->pubs, rec), .http_status = rec->http_status, .actor = rec->actor};
    failed_words_why(buf, &item);
}

static bool append_refused_words(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    if (rec == NULL || rec->state != EDITORIAL_PUB_FAILED_STATE || rec->mode != EDITORIAL_MODE_API) return false;
    if (publications_text(facts->pubs, rec).len == 0) return false;
    posting_view_buf_cstr(buf, "failed, ");
    posting_view_put_failed_why(buf, facts, rec);
    return true;
}

bool posting_view_append_stopped(posting_view_buf *buf, const posting_view_facts *facts,
                                 const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *rec = publications_by_id(facts->pubs, pub_id);
    const posting_alert_record *stop = stop_of_pub(facts, rec);
    if (stop == NULL && !switched_off(facts, rec)) return append_refused_words(buf, facts, rec);
    if (!still_wanted(facts, rec)) {
        posting_view_buf_cstr(buf, "never sent, the post was withdrawn or changed");
        return true;
    }
    if (stop == NULL) {
        posting_view_buf_cstr(buf, "waits, the channel is switched off");
        return true;
    }
    posting_view_buf_cstr(buf, "waiting, the channel is stopped: ");
    posting_alerts_put_reason(buf, stop);
    return true;
}

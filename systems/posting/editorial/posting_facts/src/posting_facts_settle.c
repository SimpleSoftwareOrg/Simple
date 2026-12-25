#include <string.h>

#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

static bool is_looked_for(const publications_record *pub) {
    return pub->state == EDITORIAL_PUB_UNKNOWN_STATE && pub->mode == EDITORIAL_MODE_API;
}

static void put_looking(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *pub) {
    const int64_t until_utc = posting_view_utc(pub->changed_us) + RESOLVE_WORDS_LOOKS_S;
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "show");
    posting_view_buf_part_id(buf, POSTING_PART_OTHER, " post_id=", pub->post_id);
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=",
                               pub->due_utc == 0 ? "nothing yet: Simple is still looking whether the new text is online"
                                                 : "nothing yet: Simple is still looking whether the post is online");
    if (until_utc > facts->now_utc) (void)posting_names_append_time(buf, facts, until_utc, ", until about ");
}

static bool has_own_alert(const posting_alerts_state *alerts, const publications_record *pub) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active == 0 || memcmp(record->subject, pub->pub_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (record->kind == POSTING_ALERT_PUB_WAIT || record->kind == POSTING_ALERT_UNKNOWN_GAVE_UP) return true;
    }
    return false;
}

static bool is_undecided(const publications_record *pub) {
    if (pub->state == EDITORIAL_PUB_DUE_STATE || pub->state == EDITORIAL_PUB_IN_FLIGHT_STATE) return true;
    return publications_unclear(pub);
}

static const publications_record *undecided_of(const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *pub = NULL;
    if (record->kind != POSTING_ALERT_UNKNOWN_GAVE_UP || facts->pubs == NULL) return NULL;
    pub = publications_by_id(facts->pubs, record->subject);
    return pub != NULL && is_undecided(pub) ? pub : NULL;
}

bool posting_facts_put_answer_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *pub = undecided_of(facts, record);
    if (pub == NULL) return false;
    posting_view_buf_cstr(buf, "the channel's answer was lost; ");
    posting_view_buf_cstr(buf, pub->due_utc == 0 ? "the new text may be online" : "the post may be online");
    return true;
}

bool posting_facts_put_answer_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *pub = undecided_of(facts, record);
    if (pub == NULL) return false;
    if (pub->state == EDITORIAL_PUB_WAITS_PERSON_STATE) {
        posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "resolve");
        posting_view_buf_part_id(buf, POSTING_PART_PUB, " pub_id=", pub->pub_id);
        return true;
    }
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "show");
    posting_view_buf_part_id(buf, POSTING_PART_OTHER, " post_id=", record->post_id);
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=", "nothing yet: wait a minute, then call alerts again; it then names resolve to settle this");
    return true;
}

const char *posting_facts_unclear_words(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint8_t *unclear = posting_content_unclear_pub(facts->content, post_id, 0u);
    const publications_record *pub = unclear == NULL || facts->pubs == NULL ? NULL : publications_by_id(facts->pubs, unclear);
    if (unclear == NULL) return NULL;
    return missed_words_unclear(pub != NULL && is_looked_for(pub));
}

bool posting_facts_put_settle_first(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record,
                                    const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *pub = pub_id == NULL ? NULL : publications_by_id(facts->pubs, pub_id);
    if (pub == NULL || !pub_follow_is_unclear(facts->follow, pub)) return false;
    if (is_looked_for(pub)) {
        put_looking(buf, facts, pub);
        return true;
    }
    if (record->kind != POSTING_ALERT_APPROVAL_LOST || !has_own_alert(facts->alerts, pub)) return false;
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "show");
    posting_view_buf_part_id(buf, POSTING_PART_OTHER, " post_id=", record->post_id);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_id(buf, "first settle whether the post is online: see the alert with pub_id=", pub->pub_id);
    return true;
}

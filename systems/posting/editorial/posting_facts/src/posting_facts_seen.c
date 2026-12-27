#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

enum { POSTING_FACTS_SEEN_ROWS = 5 };

bool posting_facts_is_watched(const posting_view_facts *facts, uint8_t channel) {
    posting_content_channel found;
    return posting_content_channel_of(facts->content, channel, &found) && posting_lines_has_looks(&found) && found.desc.enabled != 0u;
}

static bool looks_at(const posting_view_facts *facts, uint8_t channel, posting_content_channel *found) {
    return posting_content_channel_of(facts->content, channel, found) && posting_lines_has_looks(found);
}

static bool is_past(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_entry *entry = posts_find(facts->posts, post_id);
    if (entry == NULL) return false;
    return entry->state == EDITORIAL_POST_WITHDRAWN_STATE || posting_names_phase(facts, entry) == POSTING_PHASE_OVER;
}

static bool is_live_still(const posting_view_facts *facts, const publications_record *rec) {
    if (rec == NULL || rec->state != EDITORIAL_PUB_LIVE_STATE) return false;
    if (facts->follow != NULL && pub_follow_mark_for(facts->follow, rec->pub_id, rec->channel) != NULL) return false;
    return !is_past(facts, rec->post_id);
}

static bool is_seen_by_person(const posting_view_facts *facts, const publications_record *rec) {
    return is_live_still(facts, rec) && pub_marks_seen(facts->marks, rec->pub_id, rec->channel) != NULL;
}

static bool is_unseen(const posting_view_facts *facts, const publications_record *rec) {
    if (!is_live_still(facts, rec) || rec->confirmed != 0u || is_seen_by_person(facts, rec)) return false;
    return !pub_marks_gone_utc(facts->marks, rec->pub_id, rec->channel, NULL);
}

void posting_facts_put_seen(posting_view_buf *buf, const posting_view_facts *facts, const publications_channel_view *item) {
    const publications_record *rec = publications_by_id(facts->pubs, item->pub_id);
    posting_content_channel found;
    if (!looks_at(facts, item->channel, &found)) return;
    posting_answer_lines_put_seen(buf, item->confirmed, is_unseen(facts, rec), found.desc.service == CHANNELS_SERVICE_BUSINESS);
    if (!is_seen_by_person(facts, rec)) return;
    posting_view_buf_cstr(buf, " note=");
    (void)pub_marks_put_seen(buf, facts->marks, facts->content, rec);
}

static uint32_t put_person_rows(posting_view_buf *buf, const posting_view_facts *facts) {
    uint32_t total = 0;
    for (uint32_t index = 0; index < publications_count(facts->pubs); index++) {
        const publications_record *rec = publications_at(facts->pubs, index);
        if (!is_seen_by_person(facts, rec)) continue;
        total += 1u;
        if (total > POSTING_FACTS_SEEN_ROWS) continue;
        posting_answer_lines_put_seen_post(buf, rec->post_id, rec->channel);
        (void)pub_marks_put_seen(buf, facts->marks, facts->content, rec);
        posting_view_buf_cstr(buf, "\n");
    }
    return total;
}

void posting_facts_put_unseen(posting_view_buf *buf, const posting_view_facts *facts) {
    uint32_t total = 0;
    uint32_t reviewed = 0;
    for (uint32_t index = 0; index < publications_count(facts->pubs); index++) {
        const publications_record *rec = publications_at(facts->pubs, index);
        posting_content_channel found;
        if (!is_unseen(facts, rec) || !looks_at(facts, rec->channel, &found)) continue;
        total += 1u;
        if (found.desc.service == CHANNELS_SERVICE_BUSINESS) reviewed += 1u;
    }
    posting_answer_lines_put_unseen(buf, total, reviewed);
    posting_answer_lines_put_seen_more(buf, put_person_rows(buf, facts), POSTING_FACTS_SEEN_ROWS);
}

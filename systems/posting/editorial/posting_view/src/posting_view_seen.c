#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static bool has_looks(const posting_content_channel *channel) {
    if (channel->has_desc == 0u || channel->desc.mode != EDITORIAL_MODE_API) return false;
    if (channel->desc.outcome_class != EDITORIAL_CLASS_LISTING) return false;
    return channel->desc.service >= 1u && channel->desc.service <= EDITORIAL_SERVICES_MAX;
}

bool posting_view_is_watched(const posting_view_facts *facts, uint8_t channel) {
    posting_content_channel found;
    return posting_content_channel_of(facts->content, channel, &found) && has_looks(&found) && found.desc.enabled != 0u;
}

static bool looks_at(const posting_view_facts *facts, uint8_t channel, posting_content_channel *found) {
    return posting_content_channel_of(facts->content, channel, found) && has_looks(found);
}

static bool is_past(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_entry *entry = posts_find(facts->posts, post_id);
    if (entry == NULL) return false;
    return entry->state == EDITORIAL_POST_WITHDRAWN_STATE || posting_names_phase(facts, entry) == POSTING_PHASE_OVER;
}

static bool is_unseen(const posting_view_facts *facts, const publications_record *rec) {
    if (rec == NULL || rec->state != EDITORIAL_PUB_LIVE_STATE || rec->confirmed != 0u) return false;
    if (facts->follow != NULL && pub_follow_mark_for(facts->follow, rec->pub_id, rec->channel) != NULL) return false;
    if (facts->marks != NULL && pub_marks_gone_utc(facts->marks, rec->pub_id, rec->channel, NULL)) return false;
    return !is_past(facts, rec->post_id);
}

void posting_view_put_seen(posting_view_buf *buf, const posting_view_facts *facts, const publications_channel_view *item) {
    posting_content_channel found;
    if (!looks_at(facts, item->channel, &found)) return;
    posting_view_buf_cstr(buf, " confirmed=");
    posting_view_buf_u64(buf, item->confirmed);
    if (!is_unseen(facts, publications_by_id(facts->pubs, item->pub_id))) return;
    posting_view_buf_cstr(buf, found.desc.service == CHANNELS_SERVICE_BUSINESS ? " note=in review by Google, not yet seen online"
                                                                                : " note=not yet seen online, look there");
}

void posting_view_put_unseen(posting_view_buf *buf, const posting_view_facts *facts) {
    uint32_t total = 0;
    uint32_t reviewed = 0;
    for (uint32_t index = 0; index < publications_count(facts->pubs); index++) {
        const publications_record *rec = publications_at(facts->pubs, index);
        posting_content_channel found;
        if (!is_unseen(facts, rec) || !looks_at(facts, rec->channel, &found)) continue;
        total += 1u;
        if (found.desc.service == CHANNELS_SERVICE_BUSINESS) reviewed += 1u;
    }
    if (total == 0u) return;
    posting_view_buf_cstr(buf, "not_seen_online count=");
    posting_view_buf_u64(buf, total);
    posting_view_buf_cstr(buf, " in_review_by_google=");
    posting_view_buf_u64(buf, reviewed);
    posting_view_buf_cstr(buf, " action=none (live, but no look has seen them online yet; show and where say which)\n");
}

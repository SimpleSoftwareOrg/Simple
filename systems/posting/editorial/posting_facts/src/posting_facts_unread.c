#include "lib/base/core/narrow.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"

uint8_t posting_facts_send_gate(const posting_view_facts *facts, uint8_t channel) {
    uint8_t gate = 0u;
    const publications_channel *pub_chan;
    if (facts->pubs == NULL || channel == 0u || channel > EDITORIAL_CHANNELS_MAX) return 0u;
    const goes_out_facts goes = {
        .content = facts->content,
        .held = {.alerts = facts->alerts, .channels = facts->pubs->channels, .now_utc = facts->now_utc}
    };
    pub_chan = posting_pub_channel_of(facts->pubs->channels, channel);
    if (pub_chan != NULL && pub_chan->enabled == 0u) gate |= POSTING_SHUT_DISABLED;
    if (facts->alerts != NULL && posting_alerts_switched_off(facts->alerts, channel)) gate |= POSTING_SHUT_OFF;
    if (facts->content != NULL && goes_out_key_of(&goes, channel) == GOES_OUT_KEY_MISSING) gate |= POSTING_SHUT_NO_KEY;
    return gate;
}

static bool is_planned_without_another_step(const posting_view_facts *facts, const posts_entry *entry) {
    week_batch_counts counts;
    if (entry->state == EDITORIAL_POST_SCHEDULED_STATE) return true;
    return posting_view_facts_post_held(facts, entry, &counts);
}

static bool leaves_when_opened(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *rec = post_known_own_pub(&books, entry);
    const goes_out_facts goes = {.content = facts->content, .rules = facts->rules, .refuses = rules_refuse_text,
                                 .held = {.alerts = facts->alerts, .channels = facts->pubs->channels, .now_utc = facts->now_utc}};
    const goes_out_plan plan = {.post_id = entry->post_id, .due_utc = entry->due_utc, .channel = entry->channel};
    if (goes_out_is_change(&goes, &plan)) return goes_out_when_open(&goes, &plan) == GOES_OUT_BY_ITSELF;
    if (!is_planned_without_another_step(facts, entry) || posting_facts_is_online(facts, entry->post_id)) return false;
    if (rec != NULL && rec->state == EDITORIAL_PUB_FAILED_STATE) return false;
    if (entry->due_utc != 0 && posting_missed_is_late(entry->due_utc, facts->now_utc, facts->alerts->missed_limit_s)) return false;
    return goes_out_when_open(&goes, &plan) == GOES_OUT_BY_ITSELF;
}

static bool is_unread(const posting_view_facts *facts, const posts_entry *entry, uint8_t channel) {
    if (entry->channel != channel || !posting_alerts_is_open(facts->alerts, POSTING_ALERT_WEEK_CHANGED, entry->post_id)) return false;
    return week_watch_changed_after_yes(&facts->alerts->week, entry->post_id, facts->now_utc) && leaves_when_opened(facts, entry);
}

static bool can_be_asked(const posting_view_facts *facts) {
    return facts->alerts != NULL && facts->content != NULL && facts->posts != NULL && facts->pubs != NULL;
}

static const posts_entry *first_unread(const posting_view_facts *facts, uint8_t channel, uint32_t *out_found) {
    const posts_entry *first = NULL;
    for (uint32_t slot = 0; slot < facts->posts->count && slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        if (!is_unread(facts, entry, channel)) continue;
        *out_found += 1u;
        if (first == NULL || entry->due_utc < first->due_utc) first = entry;
    }
    return first;
}

void posting_facts_mark_unread(posting_view_buf *buf, const posting_view_facts *facts, uint8_t channel) {
    uint32_t found = 0u;
    posting_view_buf_drop_unread(buf);
    const bool is_stopped = facts->alerts != NULL && posting_alerts_stop_of(facts->alerts, channel) != NULL;
    if ((buf->shut == 0u && !is_stopped) || !can_be_asked(facts)) return;
    const posts_entry *first = first_unread(facts, channel, &found);
    if (first == NULL) return;
    posting_view_buf_keep_unread(buf, first->post_id, core_at_most_u8(found - 1u, UINT8_MAX),
                                 posting_facts_is_online(facts, first->post_id));
    if (is_stopped) buf->shut |= POSTING_SHUT_STOPPED;
}

#include <string.h>

#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_watch/src/posting_watch_internal.h"

void posting_watch_put_held_back_alert(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    posting_view_buf_id(buf, "alert kind=held_back subject=", entry->post_id);
    posting_view_buf_cstr(buf, " severity=person");
    posting_facts_put_held_back(buf, facts, entry);
}

static bool posting_watch_names_it(const posting_alert_record *record, const publications_record *rec) {
    if (record->kind != POSTING_ALERT_CHANNEL_HALTED) return memcmp(record->subject, rec->pub_id, EDITORIAL_ID_BYTES) == 0;
    return record->channel == rec->channel && memcmp(record->post_id, rec->post_id, EDITORIAL_ID_BYTES) == 0;
}

static bool posting_watch_has_alert(const posting_view_facts *facts, const publications_record *rec) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        if (record->active != 0 && posting_watch_names_it(record, rec)) return posting_rows_alert_shown(facts, record);
    }
    return false;
}

bool posting_watch_is_leaving(const posting_view_facts *facts, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    if (post_known_held_deletion(&books, rec, facts->now_utc) == CHANGE_HELD_NOT) return false;
    return posts_find(facts->posts, rec->post_id) != NULL && !posting_watch_has_alert(facts, rec);
}

bool posting_watch_leaving_asks_nothing(const posting_view_facts *facts, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    const change_held_why why = post_known_held_deletion(&books, rec, facts->now_utc);
    const bool goes_alone = pub_follow_deletion_hold(facts->pubs, facts->content, rec) == PUB_FOLLOW_HOLD_NONE;
    return why == CHANGE_HELD_PAUSED && goes_alone;
}

void posting_watch_put_leaving_alert(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    const posts_entry *entry = posts_find(facts->posts, rec->post_id);
    const pub_follow_action *action = pub_follow_action_for(facts->follow, rec->pub_id, rec->channel);
    const change_held_why why = post_known_held_deletion(&books, rec, facts->now_utc);
    const bool goes_alone = pub_follow_deletion_hold(facts->pubs, facts->content, rec) == PUB_FOLLOW_HOLD_NONE;
    const bool asks_nothing = posting_watch_leaving_asks_nothing(facts, rec);
    posting_answer_lines_leaving info = {
        .pub_id = rec->pub_id,
        .event_id = entry == NULL ? NULL : entry->event_id,
        .changed_us = action == NULL ? 0 : action->changed_us,
        .channel = rec->channel,
        .why = why,
        .asks_nothing = asks_nothing ? 1u : 0u,
        .goes_alone = goes_alone ? 1u : 0u,
    };
    posting_answer_lines_put_leaving_alert(buf, &info);
    posting_facts_put_name_tail(buf, facts, entry);
}

bool posting_watch_alerts_nowhere(const posting_view_facts *facts, const posts_entry *entry) {
    if (posting_facts_goes_nowhere(facts, entry)) return true;
    if (facts->alerts == NULL || posting_alerts_lost_of(facts->alerts, entry->post_id) != NULL) return false;
    return posting_facts_lost_its_place(facts, entry);
}

void posting_watch_put_nowhere_alert(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    int64_t due_utc = 0;
    posting_view_buf_id(buf, "alert kind=no_destination subject=", entry->post_id);
    posting_view_buf_cstr(buf, " severity=person");
    if (facts->schedule != NULL && schedule_due_utc(facts->schedule, entry->post_id, &due_utc)) {
        (void)posting_names_append_time(buf, facts, due_utc, " planned=");
    }
    posting_facts_put_nowhere_row(buf, facts, entry);
}

const uint8_t *posting_watch_event_of(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    return entry == NULL ? NULL : entry->event_id;
}

bool posting_watch_is_watched(const posting_view_facts *facts, uint8_t channel) {
    posting_content_channel found;
    return posting_content_channel_of(facts->content, channel, &found) && posting_lines_has_looks(&found) && found.desc.enabled != 0u;
}

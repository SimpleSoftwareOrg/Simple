#include <string.h>

#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

static const char STILL_ONLINE[] = "the message is still online, its deletion waits: ";

static change_held_facts held_facts(const posting_view_facts *facts) {
    return (change_held_facts){.alerts = facts->alerts, .follow = facts->follow, .channels = facts->pubs->channels, .now_utc = facts->now_utc};
}

change_held_why posting_facts_held_deletion(const posting_view_facts *facts, const publications_record *rec) {
    const change_held_facts held = held_facts(facts);
    if (rec == NULL || rec->state != EDITORIAL_PUB_LIVE_STATE) return CHANGE_HELD_NOT;
    return change_held_of(&held, rec->pub_id, rec->channel, EDITORIAL_FOLLOW_OP_DELETE);
}

change_held_why posting_facts_held_edit(const posting_view_facts *facts, const publications_record *rec) {
    const change_held_facts held = held_facts(facts);
    if (rec == NULL || rec->due_utc != 0 || rec->mode != EDITORIAL_MODE_API) return CHANGE_HELD_NOT;
    if (rec->state != EDITORIAL_PUB_DUE_STATE && rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE) return CHANGE_HELD_NOT;
    return change_held_of(&held, rec->pub_id, rec->channel, EDITORIAL_FOLLOW_OP_EDIT);
}

static change_held_why held_call(const posting_view_facts *facts, const publications_record *rec, change_held_why why) {
    const uint32_t slot = facts->content == NULL ? POSTING_BOOK_PUBS : posting_book_find_pub(facts->content->pubs, rec->pub_id);
    if (slot >= POSTING_BOOK_PUBS || facts->content->pubs[slot].sent.has_left != 0) return CHANGE_HELD_NOT;
    return facts->content->pubs[slot].sent.is_under_way != 0 ? CHANGE_HELD_QUEUED : why;
}

static change_held_why held_send(const posting_view_facts *facts, const publications_record *rec) {
    const change_held_facts held = held_facts(facts);
    const change_held_why why = change_held_by_channel(&held, rec->channel);
    if (rec->state == EDITORIAL_PUB_DUE_STATE) return why;
    if (rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE || rec->due_utc == 0) return CHANGE_HELD_NOT;
    return held_call(facts, rec, why);
}

change_held_why posting_facts_held_send(const posting_view_facts *facts, const publications_record *rec) {
    const change_held_why why = posting_facts_held_edit(facts, rec);
    if (rec == NULL || rec->mode != EDITORIAL_MODE_API) return CHANGE_HELD_NOT;
    return why == CHANGE_HELD_NOT ? held_send(facts, rec) : why;
}

static bool names_it(const posting_alert_record *record, const publications_record *rec) {
    if (record->kind != POSTING_ALERT_CHANNEL_HALTED) return memcmp(record->subject, rec->pub_id, EDITORIAL_ID_BYTES) == 0;
    return record->channel == rec->channel && memcmp(record->post_id, rec->post_id, EDITORIAL_ID_BYTES) == 0;
}

static bool has_alert(const posting_view_facts *facts, const publications_record *rec) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        if (record->active != 0 && names_it(record, rec)) return posting_rows_alert_shown(facts, record);
    }
    return false;
}

bool posting_facts_is_leaving(const posting_view_facts *facts, const publications_record *rec) {
    if (posting_facts_held_deletion(facts, rec) == CHANGE_HELD_NOT) return false;
    return posts_find(facts->posts, rec->post_id) != NULL && !has_alert(facts, rec);
}

static bool goes_by_itself(const posting_view_facts *facts, const publications_record *rec) {
    return pub_follow_deletion_hold(facts->pubs, facts->content, rec) == PUB_FOLLOW_HOLD_NONE;
}

static bool asks_for_nothing(const posting_view_facts *facts, const publications_record *rec) {
    return posting_facts_held_deletion(facts, rec) == CHANGE_HELD_PAUSED && goes_by_itself(facts, rec);
}

bool posting_facts_deletion_needs_person(const posting_view_facts *facts, const publications_record *rec) {
    return posting_facts_held_deletion(facts, rec) != CHANGE_HELD_NOT && !asks_for_nothing(facts, rec);
}

static void put_leaving_step(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    if (asks_for_nothing(facts, rec)) {
        posting_view_buf_cstr(buf, " action=none do=nothing: Simple deletes it by itself after the pause; if it cannot wait, delete it there by hand");
        return;
    }
    posting_view_buf_id(buf, " action=resolve pub_id=", rec->pub_id);
    posting_view_buf_cstr(buf, " do=delete it there by hand, then call resolve with outcome not_online");
    if (!goes_by_itself(facts, rec)) return;
    posting_view_buf_cstr(buf, "; or let the channel run again: then Simple deletes it by itself, and all that waits goes out too");
}

void posting_facts_put_leaving_wait(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    posting_view_buf_cstr(buf, STILL_ONLINE);
    posting_view_buf_cstr(buf, change_held_words(posting_facts_held_deletion(facts, rec)));
    put_leaving_step(buf, facts, rec);
}

void posting_view_put_leaving_alert(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    const posts_entry *entry = posts_find(facts->posts, rec->post_id);
    const pub_follow_action *action = pub_follow_action_for(facts->follow, rec->pub_id, rec->channel);
    const change_held_why why = posting_facts_held_deletion(facts, rec);
    posting_alert_record row = {.kind = POSTING_ALERT_PUB_ATTENTION, .channel = rec->channel, .active = 1u, .count = 1u};
    row.first_us = action == NULL ? 0 : action->changed_us;
    row.last_us = row.first_us;
    posting_view_buf_id(buf, "alert kind=pub_attention subject=", rec->pub_id);
    posting_alerts_put_place(buf, &row, entry == NULL ? NULL : entry->event_id);
    posting_view_buf_cstr(buf, asks_for_nothing(facts, rec) ? " severity=info" : " severity=person");
    posting_view_buf_cstr(buf, " reason=the post was withdrawn; ");
    posting_view_buf_cstr(buf, STILL_ONLINE);
    posting_view_buf_cstr(buf, change_held_words(why));
    posting_alerts_put_times(buf, &row);
    put_leaving_step(buf, facts, rec);
    posting_names_append_tail(buf, facts, entry, " channel_name=");
    posting_view_buf_raw(buf, "\n", 1u);
}

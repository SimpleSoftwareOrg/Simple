#include "systems/posting/editorial/resolve_case/resolve_case.h"

#include <string.h>

#include "systems/posting/editorial/sent_place/sent_place.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

uint8_t resolve_case_next_step(const posts_entry *entry) {
    if (entry->state == EDITORIAL_POST_DRAFT) return RESOLVE_WORDS_NEXT_APPROVE;
    return entry->state == EDITORIAL_POST_STALE_STATE ? RESOLVE_WORDS_NEXT_EDIT : RESOLVE_WORDS_NEXT_NONE;
}

resolve_words_no resolve_case_no_second_send(const resolve_words_case *words, uint8_t mode) {
    if (words->is_edit != 0) return RESOLVE_WORDS_NO_EDIT_AGAIN;
    if (mode != EDITORIAL_MODE_API) return RESOLVE_WORDS_NO_DESK_AGAIN;
    if (words->is_withdrawn != 0) return RESOLVE_WORDS_NO_WITHDRAWN;
    return words->is_newer != 0 ? RESOLVE_WORDS_NO_NEWER : RESOLVE_WORDS_NO_CLEAR;
}

uint8_t resolve_case_channel(const posting_content_state *content, const publications_record *record, resolve_words_case *words) {
    posting_content_channel channel;
    words->is_by_hand = posting_content_by_hand(content, record->channel) ? 1u : 0u;
    if (!posting_content_channel_of(content, record->channel, &channel) || channel.has_desc == 0) return 0;
    if (record->mode != EDITORIAL_MODE_API) return channel.desc.service;
    words->can_edit = (channel.desc.flags & EDITORIAL_CHAN_CAN_EDIT) != 0 ? 1u : 0u;
    words->can_delete = (channel.desc.flags & EDITORIAL_CHAN_CAN_DELETE) != 0 ? 1u : 0u;
    return channel.desc.service;
}

void resolve_case_init_words(const publications_record *record, int64_t now_utc, const posting_when_moment *due,
                             resolve_words_case *words) {
    *words = (resolve_words_case){.pub_id = record->pub_id, .place = {.channel = record->channel}, .due = *due,
                                  .now_utc = now_utc, .is_edit = record->due_utc == 0 ? 1u : 0u,
                                  .is_withdrawn = 1u, .is_newer = 1u};
}

uint8_t resolve_case_is_changed(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                posting_content_approval *found) {
    if (!posting_content_approval_of(content, post_id, found)) return 1u;
    if (found->edit_why == POSTING_APPROVAL_OK || found->edit_why == POSTING_APPROVAL_EVENT_OVER) return 0u;
    return 1u;
}

bool resolve_case_time_over(posting_view_buf *buf, const resolve_words_case *words, const resolve_case_clock *clock,
                            posting_when_answer *answer) {
    if (!posting_phase_never_starts(clock->event_id) && answer->now_utc > answer->start.utc) {
        answer->outcome = POSTING_WHEN_AFTER_START;
        posting_when_say(buf, &words->place, answer);
        resolve_words_close_first(buf);
        return true;
    }
    if (!posting_when_say_late(buf, answer, clock->missed_limit)) return false;
    resolve_words_give_up(buf);
    return true;
}

resolve_words_no resolve_case_read_number(const posting_content_state *content, const publications_record *record,
                                          const resolve_case_number_ask *ask, message_number *dest) {
    resolve_number_wish wish = {.given = ask->given, .is_corrected = ask->is_corrected};
    (void)sent_place_of(&(sent_place_source){.content = content}, record, ask->service, &wish.place);
    if (ask->is_edit != 0u) return resolve_number_of_edit(&wish, ask->known, dest);
    return resolve_number_of_send(&wish, dest);
}

resolve_words_no resolve_case_check_number(const publications_record *record, resolve_words_case *words,
                                           const message_number *number, resolve_words_no why) {
    core_str_t text = message_number_text(number);
    if (why == RESOLVE_WORDS_NO_CLEAR && record->state == EDITORIAL_PUB_LIVE_STATE && text.len == 0u) {
        why = RESOLVE_WORDS_NO_ONLY_NUMBER;
    }
    words->number = message_number_shown(text);
    return why;
}

editorial_pub_due_wanted resolve_case_due_again(const publications_record *record) {
    editorial_pub_due_wanted wanted = {.due_utc = record->due_utc, .revision = record->revision, .channel = record->channel,
                                       .mode = record->mode, .actor = EDITORIAL_PUB_ACTOR_PERSON};
    memcpy(wanted.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(wanted.post_id, record->post_id, EDITORIAL_ID_BYTES);
    return wanted;
}

editorial_pub_failed_report resolve_case_left(const publications_record *record, uint32_t person) {
    editorial_pub_failed_report report = {.person = person, .channel = record->channel,
                                          .actor = EDITORIAL_PUB_ACTOR_PERSON, .sender = EDITORIAL_PUB_ACTOR_PERSON};
    memcpy(report.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    return report;
}

editorial_pub_live_report resolve_case_online(const publications_record *record, uint32_t person, int64_t now_utc) {
    editorial_pub_live_report report = {.live_utc = now_utc, .person = person,
                                        .channel = record->channel, .actor = EDITORIAL_PUB_ACTOR_PERSON,
                                        .sender = EDITORIAL_PUB_ACTOR_PERSON};
    memcpy(report.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    return report;
}

editorial_pub_follow_op resolve_case_delete_again(const pub_follow_action *action) {
    editorial_pub_follow_op event = {.revision = action->revision, .operation = EDITORIAL_FOLLOW_OP_DELETE,
                                     .channel = action->channel, .remote_id_bytes = action->remote_id_bytes};
    memcpy(event.pub_id, action->pub_id, EDITORIAL_ID_BYTES);
    memcpy(event.old_pub_id, action->old_pub_id, EDITORIAL_ID_BYTES);
    memcpy(event.post_id, action->post_id, EDITORIAL_ID_BYTES);
    return event;
}

editorial_pub_follow_alert resolve_case_to_a_person(const publications_record *record, const posts_entry *entry, uint8_t reason) {
    editorial_pub_follow_alert alert = {.revision = record->revision, .channel = record->channel, .reason = reason};
    memcpy(alert.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, record->post_id, EDITORIAL_ID_BYTES);
    if (entry != NULL) memcpy(alert.event_id, entry->event_id, EDITORIAL_ID_BYTES);
    return alert;
}

editorial_pub_follow_closed resolve_case_closed(const publications_record *record) {
    editorial_pub_follow_closed closed = {.channel = record->channel, .reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN};
    memcpy(closed.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(closed.post_id, record->post_id, EDITORIAL_ID_BYTES);
    return closed;
}

static uint8_t has_begun(const resolve_case_sources *from, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return posting_content_approval_of(from->content, post_id, from->approval) && from->approval->phase != POSTING_PHASE_AHEAD ? 1u : 0u;
}

void resolve_case_note_post(const resolve_case_sources *from, const publications_record *record, const posts_entry *entry,
                            resolve_words_case *words) {
    words->next = resolve_case_next_step(entry);
    words->is_begun = has_begun(from, entry->post_id);
    words->is_moved = sent_place_stands(&(sent_place_source){.content = from->content}, record);
    words->is_newer = entry->revision != record->revision ? 1u : 0u;
    words->is_withdrawn = entry->state == EDITORIAL_POST_WITHDRAWN_STATE ? 1u : 0u;
}

void resolve_case_note_why(resolve_words_deletion *told, change_held_why why, const publications_record *record) {
    told->held_by = change_held_words(why);
    told->is_paused = why == CHANGE_HELD_PAUSED ? 1u : 0u;
    told->is_disabled = why == CHANGE_HELD_DISABLED ? 1u : 0u;
    told->gone_pub_id = record->pub_id;
}

static change_held_why held_why(const change_held_facts *held, const publications_record *record) {
    if (record->state != EDITORIAL_PUB_LIVE_STATE) return CHANGE_HELD_NOT;
    return change_held_of(held, record->pub_id, record->channel, EDITORIAL_FOLLOW_OP_DELETE);
}

bool resolve_case_is_held(const change_held_facts *held, const publications_record *record) {
    return held_why(held, record) != CHANGE_HELD_NOT;
}

bool resolve_case_note_held(const change_held_facts *held, const publications_record *record, resolve_words_deletion *told) {
    const change_held_why why = held_why(held, record);
    if (why == CHANGE_HELD_NOT) return false;
    resolve_case_note_why(told, why, record);
    return true;
}

void resolve_case_put_held(const change_held_facts *held, const publications_record *record, posting_view_buf *buf) {
    resolve_words_deletion told = {0};
    if (resolve_case_note_held(held, record, &told)) resolve_words_put_deletion(buf, &told);
}

static const posting_alert_record *resolve_case_attention_of(const posting_alerts_state *alerts,
                                                             const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    if (alerts == NULL) return NULL;
    for (uint32_t slot = 0u; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active == 0u || record->kind != POSTING_ALERT_PUB_ATTENTION) continue;
        if (memcmp(record->subject, pub_id, EDITORIAL_ID_BYTES) == 0) return record;
    }
    return NULL;
}

bool resolve_case_seen_not_found(const pub_follow_state *follow, const posting_alerts_state *alerts,
                                 const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const posting_alert_record *alert;
    if (!pub_follow_deletion_refused(follow, pub_id, channel)) return false;
    if (!pub_follow_seen_by_person(follow, pub_id, channel)) return false;
    alert = resolve_case_attention_of(alerts, pub_id);
    return alert != NULL && alert->reason == EDITORIAL_FOLLOW_ALERT_PERSON;
}

bool resolve_case_put_not_found(posting_view_buf *buf, const change_held_facts *held,
                                const publications_record *record, bool is_beside) {
    resolve_words_old old;
    if (held == NULL || record == NULL) return false;
    if (!resolve_case_seen_not_found(held->follow, held->alerts, record->pub_id, record->channel)) return false;
    old = (resolve_words_old){.pub_id = record->pub_id, .why = RESOLVE_WORDS_STAY_NOT_FOUND,
                              .is_beside = is_beside ? 1u : 0u};
    resolve_words_stays(buf, &old);
    return true;
}

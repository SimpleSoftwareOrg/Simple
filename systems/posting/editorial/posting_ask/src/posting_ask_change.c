#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

static bool closes_with(const posting_ask_run *run, const posts_entry *entry, const publications_record *record) {
    if (record->state != EDITORIAL_PUB_LIVE_STATE || memcmp(record->post_id, entry->post_id, EDITORIAL_ID_BYTES) != 0) return false;
    if (entry->state == EDITORIAL_POST_WITHDRAWN_STATE) return true;
    if (entry->state == EDITORIAL_POST_REJECTED_STATE) {
        return pub_follow_waits_for_a_person(run->facts.follow, record->pub_id, record->channel);
    }
    return pub_follow_deletion_lost(run->facts.follow, record->pub_id, record->channel);
}

static bool posting_ask_clear_live_pubs(const posting_ask_run *run, const posts_entry *entry) {
    uint32_t count = publications_count(run->facts.pubs);
    bool emitted = false;
    uint32_t sent = 0;
    for (uint32_t index = 0; index < count && sent < 16u; index++) {
        const publications_record *record = publications_at(run->facts.pubs, index);
        editorial_pub_follow_closed closed;
        if (record == NULL || !closes_with(run, entry, record)) continue;
        memset(&closed, 0, sizeof closed);
        memcpy(closed.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
        memcpy(closed.post_id, record->post_id, EDITORIAL_ID_BYTES);
        closed.channel = record->channel;
        closed.reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN;
        if (posting_ask_emit_follow_closed(run->out, &closed)) emitted = true;
        sent += 1u;
    }
    return emitted;
}

static bool close_lost_deletions(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_entry *entry = posts_find(run->facts.posts, post_id);
    if (entry == NULL || (entry->state != EDITORIAL_POST_DRAFT && entry->state != EDITORIAL_POST_STALE_STATE)) return false;
    if (pub_follow_open_loss(run->facts.follow, run->facts.pubs, post_id) == NULL) return false;
    return posting_ask_clear_live_pubs(run, entry);
}

static void reply_done(const posting_ask_run *run, const editorial_note_wanted *event, const posting_view_buf *words) {
    posting_ask_answer_spec spec = {.post_id = event->post_id, .revision = event->revision,
                                    .count = event->reason, .outcome = POSTING_OUTCOME_OK,
                                    .audit_outcome = POSTING_AUDIT_ALLOWED, .tail = words->data};
    if (words->overflow || !posting_values_narrow_u16(words->used, &spec.tail_bytes)) spec.tail_bytes = 0u;
    posting_ask_emit_reply(run, &spec);
}

static void emit_note_and_reply(const posting_ask_run *run, const editorial_note_wanted *event,
                                core_str_t note, bool is_withdraw) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    const uint8_t *unclear = is_withdraw ? posting_ask_unclear_pub(run, event->post_id) : NULL;
    bool is_closed = is_withdraw && close_lost_deletions(run, event->post_id);
    unsigned char *tail = is_withdraw ? posting_ask_emit_withdraw_wanted(run->out, event, event->note_bytes)
                                      : posting_ask_emit_reject_wanted(run->out, event, event->note_bytes);
    if (tail == NULL) return;
    if (event->note_bytes > 0) memcpy(tail, note.ptr, event->note_bytes);
    ev_commit(run->out);
    if (is_closed) resolve_words_nothing_deleted(&words);
    if (is_closed && unclear != NULL) posting_view_buf_cstr(&words, " ");
    if (unclear != NULL) resolve_words_blocked(&words, "Look at the channel: ", unclear);
    reply_done(run, event, &words);
}

static bool posting_ask_note_state_ok(uint8_t state, bool is_withdraw) {
    if (!is_withdraw) return state == EDITORIAL_POST_DRAFT;
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE ||
           state == EDITORIAL_POST_APPROVED_STATE || state == EDITORIAL_POST_SCHEDULED_STATE;
}

static bool posting_ask_clear_withdrawn(const posting_ask_run *run, editorial_note_wanted *event,
                                        const posts_entry *entry) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    if (entry->state != EDITORIAL_POST_WITHDRAWN_STATE && entry->state != EDITORIAL_POST_REJECTED_STATE) return false;
    if (!posting_ask_clear_live_pubs(run, entry)) return false;
    event->revision = entry->revision;
    event->person = run->call->ticket.person;
    event->actor = EDITORIAL_ORIGIN_PERSON;
    event->sender = POSTS_ACTOR_PERSON;
    resolve_words_nothing_deleted(&words);
    reply_done(run, event, &words);
    return true;
}

static void submit_note_target(const posting_ask_run *run, editorial_note_wanted *event,
                               core_str_t note, bool is_withdraw) {
    const posts_entry *entry = posts_find(run->facts.posts, event->post_id);
    if (entry == NULL) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
        return;
    }
    if (is_withdraw && posting_ask_clear_withdrawn(run, event, entry)) return;
    if (!posting_ask_note_state_ok(entry->state, is_withdraw)) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_TRANSITION);
        return;
    }
    event->revision = entry->revision;
    event->person = run->call->ticket.person;
    event->actor = EDITORIAL_ORIGIN_PERSON;
    event->sender = POSTS_ACTOR_PERSON;
    emit_note_and_reply(run, event, note, is_withdraw);
}

static void handle_note_action(const posting_ask_run *run, bool is_withdraw) {
    editorial_note_wanted event = {0};
    core_str_t note = {NULL, 0};
    uint8_t reason = POSTING_REASON_BAD_ARGS;
    uint8_t outcome;
    if (!posting_request_read_note(run->reader, &event, &note, &reason)) {
        outcome = reason == POSTING_REASON_TOO_LONG ? POSTING_OUTCOME_REFUSED : POSTING_OUTCOME_INVALID;
        posting_ask_refuse(run, NULL, outcome, reason);
        return;
    }
    submit_note_target(run, &event, note, is_withdraw);
}

void posting_ask_do_reject(const posting_ask_run *run) {
    handle_note_action(run, false);
}

void posting_ask_do_withdraw(const posting_ask_run *run) {
    handle_note_action(run, true);
}

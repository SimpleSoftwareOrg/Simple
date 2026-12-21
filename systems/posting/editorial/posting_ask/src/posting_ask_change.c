#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static const char *const NOTE_NAMES[] = {"post_id", "reason_code", "note"};
static const char *const SCHED_NAMES[] = {"post_id", "due_utc"};

static const args_keys NOTE_KEYS = {.names = NOTE_NAMES, .count = 3, .echo = ARGS_ECHO_NONE};
static const args_keys SCHED_KEYS = {.names = SCHED_NAMES, .count = 2, .echo = ARGS_ECHO_NONE};

static const args_field POST_ID_FIELD = {.name = "post_id", .missing = "bad", .wrong = "bad"};
static const args_field REASON_FIELD = {.name = "reason_code", .missing = NULL, .wrong = "bad", .low = 1, .high = 4};
static const args_field NOTE_FIELD = {.name = "note", .missing = NULL, .wrong = "bad"};
static const args_field DUE_FIELD = {.name = "due_utc", .missing = "bad", .wrong = "bad",
                                     .low = INT64_MIN, .high = INT64_MAX};

static bool parse_note_tail(const posting_ask_run *run, editorial_note_wanted *event, core_str_t *note,
                            uint8_t *out_reason) {
    args_rc note_rc = args_string(run->reader, &NOTE_FIELD, note);
    if (note_rc == ARGS_FAILED) { *out_reason = POSTING_REASON_BAD_ARGS; return false; }
    if (note_rc == ARGS_GIVEN && note->len > EDITORIAL_NOTE_MAX) {
        *out_reason = POSTING_REASON_TOO_LONG;
        return false;
    }
    return posting_ask_narrow_u16(note_rc == ARGS_GIVEN ? note->len : 0, &event->note_bytes);
}

static bool parse_note_args(const posting_ask_run *run, editorial_note_wanted *event, core_str_t *note,
                            uint8_t *out_reason) {
    core_str_t post_raw = {NULL, 0};
    uint64_t reason_val = 1u;
    if (!args_known(run->reader, &NOTE_KEYS) || args_string(run->reader, &POST_ID_FIELD, &post_raw) != ARGS_GIVEN ||
        !posting_ask_parse_hex(post_raw, event->post_id, EDITORIAL_ID_BYTES)) {
        *out_reason = POSTING_REASON_BAD_ARGS;
        return false;
    }
    if (args_u64(run->reader, &REASON_FIELD, &reason_val) == ARGS_FAILED) {
        *out_reason = POSTING_REASON_BAD_ARGS;
        return false;
    }
    if (!posting_ask_narrow_u8(reason_val, &event->reason)) {
        *out_reason = POSTING_REASON_BAD_ARGS;
        return false;
    }
    return parse_note_tail(run, event, note, out_reason);
}

static void emit_note_and_reply(const posting_ask_run *run, const editorial_note_wanted *event,
                                core_str_t note, bool is_withdraw) {
    unsigned char *tail = is_withdraw ? posting_ask_emit_withdraw_wanted(run->out, event, event->note_bytes)
                                      : posting_ask_emit_reject_wanted(run->out, event, event->note_bytes);
    posting_ask_answer_spec spec;
    if (tail == NULL) return;
    if (event->note_bytes > 0) memcpy(tail, note.ptr, event->note_bytes);
    ev_commit(run->out);
    spec = (posting_ask_answer_spec){.post_id = event->post_id, .revision = event->revision,
                                     .count = event->reason, .outcome = POSTING_OUTCOME_OK,
                                     .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}

static bool posting_ask_note_state_ok(uint8_t state, bool is_withdraw) {
    if (!is_withdraw) return state == EDITORIAL_POST_DRAFT;
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE ||
           state == EDITORIAL_POST_APPROVED_STATE || state == EDITORIAL_POST_SCHEDULED_STATE;
}

static void posting_ask_emit_ok_reply(const posting_ask_run *run, const editorial_note_wanted *event) {
    posting_ask_answer_spec spec = {.post_id = event->post_id, .revision = event->revision,
                                    .count = event->reason, .outcome = POSTING_OUTCOME_OK,
                                    .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}

static bool posting_ask_clear_live_pubs(const posting_ask_run *run,
                                        const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t count = publications_count(run->facts.pubs);
    bool emitted = false;
    uint32_t sent = 0;
    for (uint32_t index = 0; index < count && sent < 16u; index++) {
        const publications_record *record = publications_at(run->facts.pubs, index);
        editorial_pub_follow_closed closed;
        if (record == NULL || record->state != EDITORIAL_PUB_LIVE_STATE) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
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

static bool posting_ask_clear_withdrawn(const posting_ask_run *run, editorial_note_wanted *event,
                                        const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_WITHDRAWN_STATE) return false;
    if (!posting_ask_clear_live_pubs(run, entry->post_id)) return false;
    event->revision = entry->revision;
    event->person = run->call->ticket.person;
    event->actor = EDITORIAL_ORIGIN_PERSON;
    event->sender = POSTS_ACTOR_PERSON;
    posting_ask_emit_ok_reply(run, event);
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
    if (!parse_note_args(run, &event, &note, &reason)) {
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

static void emit_schedule_ok(const posting_ask_run *run, const posts_entry *entry, int64_t due_utc) {
    editorial_schedule_wanted wanted = {.due_utc = due_utc, .revision = entry->revision,
                                        .channel = entry->channel, .actor = POSTS_ACTOR_PERSON};
    posting_ask_answer_spec spec = {.post_id = entry->post_id, .period_from_utc = due_utc,
                                    .revision = entry->revision, .count = entry->channel,
                                    .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED};
    memcpy(wanted.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    if (!posting_ask_emit_schedule_wanted(run->out, &wanted)) return;
    posting_ask_emit_reply(run, &spec);
}

static void finish_schedule(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES], int64_t due_utc) {
    const posts_entry *entry = posts_find(run->facts.posts, post_id);
    posts_schedule_req req = {.actor = POSTS_ACTOR_PERSON};
    editorial_post_scheduled fact;
    if (entry == NULL) {
        posting_ask_refuse(run, post_id, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
        return;
    }
    memcpy(req.fact.post_id, post_id, EDITORIAL_ID_BYTES);
    req.fact.due_utc = due_utc;
    req.fact.revision = entry->revision;
    req.fact.channel = entry->channel;
    if (!posts_schedule(run->facts.posts, &req, &fact, &run->scratch->rejected)) {
        posting_ask_refuse(run, post_id, POSTING_OUTCOME_REFUSED, run->scratch->rejected.reason);
        return;
    }
    emit_schedule_ok(run, entry, due_utc);
}

void posting_ask_do_schedule(const posting_ask_run *run) {
    core_str_t post_raw = {NULL, 0};
    int64_t due_utc = 0;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    if (!args_known(run->reader, &SCHED_KEYS) || args_string(run->reader, &POST_ID_FIELD, &post_raw) != ARGS_GIVEN ||
        args_i64(run->reader, &DUE_FIELD, &due_utc) != ARGS_GIVEN ||
        !posting_ask_parse_hex(post_raw, post_id, EDITORIAL_ID_BYTES)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    finish_schedule(run, post_id, due_utc);
}

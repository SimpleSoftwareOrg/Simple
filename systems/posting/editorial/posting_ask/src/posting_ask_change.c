#include <string.h>

#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/pub_follow/pub_follow_left_words.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

static void posting_ask_emit_ok_reply(const posting_ask_run *run, const editorial_note_wanted *event,
                                      const posting_view_buf *words) {
    posting_ask_answer_spec spec = {.post_id = event->post_id, .revision = event->revision,
                                    .count = event->reason, .outcome = POSTING_OUTCOME_OK,
                                    .audit_outcome = POSTING_AUDIT_ALLOWED, .tail = words->data};
    if (words->overflow || !posting_values_narrow_u16(words->used, &spec.tail_bytes)) spec.tail_bytes = 0u;
    posting_ask_emit_reply(run, &spec);
}

static bool is_with_a_person(const publications_book *pubs, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t count = publications_count(pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(pubs, index);
        if (record->state != EDITORIAL_PUB_WAITS_PERSON_STATE || record->reason != EDITORIAL_WAIT_MANUAL) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

static void put_withdraw_words(const posting_ask_run *run, const posts_entry *withdrawn, posting_view_buf *words) {
    const uint8_t *unclear = posting_ask_unclear_pub(run, withdrawn->post_id);
    const pub_follow_facts facts = {.follow = run->facts.follow, .pubs = run->facts.pubs, .content = run->facts.content};
    if (posting_ask_settle(run, withdrawn, words) == 0u && !posting_ask_tell_held(run, withdrawn, words)) {
        pub_follow_left_tell(words, &facts, withdrawn);
    }
    if (is_with_a_person(run->facts.pubs, withdrawn->post_id)) {
        posting_view_buf_cstr(words, words->used > 0 ? " " : "");
        posting_view_buf_cstr(words, need_words_withdrawn_pack());
    }
    if (unclear != NULL) resolve_words_blocked(words, words->used > 0 ? " Look at the channel: " : "Look at the channel: ", unclear);
}

static void emit_note_and_reply(const posting_ask_run *run, const editorial_note_wanted *event,
                                core_str_t note, const posts_entry *withdrawn) {
    unsigned char *tail = withdrawn != NULL ? posting_ask_emit_withdraw_wanted(run->out, event, event->note_bytes)
                                            : posting_ask_emit_reject_wanted(run->out, event, event->note_bytes);
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    if (tail == NULL) return;
    if (event->note_bytes > 0) memcpy(tail, note.ptr, event->note_bytes);
    ev_commit(run->out);
    if (withdrawn != NULL) put_withdraw_words(run, withdrawn, &words);
    posting_ask_emit_ok_reply(run, event, &words);
}

static bool posting_ask_note_state_ok(const posting_ask_run *run, const posts_entry *entry, bool is_withdraw) {
    if (!is_withdraw) return entry->state == EDITORIAL_POST_DRAFT;
    if (entry->state != EDITORIAL_POST_REJECTED_STATE) return entry->state != EDITORIAL_POST_WITHDRAWN_STATE;
    return posting_ask_online(run, entry) != NULL || posting_ask_unclear_pub(run, entry->post_id) != NULL;
}

static bool refuse_left(const posting_ask_run *run, const posts_entry *entry, posting_view_buf *words) {
    const pub_follow_facts facts = {.follow = run->facts.follow, .pubs = run->facts.pubs, .content = run->facts.content};
    if (entry->state != EDITORIAL_POST_WITHDRAWN_STATE) return false;
    pub_follow_left_tell(words, &facts, entry);
    if (words->used == 0) return false;
    posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_BAD_TRANSITION, words);
    return true;
}

static bool posting_ask_clear_withdrawn(const posting_ask_run *run, editorial_note_wanted *event,
                                        const posts_entry *entry) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    if (entry->state != EDITORIAL_POST_WITHDRAWN_STATE && entry->state != EDITORIAL_POST_REJECTED_STATE) return false;
    if (posting_ask_settle(run, entry, &words) == 0u) return refuse_left(run, entry, &words);
    event->revision = entry->revision;
    event->person = run->call->ticket.person;
    event->actor = EDITORIAL_ORIGIN_PERSON;
    event->sender = POSTS_ACTOR_PERSON;
    posting_ask_emit_ok_reply(run, event, &words);
    return true;
}

static void submit_note_target(const posting_ask_run *run, editorial_note_wanted *event,
                               core_str_t note, bool is_withdraw) {
    const posts_entry *entry = posts_find(run->facts.posts, event->post_id);
    if (entry == NULL) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
        return;
    }
    if (is_withdraw && posting_ask_refuse_out_of_reach(run, entry, "Not withdrawn: ")) return;
    if (is_withdraw && posting_ask_clear_withdrawn(run, event, entry)) return;
    if (!posting_ask_note_state_ok(run, entry, is_withdraw)) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_TRANSITION);
        return;
    }
    event->revision = entry->revision;
    event->person = run->call->ticket.person;
    event->actor = EDITORIAL_ORIGIN_PERSON;
    event->sender = POSTS_ACTOR_PERSON;
    emit_note_and_reply(run, event, note, is_withdraw ? entry : NULL);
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

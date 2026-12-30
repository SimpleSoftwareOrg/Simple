#include <string.h>

#include "systems/posting/shared/posting_book/posting_book.h"

static bool same_id(const uint8_t left[POSTING_BOOK_ID_BYTES], const uint8_t right[POSTING_BOOK_ID_BYTES]) {
    return memcmp(left, right, POSTING_BOOK_ID_BYTES) == 0;
}

static posting_book_out out_of_live(const posting_book_pub *pub) {
    if (pub->is_closed != 0 || pub->is_replaced != 0) return POSTING_BOOK_OUT_NONE;
    if (pub->deletion == POSTING_BOOK_DELETION_RUNS || pub->deletion == POSTING_BOOK_DELETION_LOST) return POSTING_BOOK_OUT_LEAVING;
    return POSTING_BOOK_OUT_ONLINE;
}

bool posting_book_is_out(const posting_book_pub *pub) {
    return pub->used != 0 && pub->state == POSTING_BOOK_PUB_LIVE && out_of_live(pub) != POSTING_BOOK_OUT_NONE;
}

static bool waits_unsure(const posting_book_pub *pub) {
    return pub->state == POSTING_BOOK_PUB_WAITS && pub->wait_reason != POSTING_BOOK_WAIT_DESK_CONTENT;
}

static posting_book_out out_of_send(const posting_book_pub *pub) {
    if (pub->due_utc == 0 || pub->is_closed != 0 || pub->state == POSTING_BOOK_PUB_FAILED) return POSTING_BOOK_OUT_NONE;
    if (pub->is_call_out != 0 || pub->is_lost != 0) return POSTING_BOOK_OUT_MAYBE;
    if (pub->state == POSTING_BOOK_PUB_UNKNOWN || waits_unsure(pub)) return POSTING_BOOK_OUT_MAYBE;
    if (pub->state == POSTING_BOOK_PUB_IN_FLIGHT && pub->mode == POSTING_BOOK_MODE_DESK) return POSTING_BOOK_OUT_MAYBE;
    return POSTING_BOOK_OUT_NONE;
}

static bool is_unwanted(const posting_book_pub *pub) {
    return pub->deletion >= POSTING_BOOK_DELETION_REFUSED && pub->deletion != POSTING_BOOK_DELETION_KEPT;
}

static bool counts_more(const posting_book_answer *answer, const posting_book_pub *pub, posting_book_out out) {
    if (out == POSTING_BOOK_OUT_NONE || out < answer->out) return false;
    return out > answer->out || pub->revision > answer->pub->revision;
}

static void weigh(posting_book_answer *answer, const posting_book_pub *pub) {
    const posting_book_out out = pub->state == POSTING_BOOK_PUB_LIVE ? out_of_live(pub) : out_of_send(pub);
    if (!counts_more(answer, pub, out)) return;
    answer->pub = pub;
    answer->out = out;
    answer->is_unwanted = out == POSTING_BOOK_OUT_ONLINE && is_unwanted(pub) ? 1u : 0u;
}

static bool is_own(const posting_book_pub *pub, const posting_book_question *question, const posting_book_answer *answer) {
    if (question->own_pub_id != NULL) return same_id(pub->pub_id, question->own_pub_id);
    return question->own_revision != 0 && answer->has_own_row == 0 && pub->revision == question->own_revision && pub->channel == question->channel;
}

posting_book_answer posting_book_out_of(const posting_book_pub *pubs, const posting_book_question *question) {
    posting_book_answer answer = {.out = POSTING_BOOK_OUT_NONE};
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &pubs[slot];
        if (pub->used == 0) {
            answer.has_room = 1;
            continue;
        }
        if (!same_id(pub->post_id, question->post_id)) continue;
        answer.has_messages = 1;
        if (is_own(pub, question, &answer)) {
            answer.has_own_row = 1;
            continue;
        }
        if (pub->channel == question->channel) weigh(&answer, pub);
    }
    return answer;
}

posting_book_answer posting_book_out_of_text(const posting_book_pub *pubs, const posting_book_post *post) {
    const posting_book_question question = {.post_id = post->post_id, .own_revision = post->revision, .channel = post->channel};
    return posting_book_out_of(pubs, &question);
}

posting_book_answer posting_book_out_of_message(const posting_book_pub *pubs, uint32_t slot) {
    const posting_book_question question = {.post_id = pubs[slot].post_id, .own_pub_id = pubs[slot].pub_id, .channel = pubs[slot].channel};
    return posting_book_out_of(pubs, &question);
}

uint8_t posting_book_older_live(const posting_book_pub *pubs, const posting_book_post *post, const posting_book_answer *answer) {
    if (answer->has_messages == 0) return post->older_live;
    if (answer->out == POSTING_BOOK_OUT_LEAVING) return POSTING_BOOK_LIVE_LEAVING;
    if (answer->out == POSTING_BOOK_OUT_ONLINE && answer->is_unwanted == 0) {
        return answer->pub->deletion == POSTING_BOOK_DELETION_KEPT ? POSTING_BOOK_LIVE_KEPT : 1;
    }
    if (answer->out == POSTING_BOOK_OUT_ONLINE) {
        return answer->pub->deletion == POSTING_BOOK_DELETION_NOT_POSSIBLE ? POSTING_BOOK_LIVE_KEPT : POSTING_BOOK_LIVE_LEAVING;
    }
    return posting_book_withdrawn_send(pubs, post->post_id, post->revision) ? POSTING_BOOK_LIVE_LEAVING : 0;
}

void posting_book_note_call(posting_book_pub *pub) {
    pub->is_call_out = 1;
}

void posting_book_note_call_ended(posting_book_pub *pub, posting_book_call end) {
    pub->is_call_out = end == POSTING_BOOK_CALL_ANSWERED_LIVE ? 1u : 0u;
    if (end == POSTING_BOOK_CALL_LOST) pub->is_lost = 1;
}

void posting_book_note_settled(posting_book_pub *pub) {
    pub->is_call_out = 0;
    pub->is_lost = 0;
}

void posting_book_note_arrived(posting_book_pub *pub) {
    pub->state = POSTING_BOOK_PUB_LIVE;
    posting_book_note_settled(pub);
}

void posting_book_note_deletion(posting_book_pub *pub, posting_book_deletion deletion) {
    if (deletion >= POSTING_BOOK_DELETION_REFUSED && is_unwanted(pub)) return;
    pub->deletion = deletion & UINT8_MAX;
}

static posting_book_deletion deletion_wished(const posting_book_pub *pub, bool can_delete) {
    const bool was_asked = is_unwanted(pub) && pub->deletion != POSTING_BOOK_DELETION_NOT_POSSIBLE;
    if (can_delete) return POSTING_BOOK_DELETION_RUNS;
    return was_asked ? POSTING_BOOK_DELETION_REFUSED : POSTING_BOOK_DELETION_NOT_POSSIBLE;
}

void posting_book_note_unwanted(posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES], bool can_delete) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        posting_book_pub *pub = &pubs[slot];
        if (pub->used == 0 || pub->state != POSTING_BOOK_PUB_LIVE || !same_id(pub->post_id, post_id)) continue;
        if (out_of_live(pub) != POSTING_BOOK_OUT_ONLINE) continue;
        pub->deletion = deletion_wished(pub, can_delete) & UINT8_MAX;
    }
}

static bool leaves_or_should(const posting_book_pub *pub) {
    const posting_book_out out = out_of_live(pub);
    return out == POSTING_BOOK_OUT_LEAVING || (out == POSTING_BOOK_OUT_ONLINE && is_unwanted(pub));
}

void posting_book_note_late_change(posting_book_pub *pubs, posting_book_pub *change) {
    const bool has_message = change->due_utc == 0 && change->remote_id_bytes > 0;
    for (uint32_t slot = 0; has_message && slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &pubs[slot];
        if (pub->used == 0 || pub->state != POSTING_BOOK_PUB_LIVE || pub->revision >= change->revision) continue;
        if (pub->channel != change->channel || !same_id(pub->post_id, change->post_id)) continue;
        if (leaves_or_should(pub)) change->deletion = pub->deletion;
    }
}

void posting_book_take_live(posting_book_pub *pubs, posting_book_pub *pub, const void *number, uint16_t number_bytes) {
    if (pub->state != POSTING_BOOK_PUB_LIVE) pub->is_unnumbered = 1;
    posting_book_note_arrived(pub);
    posting_book_note_late_change(pubs, pub);
    if (number_bytes == 0 || number == NULL) return;
    pub->is_unnumbered = 0;
    posting_book_set_number(pub, number, number_bytes);
}

void posting_book_note_change(posting_book_pub *pub, posting_book_change change) {
    if (pub->change != POSTING_BOOK_CHANGE_SENT) pub->change = change & UINT8_MAX;
}

void posting_book_note_given_up(posting_book_pub *pub) {
    const bool is_change = pub->due_utc == 0 && pub->mode == POSTING_BOOK_MODE_API;
    if (is_change && pub->change == POSTING_BOOK_CHANGE_NONE) pub->change = POSTING_BOOK_CHANGE_UNSENT;
}

void posting_book_note_not_there(posting_book_pub *pub) {
    if (pub->due_utc == 0 && pub->mode == POSTING_BOOK_MODE_API) pub->change = POSTING_BOOK_CHANGE_UNSENT;
}

void posting_book_note_replaced(posting_book_pub *pubs, const uint8_t pub_id[POSTING_BOOK_ID_BYTES]) {
    const uint32_t old = posting_book_find_pub(pubs, pub_id);
    for (uint32_t slot = 0; old < POSTING_BOOK_PUBS && slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &pubs[slot];
        if (pub->used == 0 || pub->state != POSTING_BOOK_PUB_LIVE || pub->revision <= pubs[old].revision) continue;
        if (pub->channel == pubs[old].channel && same_id(pub->post_id, pubs[old].post_id)) pubs[old].is_replaced = 1;
    }
}

static uint8_t deletion_approved(const posting_book_pub *pub, bool is_change) {
    if (is_change && pub->deletion == POSTING_BOOK_DELETION_NOT_POSSIBLE) return POSTING_BOOK_DELETION_KEPT;
    return is_change ? 0 : pub->deletion;
}

void posting_book_note_approved(posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES], bool is_change) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        posting_book_pub *pub = &pubs[slot];
        if (pub->used == 0 || !is_unwanted(pub) || !same_id(pub->post_id, post_id)) continue;
        pub->deletion = deletion_approved(pub, is_change);
    }
}

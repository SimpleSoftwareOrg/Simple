#include "systems/posting/editorial/posting_out/posting_out.h"

#include <string.h>

#include "systems/posting/editorial/sent_place/sent_place.h"

static const posting_content_post *row_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = state == NULL || post_id == NULL ? POSTING_CONTENT_POSTS_CAP : posting_book_find_post(state->posts, post_id);
    return slot >= POSTING_CONTENT_POSTS_CAP ? NULL : &state->posts[slot];
}

static const posting_content_pub *own_message(const posting_content_state *state, const posting_content_post *post) {
    for (uint32_t slot = 0; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        const posting_content_pub *pub = &state->pubs[slot];
        if (pub->used == 0 || pub->revision != post->revision || pub->channel != post->channel) continue;
        if (memcmp(pub->post_id, post->post_id, EDITORIAL_ID_BYTES) == 0) return pub;
    }
    return NULL;
}

bool posting_out_is_online(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_content_post *post = row_of(state, post_id);
    const posting_content_pub *own = post == NULL ? NULL : own_message(state, post);
    return own != NULL && posting_book_is_out(own);
}

static bool is_free(posting_book_answer answer) {
    return answer.out == POSTING_BOOK_OUT_NONE && (answer.has_room != 0 || answer.has_own_row != 0);
}

bool posting_out_way_is_free(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return row_of(state, post_id) == NULL || is_free(posting_content_out_of_post(state, post_id));
}

static bool is_open_pack(const posting_content_pub *pub, const posting_content_post *post) {
    if (pub->used == 0u || pub->channel != post->channel || pub->is_closed != 0u) return false;
    if ((pub->mode == POSTING_BOOK_MODE_API && pub->is_handed == 0u) || pub->due_utc == 0) return false;
    return pub->state == POSTING_BOOK_PUB_DUE || (pub->state == POSTING_BOOK_PUB_WAITS && pub->wait_reason == POSTING_BOOK_WAIT_MANUAL);
}

static bool posting_out_pack_of_older_text(const posting_content_pub *pub, const posting_content_post *post) {
    return pub->revision < post->revision && is_open_pack(pub, post);
}

static bool posting_out_pack_waits(const posting_content_state *state, const posting_content_post *post) {
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        const posting_content_pub *pub = &state->pubs[slot];
        if (memcmp(pub->post_id, post->post_id, EDITORIAL_ID_BYTES) != 0 || !posting_out_pack_of_older_text(pub, post)) continue;
        return true;
    }
    return false;
}

static bool is_row(const posting_content_state *state, uint32_t slot, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return slot < POSTING_CONTENT_POSTS_CAP && state->posts[slot].used != 0 && memcmp(state->posts[slot].post_id, post_id, EDITORIAL_ID_BYTES) == 0;
}

bool posting_out_is_held_back(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t near_slot) {
    if (state == NULL || post_id == NULL) return false;
    if (!is_row(state, near_slot, post_id)) return posting_content_is_held(state, post_id) || !posting_out_way_is_free(state, post_id);
    return state->posts[near_slot].held != 0 || !is_free(posting_book_out_of_text(state->pubs, &state->posts[near_slot]));
}

static bool nothing_was_sent(const posting_content_pub *own) {
    if (own == NULL) return true;
    return own->change == POSTING_BOOK_CHANGE_UNSENT && own->is_call_out == 0 && own->is_lost == 0;
}

static posting_out_own own_of(const posting_content_pub *own) {
    if (own == NULL) return POSTING_OUT_OWN_NONE;
    if (own->state == EDITORIAL_PUB_LIVE_STATE) return POSTING_OUT_OWN_LIVE;
    if (nothing_was_sent(own)) return POSTING_OUT_OWN_UNSENT;
    if (own->is_call_out != 0 || own->is_lost != 0 || own->change != POSTING_BOOK_CHANGE_NONE) return POSTING_OUT_OWN_WENT;
    return own->state == EDITORIAL_PUB_DUE_STATE || own->state == EDITORIAL_PUB_IN_FLIGHT_STATE ? POSTING_OUT_OWN_OPEN : POSTING_OUT_OWN_WENT;
}

static bool is_turned_away(const posting_content_pub *own) {
    return own != NULL && own->is_handed != 0 && own->mode == POSTING_BOOK_MODE_API && own->state == POSTING_BOOK_PUB_DUE && nothing_was_sent(own);
}

bool posting_out_has_open_pack(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_content_post *post = row_of(state, post_id);
    return post != NULL && posting_out_pack_waits(state, post);
}

posting_out_pack posting_out_pack_of(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = state == NULL || pub_id == NULL ? POSTING_CONTENT_PUBS_CAP : posting_book_find_pub(state->pubs, pub_id);
    const posting_content_post *post = slot >= POSTING_CONTENT_PUBS_CAP ? NULL : row_of(state, state->pubs[slot].post_id);
    posting_content_approval found;
    if (post == NULL || !is_open_pack(&state->pubs[slot], post)) return POSTING_OUT_PACK_FREE;
    if (state->pubs[slot].revision < post->revision) return POSTING_OUT_PACK_OLDER;
    if (!posting_content_approval_of(state, post->post_id, &found) || found.send_why == POSTING_APPROVAL_OK) return POSTING_OUT_PACK_FREE;
    return POSTING_OUT_PACK_HELD;
}

static bool own_is_handed(const posting_content_pub *own) {
    if (is_turned_away(own)) return true;
    return own_of(own) == POSTING_OUT_OWN_OPEN && (own->is_handed != 0 || own->mode != POSTING_BOOK_MODE_API);
}

bool posting_out_is_handed(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_content_post *post = row_of(state, post_id);
    const posting_content_pub *own = post == NULL ? NULL : own_message(state, post);
    if (post == NULL || post->missed != 0) return false;
    if (post->state != EDITORIAL_POST_APPROVED_STATE && post->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    if (posting_out_pack_waits(state, post)) return true;
    if (own == NULL) return post->is_kept_back != 0;
    return own_is_handed(own);
}

static void put_message(const posting_content_state *state, const posting_content_post *post, posting_out_text *text) {
    const posting_book_answer answer = posting_content_out_of_post(state, post->post_id);
    text->out = answer.out;
    text->has_room = answer.has_room | answer.has_own_row;
    if (answer.pub == NULL) return;
    text->old_pub_id = answer.pub->pub_id;
    text->is_older_pack = posting_out_pack_of_older_text(answer.pub, post) ? 1u : 0u;
    text->is_unwanted = answer.is_unwanted;
    text->is_by_person = answer.pub->mode == POSTING_BOOK_MODE_API ? 0u : 1u;
    text->is_place_away = posting_content_place_held(state, answer.pub->pub_id) ? 0u : 1u;
}

posting_out_text posting_out_text_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_content_post *post = row_of(state, post_id);
    posting_out_text text = {.has_room = 1};
    const posting_content_pub *own;
    if (post == NULL) return text;
    own = own_message(state, post);
    text.state = post->state;
    text.is_held = post->held;
    text.own = own_of(own);
    text.is_turned_away = is_turned_away(own) ? 1u : 0u;
    text.is_change = (own != NULL && own->due_utc == 0) || (own == NULL && post->approval_form == PC_FORM_EDIT) ? 1u : 0u;
    text.can_edit = sent_place_channel_can(state, post->channel, EDITORIAL_CHAN_CAN_EDIT) ? 1u : 0u;
    text.can_delete = sent_place_channel_can(state, post->channel, EDITORIAL_CHAN_CAN_DELETE) ? 1u : 0u;
    put_message(state, post, &text);
    return text;
}

bool posting_out_may_drop_text(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_out_text text = posting_out_text_of(state, post_id);
    if (text.state != EDITORIAL_POST_APPROVED_STATE && text.state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    if (text.own != POSTING_OUT_OWN_NONE && text.own != POSTING_OUT_OWN_UNSENT) return false;
    return text.out == POSTING_BOOK_OUT_ONLINE && text.is_unwanted == 0;
}

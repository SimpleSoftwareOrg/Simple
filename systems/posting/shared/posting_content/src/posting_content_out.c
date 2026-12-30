#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

posting_book_answer posting_content_out_of_post(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = state == NULL || post_id == NULL ? PC_NO_SLOT : pc_find_post(state, post_id);
    if (slot == PC_NO_SLOT) return (posting_book_answer){.out = POSTING_BOOK_OUT_NONE};
    return posting_book_out_of_text(state->pubs, &state->posts[slot]);
}

posting_book_answer posting_content_out_of_any(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = state == NULL || post_id == NULL ? PC_NO_SLOT : pc_find_post(state, post_id);
    posting_book_question question = {.post_id = post_id};
    if (slot == PC_NO_SLOT) return (posting_book_answer){.out = POSTING_BOOK_OUT_NONE};
    question.channel = state->posts[slot].channel;
    return posting_book_out_of(state->pubs, &question);
}

posting_book_answer posting_content_out_of_pub(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = state == NULL || pub_id == NULL ? PC_NO_SLOT : pc_find_pub(state, pub_id);
    if (slot == PC_NO_SLOT) return (posting_book_answer){.out = POSTING_BOOK_OUT_NONE};
    return posting_book_out_of_message(state->pubs, slot);
}

bool posting_content_is_held(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = state == NULL || post_id == NULL ? PC_NO_SLOT : pc_find_post(state, post_id);
    return slot != PC_NO_SLOT && state->posts[slot].held != 0;
}

void pc_note_held(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = pc_find_post(state, post_id);
    if (slot == PC_NO_SLOT || state->posts[slot].state != EDITORIAL_POST_APPROVED_STATE) return;
    if (posting_book_out_of_text(state->pubs, &state->posts[slot]).out != POSTING_BOOK_OUT_NONE) state->posts[slot].held = 1;
}

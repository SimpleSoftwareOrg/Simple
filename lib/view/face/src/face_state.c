#include <stddef.h>

#include "lib/view/face/src/face_internal.h"

const face_state *face_state_of(const face_states *states, core_str_t word) {
    if (states == NULL || states->rows == NULL) return NULL;
    for (uint32_t index = 0; index < states->count; index++) {
        if (core_str_eq(core_str_from_cstr(states->rows[index].word), word)) return &states->rows[index];
    }
    return NULL;
}

static bool face_state_sound(const face_state *state) {
    if (!face_name_sound(state->word) || !face_line_sound(state->shown, FACE_SHOWN_BYTES)) return false;
    return state->tone >= FACE_NORMAL && state->tone <= FACE_ON_ITS_WAY;
}

static face_fault face_state_beside(const face_states *states, uint32_t place) {
    const face_state *own = &states->rows[place];
    for (uint32_t index = 0; index < place; index++) {
        const face_state *other = &states->rows[index];
        if (face_same(other->word, own->word)) return FACE_STATE_TWICE;
        if (face_same(other->shown, own->shown) && other->tone != own->tone) return FACE_STATE_TONES;
    }
    return FACE_SOUND;
}

face_fault face_states_check(const face_states *states, const char **word) {
    if (word == NULL || states == NULL || states->rows == NULL || states->count == 0) return FACE_STATE_BROKEN;
    for (uint32_t index = 0; index < states->count; index++) {
        face_fault fault = FACE_STATE_BROKEN;
        *word = states->rows[index].word;
        if (face_state_sound(&states->rows[index])) fault = face_state_beside(states, index);
        if (fault != FACE_SOUND) return fault;
    }
    *word = NULL;
    return FACE_SOUND;
}

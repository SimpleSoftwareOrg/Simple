#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/drafting_book/src/drafting_book_internal.h"

void drafting_bump_unapplied(drafting_state *state) {
    if (state != NULL && state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

bool drafting_post_id(const uint8_t event_id[CALENDAR_ID_BYTES], uint8_t channel,
                      const char lang[EDITORIAL_LANG_BYTES], uint8_t out[EDITORIAL_ID_BYTES]) {
    uint8_t input[CALENDAR_ID_BYTES + 1u + EDITORIAL_LANG_BYTES];
    uint8_t digest[SHA256_BYTES];
    if (event_id == NULL || lang == NULL || out == NULL) return false;
    if (channel < 1u || channel > EDITORIAL_CHANNELS_MAX || !drafting_valid_lang(lang)) return false;
    memcpy(input, event_id, CALENDAR_ID_BYTES);
    input[CALENDAR_ID_BYTES] = channel;
    memcpy(input + CALENDAR_ID_BYTES + 1u, lang, EDITORIAL_LANG_BYTES);
    if (!sha256_of(input, sizeof input, digest)) return false;
    memcpy(out, digest, EDITORIAL_ID_BYTES);
    return true;
}

drafting_slot drafting_find_event_slot(const drafting_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    if (state == NULL || event_id == NULL) return (drafting_slot){0, false};
    for (size_t index = 0; index < DRAFTING_EVENTS_CAP; index++) {
        if (state->events[index].used != 0 && memcmp(state->events[index].event_id, event_id, CALENDAR_ID_BYTES) == 0)
            return (drafting_slot){index, true};
    }
    return (drafting_slot){0, false};
}

drafting_slot drafting_find_post_slot(const drafting_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    if (state == NULL || post_id == NULL) return (drafting_slot){0, false};
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        if (state->posts[index].used != 0 && memcmp(state->posts[index].post_id, post_id, EDITORIAL_ID_BYTES) == 0)
            return (drafting_slot){index, true};
    }
    return (drafting_slot){0, false};
}

drafting_slot drafting_find_pub_slot(const drafting_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    if (state == NULL || pub_id == NULL) return (drafting_slot){0, false};
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        if (state->pubs[index].used != 0 && memcmp(state->pubs[index].pub_id, pub_id, EDITORIAL_ID_BYTES) == 0)
            return (drafting_slot){index, true};
    }
    return (drafting_slot){0, false};
}
bool drafting_text_is_asked(const drafting_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const drafting_slot slot = drafting_find_pub_slot(state, pub_id);
    return slot.found && state->pubs[slot.index].state == EDITORIAL_PUB_LIVE_STATE &&
           (state->pubs[slot.index].attention_mask & DRAFTING_PUB_CHANGED) != 0;
}
bool drafting_text_is_settled(const drafting_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision) {
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        const drafting_pub *pub = &state->pubs[index];
        if (pub->used == 0 || pub->state != EDITORIAL_PUB_LIVE_STATE || pub->revision != revision) continue;
        if (memcmp(pub->post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        return (pub->attention_mask & (DRAFTING_PUB_ANSWERED | DRAFTING_PUB_CHANGED)) == DRAFTING_PUB_ANSWERED;
    }
    return false;
}
bool drafting_post_has_live(const drafting_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision) {
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        const drafting_pub *pub = &state->pubs[index];
        if (pub->used == 0 || pub->state != EDITORIAL_PUB_LIVE_STATE || pub->revision != revision) continue;
        if (memcmp(pub->post_id, post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

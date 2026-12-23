#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/drafting/src/drafting_internal.h"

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

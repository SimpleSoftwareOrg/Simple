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

uint16_t drafting_event_cut_mask(const drafting_event *event) {
    uint32_t mask = 0;
    if (event == NULL) return 0;
    if (event->has_content != 0) mask = (uint32_t)event->cut_fields & CALENDAR_CONTENT_CUT_MASK;
    if (event->has_tickets != 0 && event->tickets_cut != 0) mask |= CALENDAR_CUT_TICKETS;
    if (event->has_images != 0 && event->images_cut != 0) mask |= CALENDAR_CUT_IMAGES;
    return drafting_u16_of(mask);
}

uint16_t drafting_cut_mask_for_lang(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES]) {
    return draft_form_language_cut(drafting_event_cut_mask(event), drafting_is_bg(lang));
}

static bool has_content_text_len(const drafting_event *event) {
    uint32_t sum = (uint32_t)event->djs_bytes + event->description_en_bytes + event->description_bg_bytes +
                   event->short_description_en_bytes + event->short_description_bg_bytes +
                   event->dress_code_bytes + event->dress_code_bg_bytes;
    return event->has_content != 0 && sum > 0;
}

bool drafting_has_field_lengths(const drafting_event *event) {
    if (event == NULL) return false;
    if (has_content_text_len(event)) return true;
    return event->has_tickets != 0 && event->tickets_count > 0;
}

static bool content_lengths_valid(const calendar_event_content_set *event, uint32_t *sum) {
    if (event->djs_bytes > CALENDAR_DJS_MAX || event->description_en_bytes > CALENDAR_DESCRIPTION_EN_MAX ||
        event->description_bg_bytes > CALENDAR_DESCRIPTION_BG_MAX ||
        event->short_description_en_bytes > CALENDAR_SHORT_DESCRIPTION_EN_MAX ||
        event->short_description_bg_bytes > CALENDAR_SHORT_DESCRIPTION_BG_MAX ||
        event->dress_code_bytes > CALENDAR_DRESS_CODE_MAX ||
        event->dress_code_bg_bytes > CALENDAR_DRESS_CODE_BG_MAX) return false;
    *sum = (uint32_t)event->djs_bytes + event->description_en_bytes + event->description_bg_bytes +
           event->short_description_en_bytes + event->short_description_bg_bytes +
           event->dress_code_bytes + event->dress_code_bg_bytes;
    return true;
}

bool drafting_split_content(const calendar_event_content_set *event, ev_bytes tail,
                            drafting_content_parts *parts) {
    uint32_t sum = 0;
    const char *cursor;
    if (!content_lengths_valid(event, &sum) || !drafting_valid_tail(sum, tail)) return false;
    cursor = tail.bytes != NULL ? (const char *)tail.bytes : "";
    parts->djs = cursor; cursor += event->djs_bytes;
    parts->description_en = cursor; cursor += event->description_en_bytes;
    parts->description_bg = cursor; cursor += event->description_bg_bytes;
    parts->short_description_en = cursor; cursor += event->short_description_en_bytes;
    parts->short_description_bg = cursor; cursor += event->short_description_bg_bytes;
    parts->dress_code = cursor; cursor += event->dress_code_bytes;
    parts->dress_code_bg = cursor;
    return true;
}

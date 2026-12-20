#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/drafting/src/drafting_internal.h"

uint8_t drafting_u8_of(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t result = 0;
    memcpy(&result, &masked, sizeof result);
    return result;
}

uint16_t drafting_u16_of(uint32_t value) {
    uint32_t masked = value & 0xFFFFu;
    uint16_t result = 0;
    memcpy(&result, &masked, sizeof result);
    return result;
}

uint32_t drafting_u32_from_size(size_t value) {
    uint32_t result = 0;
    if (value > UINT32_MAX) return UINT32_MAX;
    memcpy(&result, &value, sizeof result);
    return result;
}

int64_t drafting_time_us_to_utc(int64_t time_us) {
    int64_t seconds = time_us / 1000000;
    if (time_us < 0 && (time_us % 1000000) != 0) seconds -= 1;
    return seconds;
}

bool drafting_is_zero(const void *bytes, size_t len) {
    const uint8_t *data = bytes;
    for (size_t index = 0; index < len; index++) {
        if (data[index] != 0) return false;
    }
    return true;
}

bool drafting_valid_lang(const char lang[EDITORIAL_LANG_BYTES]) {
    unsigned char first = (unsigned char)lang[0];
    unsigned char second = (unsigned char)lang[1];
    return first >= 'a' && first <= 'z' && second >= 'a' && second <= 'z';
}

bool drafting_is_bg(const char lang[EDITORIAL_LANG_BYTES]) {
    return lang != NULL && lang[0] == 'b' && lang[1] == 'g';
}

bool drafting_valid_variant(const char *variant, size_t len) {
    if (variant == NULL || len == 0 || len > CALENDAR_IMAGE_VARIANT_MAX) return false;
    for (size_t index = 0; index < len; index++) {
        unsigned char byte = (unsigned char)variant[index];
        bool ok_char = (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '-';
        if (!ok_char) return false;
    }
    return true;
}

static size_t utf8_two(const unsigned char *bytes, size_t len, size_t offset) {
    return offset + 2u <= len && (bytes[offset + 1u] & 0xC0u) == 0x80u ? 2u : 0u;
}

static size_t utf8_three(const unsigned char *bytes, size_t len, size_t offset) {
    unsigned char lead = bytes[offset];
    unsigned char second;
    if (offset + 3u > len) return 0u;
    second = bytes[offset + 1u];
    if ((lead == 0xE0u && second < 0xA0u) || (lead == 0xEDu && second > 0x9Fu)) return 0u;
    if ((second & 0xC0u) != 0x80u || (bytes[offset + 2u] & 0xC0u) != 0x80u) return 0u;
    return 3u;
}

static size_t utf8_four(const unsigned char *bytes, size_t len, size_t offset) {
    unsigned char lead = bytes[offset];
    unsigned char second;
    if (offset + 4u > len) return 0u;
    second = bytes[offset + 1u];
    if ((lead == 0xF0u && second < 0x90u) || (lead == 0xF4u && second > 0x8Fu)) return 0u;
    if ((second & 0xC0u) != 0x80u || (bytes[offset + 2u] & 0xC0u) != 0x80u) return 0u;
    return (bytes[offset + 3u] & 0xC0u) == 0x80u ? 4u : 0u;
}

static size_t utf8_step(const unsigned char *bytes, size_t len, size_t offset) {
    unsigned char lead = bytes[offset];
    if (lead < 0x80u) return 1u;
    if (lead >= 0xC2u && lead <= 0xDFu) return utf8_two(bytes, len, offset);
    if (lead >= 0xE0u && lead <= 0xEFu) return utf8_three(bytes, len, offset);
    if (lead >= 0xF0u && lead <= 0xF4u) return utf8_four(bytes, len, offset);
    return 0u;
}

size_t drafting_utf8_prefix(const char *bytes, size_t len, size_t limit) {
    const unsigned char *raw = (const unsigned char *)bytes;
    size_t bound = len < limit ? len : limit;
    size_t offset = 0;
    if (bytes == NULL || bound == 0) return 0;
    while (offset < bound) {
        size_t width = utf8_step(raw, bound, offset);
        if (width == 0 || raw[offset] == 0) break;
        offset += width;
    }
    return offset;
}

void drafting_bump_unapplied(drafting_state *state) {
    if (state != NULL && state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

bool drafting_valid_tail(uint32_t expected, ev_bytes tail) {
    return tail.len == expected && (tail.len == 0 || tail.bytes != NULL);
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
    uint32_t full = drafting_event_cut_mask(event);
    uint32_t keep = (uint32_t)CALENDAR_CUT_DJS | CALENDAR_CUT_TICKETS | CALENDAR_CUT_IMAGES;
    if (drafting_is_bg(lang)) {
        keep |= (uint32_t)CALENDAR_CUT_DESCRIPTION_BG | CALENDAR_CUT_SHORT_DESCRIPTION_BG | CALENDAR_CUT_DRESS_CODE_BG;
    } else {
        keep |= (uint32_t)CALENDAR_CUT_DESCRIPTION_EN | CALENDAR_CUT_SHORT_DESCRIPTION_EN | CALENDAR_CUT_DRESS_CODE;
    }
    return drafting_u16_of(full & keep);
}

static uint32_t used_content_bits(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES]) {
    uint32_t used = 0u;
    if (event->has_content == 0) return 0u;
    if (event->djs_bytes > 0) used |= CALENDAR_CUT_DJS;
    if (drafting_is_bg(lang)) {
        if (event->description_bg_bytes > 0) used |= CALENDAR_CUT_DESCRIPTION_BG;
        if (event->short_description_bg_bytes > 0) used |= CALENDAR_CUT_SHORT_DESCRIPTION_BG;
        if (event->dress_code_bg_bytes > 0) used |= CALENDAR_CUT_DRESS_CODE_BG;
        return used;
    }
    if (event->description_en_bytes > 0) used |= CALENDAR_CUT_DESCRIPTION_EN;
    if (event->short_description_en_bytes > 0) used |= CALENDAR_CUT_SHORT_DESCRIPTION_EN;
    if (event->dress_code_bytes > 0) used |= CALENDAR_CUT_DRESS_CODE;
    return used;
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

uint16_t drafting_used_fields(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES],
                              uint8_t image_count) {
    uint32_t used = 0u;
    if (event == NULL || lang == NULL || !drafting_valid_lang(lang)) return 0u;
    used = used_content_bits(event, lang);
    if (event->has_tickets != 0 && event->tickets_count > 0) used |= CALENDAR_CUT_TICKETS;
    if (image_count > 0) used |= CALENDAR_CUT_IMAGES;
    return drafting_u16_of(used);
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

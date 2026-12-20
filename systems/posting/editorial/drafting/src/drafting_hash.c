#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/drafting/src/drafting_internal.h"

static bool image_before(const drafting_event *event, uint8_t left, uint8_t right) {
    if (event->images[left].order != event->images[right].order) {
        return event->images[left].order < event->images[right].order;
    }
    return left < right;
}

void drafting_sort_image_order(const drafting_event *event, uint8_t ordered[CALENDAR_IMAGES_MAX], uint8_t *count) {
    uint8_t total = event->has_images != 0 ? event->images_count : 0;
    if (total > CALENDAR_IMAGES_MAX) total = CALENDAR_IMAGES_MAX;
    for (uint8_t index = 0; index < total; index++) ordered[index] = index;
    for (uint8_t outer = 1; outer < total; outer++) {
        uint8_t item = ordered[outer];
        uint8_t inner = outer;
        while (inner > 0 && image_before(event, item, ordered[inner - 1u])) {
            ordered[inner] = ordered[inner - 1u];
            inner -= 1u;
        }
        ordered[inner] = item;
    }
    *count = total;
}

uint8_t drafting_select_images(const drafting_event *event, char out[EDITORIAL_IMAGES_BYTES],
                               uint8_t ordered[CALENDAR_IMAGES_MAX]) {
    uint8_t total = 0;
    uint8_t picked = 0;
    memset(out, 0, EDITORIAL_IMAGES_BYTES);
    if (event == NULL) return 0;
    drafting_sort_image_order(event, ordered, &total);
    for (uint8_t index = 0; index < total && picked < EDITORIAL_IMAGES_MAX; index++) {
        const calendar_image_row *row = &event->images[ordered[index]];
        if (!drafting_valid_variant(row->variant, row->var_len)) continue;
        memcpy(out + (size_t)picked * EDITORIAL_IMAGE_NAME_BYTES, row->variant, row->var_len);
        picked += 1u;
    }
    return picked;
}

static bool chain_digest(uint8_t acc[SHA256_BYTES], const uint8_t item[SHA256_BYTES]) {
    uint8_t pair[SHA256_BYTES * 2u];
    memcpy(pair, acc, SHA256_BYTES);
    memcpy(pair + SHA256_BYTES, item, SHA256_BYTES);
    return sha256_of(pair, sizeof pair, acc);
}

static bool hash_text_into(uint8_t acc[SHA256_BYTES], const char *bytes, size_t len, size_t cap) {
    uint8_t part[SHA256_BYTES];
    size_t safe = len <= cap ? len : cap;
    return sha256_of(safe > 0 ? bytes : "", safe, part) && chain_digest(acc, part);
}

static bool hash_core_into(uint8_t acc[SHA256_BYTES], const drafting_event *event) {
    uint8_t buf[CALENDAR_ID_BYTES + 21u];
    uint8_t part[SHA256_BYTES];
    memset(buf, 0, sizeof buf);
    memcpy(buf, event->event_id, CALENDAR_ID_BYTES);
    if (event->has_core != 0) {
        memcpy(buf + 16, &event->core.start_utc, 8);
        memcpy(buf + 24, &event->core.end_utc, 8);
        buf[32] = event->core.brand;
        buf[33] = event->core.extra_brands;
        buf[34] = event->core.status;
        buf[35] = event->core.kind;
        buf[36] = event->core.flags;
    }
    return sha256_of(buf, sizeof buf, part) && chain_digest(acc, part);
}

static bool hash_tickets_into(uint8_t acc[SHA256_BYTES], const drafting_event *event) {
    uint8_t count = event->has_tickets != 0 ? event->tickets_count : 0;
    uint8_t header[2] = {count, event->has_tickets != 0 ? event->tickets_cut : 0};
    uint8_t part[SHA256_BYTES];
    uint8_t item[SHA256_BYTES];
    if (count > CALENDAR_TICKETS_MAX) count = CALENDAR_TICKETS_MAX;
    if (!sha256_of(header, sizeof header, part)) return false;
    for (uint8_t index = 0; index < count; index++) {
        if (!sha256_of(&event->tickets[index], sizeof event->tickets[index], item)) return false;
        if (!chain_digest(part, item)) return false;
    }
    return chain_digest(acc, part);
}

static bool hash_images_into(uint8_t acc[SHA256_BYTES], const drafting_event *event) {
    uint8_t ordered[CALENDAR_IMAGES_MAX];
    uint8_t count = 0;
    uint8_t header[2] = {0, event->has_images != 0 ? event->images_cut : 0};
    uint8_t part[SHA256_BYTES];
    uint8_t item[SHA256_BYTES];
    drafting_sort_image_order(event, ordered, &count);
    header[0] = count;
    if (!sha256_of(header, sizeof header, part)) return false;
    for (uint8_t index = 0; index < count; index++) {
        if (!sha256_of(&event->images[ordered[index]], sizeof event->images[0], item)) return false;
        if (!chain_digest(part, item)) return false;
    }
    return chain_digest(acc, part);
}

static bool hash_en_content(uint8_t acc[SHA256_BYTES], const drafting_event *event) {
    if (event->has_content == 0) {
        return hash_text_into(acc, "", 0, 0) && hash_text_into(acc, "", 0, 0) &&
               hash_text_into(acc, "", 0, 0) && hash_text_into(acc, "", 0, 0);
    }
    return hash_text_into(acc, event->djs, event->djs_bytes, CALENDAR_DJS_MAX) &&
           hash_text_into(acc, event->description_en, event->description_en_bytes, CALENDAR_DESCRIPTION_EN_MAX) &&
           hash_text_into(acc, event->short_description_en, event->short_description_en_bytes,
                          CALENDAR_SHORT_DESCRIPTION_EN_MAX) &&
           hash_text_into(acc, event->dress_code, event->dress_code_bytes, CALENDAR_DRESS_CODE_MAX);
}

static bool hash_bg_content(uint8_t acc[SHA256_BYTES], const drafting_event *event) {
    if (event->has_content == 0) {
        return hash_text_into(acc, "", 0, 0) && hash_text_into(acc, "", 0, 0) &&
               hash_text_into(acc, "", 0, 0) && hash_text_into(acc, "", 0, 0);
    }
    return hash_text_into(acc, event->djs, event->djs_bytes, CALENDAR_DJS_MAX) &&
           hash_text_into(acc, event->description_bg, event->description_bg_bytes, CALENDAR_DESCRIPTION_BG_MAX) &&
           hash_text_into(acc, event->short_description_bg, event->short_description_bg_bytes,
                          CALENDAR_SHORT_DESCRIPTION_BG_MAX) &&
           hash_text_into(acc, event->dress_code_bg, event->dress_code_bg_bytes, CALENDAR_DRESS_CODE_BG_MAX);
}

static bool hash_head_and_meta(uint8_t acc[SHA256_BYTES], const drafting_event *event,
                               const char lang[EDITORIAL_LANG_BYTES]) {
    uint8_t tail[4];
    uint16_t cut_mask = drafting_cut_mask_for_lang(event, lang);
    memcpy(tail, &cut_mask, sizeof cut_mask);
    memcpy(tail + 2, lang, EDITORIAL_LANG_BYTES);
    return sha256_of(tail, sizeof tail, acc) && hash_core_into(acc, event) &&
           hash_text_into(acc, event->name, event->name_len, CALENDAR_TEXT_MAX) &&
           hash_text_into(acc, event->slug, event->slug_len, CALENDAR_TEXT_MAX);
}

bool drafting_source_hash(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES],
                          uint8_t out[EDITORIAL_HASH_BYTES]) {
    uint8_t acc[SHA256_BYTES];
    bool content_ok;
    if (event == NULL || lang == NULL || out == NULL || !drafting_valid_lang(lang)) return false;
    if (!hash_head_and_meta(acc, event, lang)) return false;
    content_ok = drafting_is_bg(lang) ? hash_bg_content(acc, event) : hash_en_content(acc, event);
    if (!content_ok || !hash_tickets_into(acc, event) || !hash_images_into(acc, event)) return false;
    memcpy(out, acc, EDITORIAL_HASH_BYTES);
    return true;
}

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posts/src/posts_internal.h"

enum {
    HASH_V1_JOIN_BYTES = 69,
    HASH_V2_TAG_BYTES = 9,
    HASH_V2_JOIN_BYTES = 78,
    HASH_IMAGE_ITEM_BYTES = 67
};

static const uint8_t POSTS_HASH_V2_TAG[HASH_V2_TAG_BYTES] = {
    'P', 'O', 'S', 'T', 'H', 'A', 'S', 'H', 2u
};

bool posts_is_zero(const void *bytes, size_t len) {
    const uint8_t *data = bytes;
    for (size_t index = 0; index < len; index++) {
        if (data[index] != 0) return false;
    }
    return true;
}

bool posts_valid_state(uint8_t state) {
    return state >= EDITORIAL_POST_DRAFT && state <= EDITORIAL_POST_WITHDRAWN_STATE;
}

bool posts_valid_lang(const char lang[EDITORIAL_LANG_BYTES]) {
    unsigned char first = (unsigned char)lang[0];
    unsigned char second = (unsigned char)lang[1];
    bool first_ok = first >= (unsigned char)'a' && first <= (unsigned char)'z';
    bool second_ok = second >= (unsigned char)'a' && second <= (unsigned char)'z';
    return first_ok && second_ok;
}

bool posts_valid_image_char(unsigned char byte) {
    bool lower = byte >= (unsigned char)'a' && byte <= (unsigned char)'z';
    bool digit = byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
    return lower || digit || byte == (unsigned char)'-';
}

static bool valid_image_slot(const char slot[EDITORIAL_IMAGE_NAME_BYTES]) {
    size_t used = 0;
    while (used < EDITORIAL_IMAGE_NAME_BYTES && slot[used] != 0) {
        if (!posts_valid_image_char((unsigned char)slot[used])) return false;
        used++;
    }
    if (used == 0) return false;
    return posts_is_zero(slot + used, EDITORIAL_IMAGE_NAME_BYTES - used);
}

bool posts_valid_images(const char images[EDITORIAL_IMAGES_BYTES], uint8_t image_count) {
    size_t rest_offset = (size_t)image_count * EDITORIAL_IMAGE_NAME_BYTES;
    if (image_count > EDITORIAL_IMAGES_MAX) return false;
    for (uint8_t idx = 0; idx < image_count; idx++) {
        if (!valid_image_slot(images + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES)) return false;
    }
    return posts_is_zero(images + rest_offset, EDITORIAL_IMAGES_BYTES - rest_offset);
}

static bool valid_draft_bounds(const editorial_post_drafted *draft, uint8_t *reason) {
    if (draft->channel < 1 || draft->channel > EDITORIAL_CHANNELS_MAX) {
        *reason = EDITORIAL_REJECTED_BAD_CHANNEL;
        return false;
    }
    if (draft->text_bytes > EDITORIAL_TEXT_MAX) {
        *reason = EDITORIAL_REJECTED_TOO_LONG;
        return false;
    }
    if (draft->image_count > EDITORIAL_IMAGES_MAX) {
        *reason = EDITORIAL_REJECTED_TOO_MANY_IMAGES;
        return false;
    }
    return true;
}

static bool valid_draft_meta(const editorial_post_drafted *draft) {
    if (posts_is_zero(draft->post_id, EDITORIAL_ID_BYTES)) return false;
    if (posts_is_zero(draft->event_id, EDITORIAL_ID_BYTES)) return false;
    if (draft->brand < 1 || draft->brand > EDITORIAL_BRANDS_MAX) return false;
    if (draft->kind > EDITORIAL_KIND_MAX) return false;
    if (draft->origin != EDITORIAL_ORIGIN_SYSTEM && draft->origin != EDITORIAL_ORIGIN_PERSON) return false;
    if (!posts_is_zero(draft->reserved, sizeof draft->reserved)) return false;
    return posts_valid_lang(draft->lang);
}

bool posts_valid_draft_fields(const editorial_post_drafted *draft, const char *text, uint8_t *reason) {
    if (!valid_draft_bounds(draft, reason)) return false;
    if (draft->text_bytes > 0 && text == NULL) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    if (!valid_draft_meta(draft) || !posts_valid_images(draft->images, draft->image_count)) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    return true;
}

bool posts_reject_with(editorial_rejected *rejected, const uint8_t subject[EDITORIAL_ID_BYTES], uint8_t reason) {
    memset(rejected, 0, sizeof *rejected);
    if (subject != NULL) memcpy(rejected->subject, subject, EDITORIAL_ID_BYTES);
    rejected->reason = reason;
    return false;
}

static bool hash_parts_valid(const posts_content_ref *content) {
    if (content == NULL) return false;
    if (content->text_bytes > EDITORIAL_TEXT_MAX || content->image_count > EDITORIAL_IMAGES_MAX) return false;
    if (content->text_bytes > 0 && content->text == NULL) return false;
    if (content->image_count > 0 && content->images == NULL) return false;
    return true;
}

static void put_le16(uint8_t out[2], uint16_t value) {
    uint32_t low = (uint32_t)value & 0xFFu;
    uint32_t high = ((uint32_t)value >> 8) & 0xFFu;
    memcpy(out, &low, 1u);
    memcpy(out + 1u, &high, 1u);
}

static size_t slot_name_len(const char *slot) {
    size_t used = 0;
    while (used < EDITORIAL_IMAGE_NAME_BYTES && slot[used] != 0) used += 1u;
    return used;
}

static size_t write_len_le16(uint8_t *dst, size_t len) {
    uint16_t narrowed = 0;
    uint8_t raw[2];
    memcpy(&narrowed, &len, sizeof narrowed);
    put_le16(raw, narrowed);
    memcpy(dst, raw, 2u);
    return 2u;
}

static bool hash_one_image_v2(const posts_content_ref *content, uint8_t idx, uint8_t out[SHA256_BYTES]) {
    uint8_t item[HASH_IMAGE_ITEM_BYTES];
    const char *name = content->images + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
    size_t name_len = slot_name_len(name);
    core_str_t url = content->image_urls != NULL ? content->image_urls[idx] : (core_str_t){NULL, 0};
    uint8_t name_byte = 0;
    if (url.len > CALENDAR_IMAGE_URL_MAX || (url.len > 0 && url.ptr == NULL)) return false;
    if (!sha256_of(name, name_len, item + 1u)) return false;
    if (!sha256_of(url.len > 0 ? url.ptr : "", url.len, item + 35u)) return false;
    memcpy(&name_byte, &name_len, sizeof name_byte);
    item[0] = name_byte;
    (void)write_len_le16(item + 33u, url.len);
    return sha256_of(item, sizeof item, out);
}

static bool hash_images_v2(const posts_content_ref *content, uint8_t out[SHA256_BYTES]) {
    uint8_t count = content->image_count;
    uint8_t pair[SHA256_BYTES * 2u];
    uint8_t item[SHA256_BYTES];
    if (!sha256_of(&count, 1u, out)) return false;
    for (uint8_t idx = 0; idx < count; idx++) {
        if (!hash_one_image_v2(content, idx, item)) return false;
        memcpy(pair, out, SHA256_BYTES);
        memcpy(pair + SHA256_BYTES, item, SHA256_BYTES);
        if (!sha256_of(pair, sizeof pair, out)) return false;
    }
    return true;
}

bool posts_content_hash_legacy(const posts_content_ref *content, uint8_t out[EDITORIAL_HASH_BYTES]) {
    uint8_t text_digest[SHA256_BYTES];
    uint8_t images_digest[SHA256_BYTES];
    uint8_t joined[HASH_V1_JOIN_BYTES];
    uint8_t raw_len[2];
    if (out == NULL || !hash_parts_valid(content)) return false;
    if (!sha256_of(content->text, content->text_bytes, text_digest)) return false;
    if (!sha256_of(content->images, (size_t)content->image_count * EDITORIAL_IMAGE_NAME_BYTES, images_digest)) {
        return false;
    }
    put_le16(raw_len, content->text_bytes);
    memcpy(joined, text_digest, SHA256_BYTES);
    memcpy(joined + SHA256_BYTES, images_digest, SHA256_BYTES);
    joined[64] = content->image_count;
    joined[65] = raw_len[0];
    joined[66] = raw_len[1];
    memcpy(joined + 67, content->lang, EDITORIAL_LANG_BYTES);
    return sha256_of(joined, sizeof joined, out);
}

bool posts_content_hash(const posts_content_ref *content, uint8_t out[EDITORIAL_HASH_BYTES]) {
    uint8_t joined[HASH_V2_JOIN_BYTES];
    uint8_t raw_len[2];
    if (out == NULL || !hash_parts_valid(content)) return false;
    if (!sha256_of(content->text, content->text_bytes, joined + 9u)) return false;
    if (!hash_images_v2(content, joined + 41u)) return false;
    put_le16(raw_len, content->text_bytes);
    memcpy(joined, POSTS_HASH_V2_TAG, HASH_V2_TAG_BYTES);
    joined[73] = content->image_count;
    joined[74] = raw_len[0];
    joined[75] = raw_len[1];
    memcpy(joined + 76u, content->lang, EDITORIAL_LANG_BYTES);
    return sha256_of(joined, sizeof joined, out);
}

static void fill_entry_content_ref(const posts_state *state, size_t slot, const core_str_t *urls,
                                   posts_content_ref *ref) {
    const posts_entry *entry = &state->entries[slot];
    memset(ref, 0, sizeof *ref);
    ref->text = state->texts[slot];
    ref->text_bytes = entry->text_bytes;
    ref->image_count = entry->image_count;
    ref->images = entry->images;
    ref->image_urls = urls;
    ref->lang[0] = entry->lang[0];
    ref->lang[1] = entry->lang[1];
}

bool posts_entry_hash_legacy(const posts_state *state, size_t slot, uint8_t out[EDITORIAL_HASH_BYTES]) {
    posts_content_ref ref;
    fill_entry_content_ref(state, slot, NULL, &ref);
    return posts_content_hash_legacy(&ref, out);
}

bool posts_entry_hash(const posts_state *state, size_t slot, uint8_t out[EDITORIAL_HASH_BYTES]) {
    core_str_t urls[EDITORIAL_IMAGES_MAX];
    posts_content_ref ref;
    posts_resolve_image_urls(state, &state->entries[slot], urls);
    fill_entry_content_ref(state, slot, urls, &ref);
    return posts_content_hash(&ref, out);
}

bool posts_entry_hash_for(const posts_state *state, size_t slot, uint8_t version,
                          uint8_t out[EDITORIAL_HASH_BYTES]) {
    if (version == POSTS_HASH_V1) return posts_entry_hash_legacy(state, slot, out);
    return posts_entry_hash(state, slot, out);
}

bool posts_post_content_hash(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                             uint8_t out[EDITORIAL_HASH_BYTES]) {
    posts_slot slot = posts_find_slot(state, post_id);
    if (!slot.found || out == NULL) return false;
    return posts_entry_hash(state, slot.index, out);
}

bool posts_cut_blocks_entry(const posts_entry *entry, const posts_cut_check *check) {
    uint32_t known = POSTS_USED_FIELDS_KNOWN_MASK;
    uint32_t unknown_bits;
    if (check->cut_mask == 0) return false;
    unknown_bits = (uint32_t)check->cut_mask & ~known;
    if (unknown_bits != 0) return true;
    if (check->has_used_fields != 0) return (check->cut_mask & check->used_fields) != 0;
    if (entry != NULL && entry->has_used_fields != 0) return (check->cut_mask & entry->used_fields) != 0;
    return true;
}

bool posts_approval_intact(const posts_state *state, size_t slot) {
    const posts_entry *entry = &state->entries[slot];
    uint8_t computed[EDITORIAL_HASH_BYTES];
    if (entry->approver == 0) return false;
    if (!posts_entry_hash_for(state, slot, entry->hash_version, computed)) return false;
    if (entry->hash_version != POSTS_HASH_V1 &&
        memcmp(computed, entry->content_hash, EDITORIAL_HASH_BYTES) != 0) {
        return false;
    }
    return memcmp(computed, entry->approved_hash, EDITORIAL_HASH_BYTES) == 0;
}

bool posts_can_draft(uint8_t state, uint8_t actor) {
    if (actor != POSTS_ACTOR_SYSTEM && actor != POSTS_ACTOR_PERSON) return false;
    if (state == EDITORIAL_POST_WITHDRAWN_STATE) return actor == POSTS_ACTOR_PERSON;
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE ||
           state == EDITORIAL_POST_REJECTED_STATE;
}

bool posts_can_stale(uint8_t state, uint8_t actor) {
    if (actor != POSTS_ACTOR_SYSTEM) return false;
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_APPROVED_STATE ||
           state == EDITORIAL_POST_SCHEDULED_STATE;
}

bool posts_can_approve(uint8_t state, uint8_t actor) {
    return actor == POSTS_ACTOR_PERSON && state == EDITORIAL_POST_DRAFT;
}

bool posts_can_reject(uint8_t state, uint8_t actor) {
    if (actor != POSTS_ACTOR_SYSTEM && actor != POSTS_ACTOR_PERSON) return false;
    return state == EDITORIAL_POST_DRAFT;
}

bool posts_can_withdraw(uint8_t state, uint8_t actor) {
    if (actor != POSTS_ACTOR_SYSTEM && actor != POSTS_ACTOR_PERSON) return false;
    if (state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE) return true;
    return state == EDITORIAL_POST_APPROVED_STATE || state == EDITORIAL_POST_SCHEDULED_STATE;
}

bool posts_can_schedule(uint8_t state, uint8_t actor) {
    if (state == EDITORIAL_POST_APPROVED_STATE) {
        return actor == POSTS_ACTOR_SYSTEM || actor == POSTS_ACTOR_PERSON;
    }
    if (state == EDITORIAL_POST_SCHEDULED_STATE) return actor == POSTS_ACTOR_PERSON;
    return false;
}

static const char *reason_text_tail(uint8_t reason) {
    switch (reason) {
    case EDITORIAL_REJECTED_CUT_FIELD:
        return "source event has a cut field and cannot be approved";
    case EDITORIAL_REJECTED_BAD_TRANSITION:
        return "transition is not allowed for the current post state";
    case EDITORIAL_REJECTED_BAD_RULE:
        return "request violates an editorial rule";
    default:
        return "unknown rejection reason";
    }
}

const char *posts_reason_text(uint8_t reason) {
    switch (reason) {
    case POSTS_NO_REASON:
        return "ok";
    case EDITORIAL_REJECTED_FULL:
        return "posts list is full";
    case EDITORIAL_REJECTED_BAD_CHANNEL:
        return "channel must be between 1 and 16";
    case EDITORIAL_REJECTED_TOO_LONG:
        return "text exceeds 8192 bytes";
    case EDITORIAL_REJECTED_TOO_MANY_IMAGES:
        return "too many images (max 4)";
    default:
        return reason_text_tail(reason);
    }
}

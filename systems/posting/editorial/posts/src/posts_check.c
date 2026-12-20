#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posts/src/posts_internal.h"

enum { HASH_JOIN_BYTES = 69 };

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

static bool valid_image_char(unsigned char byte) {
    bool lower = byte >= (unsigned char)'a' && byte <= (unsigned char)'z';
    bool digit = byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
    return lower || digit || byte == (unsigned char)'-';
}

static bool valid_image_slot(const char slot[EDITORIAL_IMAGE_NAME_BYTES]) {
    size_t used = 0;
    while (used < EDITORIAL_IMAGE_NAME_BYTES && slot[used] != 0) {
        if (!valid_image_char((unsigned char)slot[used])) return false;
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

bool posts_content_hash(const posts_content_ref *content, uint8_t out[EDITORIAL_HASH_BYTES]) {
    uint8_t text_digest[SHA256_BYTES];
    uint8_t images_digest[SHA256_BYTES];
    uint8_t joined[HASH_JOIN_BYTES];
    uint8_t raw_len[2];
    if (out == NULL || !hash_parts_valid(content)) return false;
    if (!sha256_of(content->text, content->text_bytes, text_digest)) return false;
    if (!sha256_of(content->images, (size_t)content->image_count * EDITORIAL_IMAGE_NAME_BYTES, images_digest)) {
        return false;
    }
    memcpy(raw_len, &content->text_bytes, sizeof raw_len);
    memcpy(joined, text_digest, SHA256_BYTES);
    memcpy(joined + SHA256_BYTES, images_digest, SHA256_BYTES);
    joined[64] = content->image_count;
    joined[65] = raw_len[0];
    joined[66] = raw_len[1];
    memcpy(joined + 67, content->lang, EDITORIAL_LANG_BYTES);
    return sha256_of(joined, sizeof joined, out);
}

bool posts_entry_hash(const posts_state *state, size_t slot, uint8_t out[EDITORIAL_HASH_BYTES]) {
    const posts_entry *entry = &state->entries[slot];
    posts_content_ref ref;
    memset(&ref, 0, sizeof ref);
    ref.text = state->texts[slot];
    ref.text_bytes = entry->text_bytes;
    ref.image_count = entry->image_count;
    ref.images = entry->images;
    ref.lang[0] = entry->lang[0];
    ref.lang[1] = entry->lang[1];
    return posts_content_hash(&ref, out);
}

bool posts_approval_intact(const posts_state *state, size_t slot) {
    const posts_entry *entry = &state->entries[slot];
    uint8_t computed[EDITORIAL_HASH_BYTES];
    if (entry->approver == 0) return false;
    if (!posts_entry_hash(state, slot, computed)) return false;
    if (memcmp(computed, entry->content_hash, EDITORIAL_HASH_BYTES) != 0) return false;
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

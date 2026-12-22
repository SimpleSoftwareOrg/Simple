#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

enum {
    HASH_JOIN_BYTES = 69,
    HASH_V2_TAG_BYTES = 9,
    HASH_V2_JOIN_BYTES = 78,
    HASH_IMAGE_ITEM_BYTES = 67
};

static const uint8_t PC_HASH_V2_TAG[HASH_V2_TAG_BYTES] = {
    'P', 'O', 'S', 'T', 'H', 'A', 'S', 'H', 2u
};

static bool pc_content_hash(const posting_content_post *post, uint8_t dest[EDITORIAL_HASH_BYTES]) {
    uint8_t text_digest[SHA256_BYTES];
    uint8_t images_digest[SHA256_BYTES];
    uint8_t joined[HASH_JOIN_BYTES];
    uint8_t raw_len[2];
    if (post == NULL || dest == NULL || post->text_bytes > EDITORIAL_TEXT_MAX ||
        post->image_count > EDITORIAL_IMAGES_MAX) return false;
    if (!sha256_of(post->text, post->text_bytes, text_digest)) return false;
    if (!sha256_of(post->images, (size_t)post->image_count * EDITORIAL_IMAGE_NAME_BYTES, images_digest)) return false;
    memcpy(raw_len, &post->text_bytes, sizeof raw_len);
    memcpy(joined, text_digest, SHA256_BYTES);
    memcpy(joined + SHA256_BYTES, images_digest, SHA256_BYTES);
    joined[64] = post->image_count;
    joined[65] = raw_len[0];
    joined[66] = raw_len[1];
    memcpy(joined + 67, post->lang, EDITORIAL_LANG_BYTES);
    return sha256_of(joined, sizeof joined, dest);
}

static void pc_put_le16(uint8_t out[2], uint16_t value) {
    uint32_t low = (uint32_t)value & 0xFFu;
    uint32_t high = ((uint32_t)value >> 8) & 0xFFu;
    memcpy(out, &low, 1u);
    memcpy(out + 1u, &high, 1u);
}

static const calendar_image_row *pc_resolved_row(const posting_content_event *event,
                                                 const char *slot, size_t vlen) {
    if (event == NULL || event->has_images == 0 || vlen == 0) return NULL;
    return pc_find_image_by_variant(event, slot, vlen);
}

static bool pc_hash_one_image_v2(const posting_content_post *post, const posting_content_event *event,
                                 uint8_t idx, uint8_t out[SHA256_BYTES]) {
    uint8_t item[HASH_IMAGE_ITEM_BYTES];
    const char *slot = post->images + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
    size_t vlen = pc_slot_variant_len(slot);
    const calendar_image_row *row = pc_resolved_row(event, slot, vlen);
    uint16_t url_len = (row != NULL && row->url_len <= CALENDAR_IMAGE_URL_MAX) ? row->url_len : 0u;
    uint8_t vbyte = 0;
    if (!sha256_of(slot, vlen, item + 1u)) return false;
    if (!sha256_of(url_len > 0 ? row->url : "", url_len, item + 35u)) return false;
    memcpy(&vbyte, &vlen, sizeof vbyte);
    item[0] = vbyte;
    pc_put_le16(item + 33u, url_len);
    return sha256_of(item, sizeof item, out);
}

static bool pc_hash_images_v2(const posting_content_post *post, const posting_content_event *event,
                              uint8_t out[SHA256_BYTES]) {
    uint8_t count = post->image_count;
    uint8_t pair[SHA256_BYTES * 2u];
    uint8_t item[SHA256_BYTES];
    if (!sha256_of(&count, 1u, out)) return false;
    for (uint8_t idx = 0; idx < count; idx++) {
        if (!pc_hash_one_image_v2(post, event, idx, item)) return false;
        memcpy(pair, out, SHA256_BYTES);
        memcpy(pair + SHA256_BYTES, item, SHA256_BYTES);
        if (!sha256_of(pair, sizeof pair, out)) return false;
    }
    return true;
}

static bool pc_content_hash_v2(const posting_content_post *post, const posting_content_event *event,
                               uint8_t dest[EDITORIAL_HASH_BYTES]) {
    uint8_t joined[HASH_V2_JOIN_BYTES];
    uint8_t raw_len[2];
    if (post == NULL || dest == NULL || post->text_bytes > EDITORIAL_TEXT_MAX ||
        post->image_count > EDITORIAL_IMAGES_MAX) return false;
    if (!sha256_of(post->text, post->text_bytes, joined + 9u)) return false;
    if (!pc_hash_images_v2(post, event, joined + 41u)) return false;
    pc_put_le16(raw_len, post->text_bytes);
    memcpy(joined, PC_HASH_V2_TAG, HASH_V2_TAG_BYTES);
    joined[73] = post->image_count;
    joined[74] = raw_len[0];
    joined[75] = raw_len[1];
    memcpy(joined + 76u, post->lang, EDITORIAL_LANG_BYTES);
    return sha256_of(joined, sizeof joined, dest);
}

bool pc_post_hash_ok(const posting_content_post *post, const posting_content_event *event) {
    uint8_t digest[EDITORIAL_HASH_BYTES];
    if (pc_content_hash_v2(post, event, digest) &&
        memcmp(digest, post->approved_hash, EDITORIAL_HASH_BYTES) == 0) {
        return true;
    }
    return pc_content_hash(post, digest) &&
           memcmp(digest, post->approved_hash, EDITORIAL_HASH_BYTES) == 0;
}

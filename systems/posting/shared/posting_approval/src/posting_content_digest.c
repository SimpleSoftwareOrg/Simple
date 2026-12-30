#include "lib/base/core/bytes.h"
#include "systems/posting/shared/posting_approval/posting_content_digest.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"

enum {
    DIGEST_TAG_BYTES = 9,
    DIGEST_JOIN_TEXT_AT = DIGEST_TAG_BYTES,
    DIGEST_JOIN_IMAGES_AT = DIGEST_JOIN_TEXT_AT + SHA256_BYTES,
    DIGEST_JOIN_IMAGE_COUNT_AT = DIGEST_JOIN_IMAGES_AT + SHA256_BYTES,
    DIGEST_JOIN_TEXT_LEN_AT = DIGEST_JOIN_IMAGE_COUNT_AT + 1,
    DIGEST_JOIN_LANG_AT = DIGEST_JOIN_TEXT_LEN_AT + sizeof(uint16_t),
    DIGEST_JOIN_BYTES = DIGEST_JOIN_LANG_AT + POSTING_APPROVAL_LANG_BYTES,
    DIGEST_ITEM_NAME_AT = 1,
    DIGEST_ITEM_URL_LEN_AT = DIGEST_ITEM_NAME_AT + SHA256_BYTES,
    DIGEST_ITEM_URL_AT = DIGEST_ITEM_URL_LEN_AT + sizeof(uint16_t),
    DIGEST_IMAGE_ITEM_BYTES = DIGEST_ITEM_URL_AT + SHA256_BYTES,
    DIGEST_URL_MAX_BYTES = 256
};

_Static_assert(DIGEST_JOIN_BYTES == 78 && DIGEST_IMAGE_ITEM_BYTES == 67, "the bytes under stored digests keep their places");

static const uint8_t DIGEST_TAG[DIGEST_TAG_BYTES] = {
    'P', 'O', 'S', 'T', 'H', 'A', 'S', 'H', 2u
};

static bool digest_parts_valid(const posting_approval_content *content) {
    if (content == NULL) return false;
    if (content->text_bytes > POSTING_APPROVAL_TEXT_MAX || content->image_count > POSTING_APPROVAL_IMAGES_MAX) return false;
    if (content->text_bytes > 0 && content->text == NULL) return false;
    if (content->image_count > 0 && content->images == NULL) return false;
    return true;
}

static size_t digest_name_len(const char *slot) {
    size_t used = 0;
    while (used < POSTING_APPROVAL_IMAGE_NAME_BYTES && slot[used] != 0) used += 1u;
    return used;
}

static bool digest_one_image(const posting_approval_content *content, uint8_t idx, uint8_t out[SHA256_BYTES]) {
    uint8_t item[DIGEST_IMAGE_ITEM_BYTES];
    const char *name = content->images + (size_t)idx * POSTING_APPROVAL_IMAGE_NAME_BYTES;
    size_t name_len = digest_name_len(name);
    core_str_t url = content->image_urls != NULL ? content->image_urls[idx] : (core_str_t){NULL, 0};
    uint8_t name_byte = 0;
    if (url.len > DIGEST_URL_MAX_BYTES || (url.len > 0 && url.ptr == NULL)) return false;
    if (!sha256_of(name, name_len, item + DIGEST_ITEM_NAME_AT)) return false;
    if (!sha256_of(url.len > 0 ? url.ptr : "", url.len, item + DIGEST_ITEM_URL_AT)) return false;
    memcpy(&name_byte, &name_len, sizeof name_byte);
    item[0] = name_byte;
    core_store_le16(item + DIGEST_ITEM_URL_LEN_AT, url.len & UINT16_MAX);
    return sha256_of(item, sizeof item, out);
}

static bool digest_images(const posting_approval_content *content, uint8_t out[SHA256_BYTES]) {
    uint8_t count = content->image_count;
    uint8_t pair[SHA256_BYTES * 2u];
    uint8_t item[SHA256_BYTES];
    if (!sha256_of(&count, 1u, out)) return false;
    for (uint8_t idx = 0; idx < count; idx++) {
        if (!digest_one_image(content, idx, item)) return false;
        memcpy(pair, out, SHA256_BYTES);
        memcpy(pair + SHA256_BYTES, item, SHA256_BYTES);
        if (!sha256_of(pair, sizeof pair, out)) return false;
    }
    return true;
}

bool posting_approval_content_hash(const posting_approval_content *content, uint8_t out[POSTING_APPROVAL_CONTENT_BYTES]) {
    uint8_t joined[DIGEST_JOIN_BYTES];
    if (out == NULL || !digest_parts_valid(content)) return false;
    if (!sha256_of(content->text, content->text_bytes, joined + DIGEST_JOIN_TEXT_AT)) return false;
    if (!digest_images(content, joined + DIGEST_JOIN_IMAGES_AT)) return false;
    memcpy(joined, DIGEST_TAG, DIGEST_TAG_BYTES);
    joined[DIGEST_JOIN_IMAGE_COUNT_AT] = content->image_count;
    core_store_le16(joined + DIGEST_JOIN_TEXT_LEN_AT, content->text_bytes);
    memcpy(joined + DIGEST_JOIN_LANG_AT, content->lang, POSTING_APPROVAL_LANG_BYTES);
    return sha256_of(joined, sizeof joined, out);
}

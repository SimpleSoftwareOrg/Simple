#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posts_checks/posts_checks.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void posts_checks_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void posts_checks_fuzz_copy(void *dst, size_t cap, const uint8_t *data, size_t size) {
    size_t bound = size < cap ? size : cap;
    if (bound > 0) memcpy(dst, data, bound);
}

static void posts_checks_fuzz_strings(const uint8_t *data, size_t size) {
    static char images[128];
    char lang[2] = {0, 0};
    uint8_t count = size > 0 ? (uint8_t)(data[0] % 6u) : 0u;
    if (size > 0) {
        (void)posts_valid_state(data[0]);
        (void)posts_valid_image_char((unsigned char)data[0]);
        lang[0] = (char)data[0];
    }
    if (size > 1) lang[1] = (char)data[1];
    (void)posts_valid_lang(lang);
    (void)posts_is_zero(data, size > 8u ? 8u : size);
    memset(images, 0, sizeof images);
    posts_checks_fuzz_copy(images, sizeof images, data, size);
    if (posts_valid_images(images, count)) posts_checks_fuzz_require(count <= 4u);
}

static void posts_checks_fuzz_draft(const uint8_t *data, size_t size) {
    editorial_post_drafted draft;
    uint8_t reason = 0;
    bool valid;
    memset(&draft, 0, sizeof draft);
    posts_checks_fuzz_copy(&draft, sizeof draft, data, size);
    valid = posts_valid_draft_fields(&draft, "sample", &reason);
    if (valid) {
        posts_checks_fuzz_require(draft.channel >= 1u && draft.channel <= 16u);
        posts_checks_fuzz_require(draft.text_bytes <= 8192u);
        posts_checks_fuzz_require(draft.image_count <= 4u);
    } else {
        posts_checks_fuzz_require(reason >= 2u && reason <= 7u);
    }
}

static void posts_checks_fuzz_urls(core_str_t urls[4], const uint8_t *data, size_t size, uint8_t image_count) {
    static char url_storage[4][256];
    for (size_t index = 0; index < image_count; index++) {
        size_t url_len = size > index ? (size_t)data[index] : 0u;
        if (url_len > 256u) url_len = 256u;
        memset(url_storage[index], 'b', sizeof url_storage[index]);
        memcpy(url_storage[index], "https://", 8u);
        urls[index] = (core_str_t){url_storage[index], url_len};
    }
}

static void posts_checks_fuzz_hash(const uint8_t *data, size_t size) {
    static char text[256];
    static char images[128];
    core_str_t urls[4];
    posts_content_ref ref;
    uint8_t digest_a[32];
    uint8_t digest_b[32];
    size_t text_len = size < sizeof text ? size : sizeof text;
    uint8_t image_count = size > 0 ? (uint8_t)(data[0] % 5u) : 0u;
    memset(text, 'a', sizeof text);
    memset(images, 0, sizeof images);
    memset(urls, 0, sizeof urls);
    posts_checks_fuzz_copy(text, sizeof text, data, size);
    posts_checks_fuzz_copy(images, sizeof images, data, size);
    posts_checks_fuzz_urls(urls, data, size, image_count);
    memset(&ref, 0, sizeof ref);
    ref.text = text;
    ref.text_bytes = (uint16_t)text_len;
    ref.image_count = image_count;
    ref.images = images;
    ref.image_urls = urls;
    ref.lang[0] = 'e';
    ref.lang[1] = 'n';
    posts_checks_fuzz_require(posts_content_hash(&ref, digest_a));
    posts_checks_fuzz_require(posts_content_hash_legacy(&ref, digest_b));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    posts_checks_fuzz_strings(data, size);
    posts_checks_fuzz_draft(data, size);
    posts_checks_fuzz_hash(data, size);
    return 0;
}

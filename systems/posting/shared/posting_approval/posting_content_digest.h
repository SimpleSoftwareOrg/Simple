#ifndef SYSTEMS_POSTING_SHARED_POSTING_APPROVAL_POSTING_CONTENT_DIGEST_H
#define SYSTEMS_POSTING_SHARED_POSTING_APPROVAL_POSTING_CONTENT_DIGEST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    POSTING_APPROVAL_CONTENT_BYTES = 32,
    POSTING_APPROVAL_TEXT_MAX = 8192,
    POSTING_APPROVAL_IMAGES_MAX = 4,
    POSTING_APPROVAL_IMAGE_NAME_BYTES = 32,
    POSTING_APPROVAL_LANG_BYTES = 2
};

typedef struct posting_approval_content {
    const char *text;
    uint16_t text_bytes;
    uint8_t image_count;
    uint8_t reserved;
    const char *images;
    const core_str_t *image_urls;
    char lang[POSTING_APPROVAL_LANG_BYTES];
    uint8_t pad[6];
} posting_approval_content;

__attribute__((warn_unused_result)) bool posting_approval_content_hash(const posting_approval_content *content, uint8_t out[POSTING_APPROVAL_CONTENT_BYTES]);

#endif

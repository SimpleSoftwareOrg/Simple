#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_LEFT_POSTING_LEFT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_LEFT_POSTING_LEFT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_order/posting_order.h"
#include "systems/posting/editorial/posting_sheets/posting_sheets.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { POSTING_LEFT_WORK_BYTES = POSTING_CONTENT_POSTS_CAP * 5 + 8192 };

typedef struct posting_left_index {
    const posting_sheets_viewer *viewer;
    const unsigned char *work;
    uint32_t count;
    uint32_t reserved;
} posting_left_index;

void posting_left_init(const posting_sheets_viewer *viewer, unsigned char *work, posting_left_index *left);
__attribute__((warn_unused_result)) uint8_t posting_left_word(const posting_left_index *left, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t state);
__attribute__((warn_unused_result)) bool posting_left_skip(const void *ctx, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_left_key(const posting_left_index *left, uint32_t slot, posting_order_key *key);

#endif

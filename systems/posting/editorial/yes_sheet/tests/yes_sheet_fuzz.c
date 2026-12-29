#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/yes_sheet/yes_sheet.h"

enum { YES_SHEET_FUZZ_HEAD = 20, YES_SHEET_FUZZ_GUARD = 16 };

static unsigned char yes_sheet_fuzz_place[ROWS_TAIL_MAX + YES_SHEET_FUZZ_GUARD];
static posts_state yes_sheet_fuzz_posts;
static posting_content_state yes_sheet_fuzz_content;

static void yes_sheet_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void yes_sheet_fuzz_seed(const uint8_t *data, uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posts_entry *entry = &yes_sheet_fuzz_posts.entries[0];
    memset(&yes_sheet_fuzz_posts, 0, sizeof yes_sheet_fuzz_posts);
    memset(&yes_sheet_fuzz_content, 0, sizeof yes_sheet_fuzz_content);
    yes_sheet_fuzz_posts.count = 1u;
    entry->state = (uint8_t)(data[0] % 7u);
    entry->reason = data[1];
    entry->yes_person = (uint32_t)data[1] | ((uint32_t)data[2] << 8u);
    entry->yes_us = (int64_t)data[3] - 1;
    memcpy(entry->post_id, data + 4u, 16u);
    if ((data[7] & 4u) != 0u) entry->post_id[0] = data[0];
    memcpy(post_id, entry->post_id, EDITORIAL_ID_BYTES);
    if ((data[7] & 1u) != 0u) memset(post_id, 0, EDITORIAL_ID_BYTES);
}

static uint32_t yes_sheet_fuzz_capacity(const uint8_t *data) {
    return data[6] == 0u ? ROWS_TAIL_MAX : (uint32_t)data[6] * 16u + data[7];
}

static void yes_sheet_fuzz_check(const unsigned char *place, uint32_t bytes, uint32_t capacity) {
    rows_data opened;
    rows_place bad = {0};
    if (bytes > capacity || !rows_data_open(&opened, place, bytes, &yes_sheet_table)) abort();
    if (rows_data_unnamed(&opened, &bad) || rows_data_idless(&opened, &bad)) abort();
    for (uint32_t index = 0u; index < YES_SHEET_FUZZ_GUARD; index++) {
        yes_sheet_fuzz_require(place[capacity + index] == 0x5au);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    uint32_t capacity;
    uint32_t bytes = 0u;
    if (size < YES_SHEET_FUZZ_HEAD) return 0;
    yes_sheet_fuzz_seed(data, post_id);
    capacity = yes_sheet_fuzz_capacity(data);
    memset(yes_sheet_fuzz_place + capacity, 0x5a, YES_SHEET_FUZZ_GUARD);
    const yes_sheet_ask ask = {.posts = &yes_sheet_fuzz_posts, .content = &yes_sheet_fuzz_content, .post_id = post_id,
                               .hides_person = (data[7] & 2u) != 0u};
    if (!yes_sheet_collect(&ask, yes_sheet_fuzz_place, capacity, &bytes) && bytes != 0u) abort();
    yes_sheet_fuzz_check(yes_sheet_fuzz_place, bytes, capacity);
    return 0;
}

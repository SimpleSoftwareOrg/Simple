#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posts/tests/posts_match_kit.h"
#include "systems/posting/foreign/posting_foreign.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { MATCH_FUZZ_STEP = 32, MATCH_FUZZ_STEPS = 12 };

static pictures_kit_list match_fuzz_list;

static void match_fuzz_need(bool holds) {
    if (!holds) abort();
}

static void match_fuzz_fill(const uint8_t *data, bool has_event) {
    static const char *const names[] = {"square", "wide", "poster", "square"};
    static const char *const addresses[] = {"https://media.example.test/a.jpg", "https://media.example.test/b.jpg",
                                            "https://other.example.test/a.jpg", "http://media.example.test/a.jpg"};
    uint8_t event_id[EDITORIAL_ID_BYTES];
    pictures_kit_id(event_id, 1, has_event);
    pictures_kit_start(&match_fuzz_list, event_id);
    for (size_t row = 0; row < data[1] % 7u; row++) {
        pictures_kit_add(&match_fuzz_list, names[data[2 + row] % 4u], addresses[(data[2 + row] >> 2) % 16u % 4u]);
    }
    for (size_t index = 10; index + 2 < MATCH_FUZZ_STEP && index < 10 + 3 * (size_t)(data[9] % 4u); index += 3) {
        size_t offset = (((size_t)data[index] << 8) | data[index + 1]) % 640u;
        match_fuzz_list.bytes[offset] = data[index + 2];
    }
}

static void match_fuzz_step(const uint8_t *data) {
    bool has_event = (data[0] & 1u) != 0;
    posts_match_refused refused;
    match_fuzz_fill(data, has_event);
    refused = posts_match_list(has_event ? POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET : EDITORIAL_POST_IMAGES_SET, &match_fuzz_list);
    match_fuzz_need(refused.posts == refused.content && refused.posts <= 1u);
    match_fuzz_need(posts_match_same_hash(1) && posts_match_same_hash(2));
    match_fuzz_need(memcmp(&test_state.pictures, &posts_match_content.pictures, sizeof test_state.pictures) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    posts_match_reset();
    match_fuzz_need(posts_match_post(1, 1, 1, false) && posts_match_post(2, 1, 1, true));
    for (size_t step = 0; step < MATCH_FUZZ_STEPS && (step + 1u) * MATCH_FUZZ_STEP <= size; step++) {
        match_fuzz_step(data + step * MATCH_FUZZ_STEP);
    }
    return 0;
}

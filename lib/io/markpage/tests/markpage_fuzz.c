#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "lib/io/markpage/tests/markpage_kit.h"

enum { GUARD = 64, NOTES_MOST = 8, MODES = 3 };

typedef struct source {
    const uint8_t *data;
    size_t left;
} source;

static unsigned char around[GUARD + MARKPAGE_BYTES];
static unsigned char *const memory = around + GUARD;
static unsigned char room[MARKPAGE_NOTE_BYTES];
static unsigned char pattern[MARKPAGE_KIT_MOST];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t take(source *from) {
    if (from->left == 0) return 0;
    from->left--;
    return *from->data++;
}

static uint32_t take_pair(source *from) {
    uint32_t high = take(from);
    return high * 256 + take(from);
}

static void raw_page(source *from) {
    size_t count = from->left < MARKPAGE_BYTES ? from->left : MARKPAGE_BYTES;
    if (count > 0) memcpy(memory, from->data, count);
    from->left = 0;
}

static void put_notes(source *from) {
    markpage page;
    uint32_t notes = take(from) % (NOTES_MOST + 1);
    markpage_sim(&page, memory);
    for (uint32_t index = 0; index < notes; index++) {
        uint32_t count = take_pair(from) % (MARKPAGE_NOTE_BYTES + 1);
        markpage_kit_fill(pattern, take(from), count);
        require(markpage_put(&page, pattern, count));
    }
}

static void place_notes(source *from) {
    uint32_t sides = 1 + take(from) % 2;
    for (uint32_t index = 0; index < sides; index++) {
        uint32_t side = (take(from) + index) % 2;
        uint64_t number = take(from);
        uint32_t count;
        if (take(from) % 4 == 0) number = INT64_MAX - number;
        if (take(from) % 4 == 0) number += 1ull << 63;
        count = take_pair(from) % (MARKPAGE_KIT_MOST + 1);
        if (take(from) % 4 != 0) count %= MARKPAGE_NOTE_BYTES + 2;
        markpage_kit_fill(pattern, take(from), count);
        markpage_kit_place(memory, side, &(markpage_kit_note){.bytes = pattern, .number = number, .count = count});
    }
}

static void change_bytes(source *from) {
    while (from->left >= 3) {
        uint32_t where = take_pair(from) % MARKPAGE_BYTES;
        memory[where] = take(from) & 0xFFu;
    }
}

static void any_bytes_are_no_note_or_a_whole_one(void) {
    markpage page;
    markpage_kit_note judged = markpage_kit_judge(memory);
    markpage_sim(&page, memory);
    require(page.number == judged.number);
    require(markpage_get(&page, room, sizeof room) == judged.count);
    require(judged.count == 0 || memcmp(room, judged.bytes, judged.count) == 0);
    require(markpage_put(&page, "new", 3));
    markpage_sim(&page, memory);
    require(markpage_get(&page, room, sizeof room) == 3 && memcmp(room, "new", 3) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    source from = {.data = data, .left = size};
    uint32_t mode = take(&from) % MODES;
    memset(memory, 0, MARKPAGE_BYTES);
    if (mode == 0) raw_page(&from);
    if (mode == 1) put_notes(&from);
    if (mode == 2) place_notes(&from);
    change_bytes(&from);
    any_bytes_are_no_note_or_a_whole_one();
    return 0;
}

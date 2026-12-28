#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/face/lead/lead.h"
#include "lib/fmt/jutf8/jutf8.h"

enum {
    LEAD_FUZZ_TEXT_MAX = 512,
    LEAD_FUZZ_FIELDS = 14
};

typedef struct lead_fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t offset;
} lead_fuzz_cursor;

static lead_facts lead_fuzz_facts;
static char lead_fuzz_one[LEAD_LINE_BYTES];
static char lead_fuzz_two[LEAD_LINE_BYTES];
static char lead_fuzz_pool[LEAD_FUZZ_FIELDS][LEAD_FUZZ_TEXT_MAX + 1u];

static void lead_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t lead_fuzz_byte(lead_fuzz_cursor *cursor) {
    uint8_t value = 0;
    if (cursor->offset >= cursor->size) return 0;
    value = cursor->data[cursor->offset];
    cursor->offset += 1u;
    return value;
}

static core_str_t lead_fuzz_text(lead_fuzz_cursor *cursor, size_t slot) {
    size_t want = (size_t)lead_fuzz_byte(cursor) + ((size_t)(lead_fuzz_byte(cursor) & 1u) << 8u);
    if (want > cursor->size - cursor->offset) want = cursor->size - cursor->offset;
    if (want > LEAD_FUZZ_TEXT_MAX) want = LEAD_FUZZ_TEXT_MAX;
    if (want > 0) memcpy(lead_fuzz_pool[slot], cursor->data + cursor->offset, want);
    lead_fuzz_pool[slot][want] = '\0';
    cursor->offset += want;
    return (core_str_t){want > 0 ? lead_fuzz_pool[slot] : NULL, want};
}

static void lead_fuzz_check_clean(const char *text, size_t capacity) {
    unsigned char copy[LEAD_LINE_BYTES];
    size_t len = 0;
    size_t place = 0;
    lead_fuzz_require(memchr(text, '\0', capacity) != NULL);
    len = strlen(text);
    memcpy(copy, text, len);
    while (place < len) {
        size_t step = json_utf8_seq_len(copy + place, len - place);
        lead_fuzz_require(step > 0);
        if (step == 1) lead_fuzz_require(copy[place] >= 0x20u && copy[place] != 0x7Fu);
        if (step > 1 && json_utf8_hidden(copy + place, step)) {
            lead_fuzz_require(json_utf8_in_emoji(copy, len, place));
        }
        place += step;
    }
}

static void lead_fuzz_check_line(core_str_t first, core_str_t second, bool require_dot) {
    lead_fuzz_require(first.len == second.len);
    lead_fuzz_require(memcmp(lead_fuzz_one, lead_fuzz_two, sizeof lead_fuzz_one) == 0);
    lead_fuzz_check_clean(lead_fuzz_one, sizeof lead_fuzz_one);
    if (first.len > 0) {
        lead_fuzz_require(first.ptr == lead_fuzz_one);
        if (require_dot) lead_fuzz_require(lead_fuzz_one[first.len - 1u] == '.');
    } else {
        lead_fuzz_require(lead_fuzz_one[0] == '\0');
    }
}

static int64_t lead_fuzz_i64(lead_fuzz_cursor *cursor) {
    uint64_t value = 0;
    for (uint32_t shift = 0; shift < 64u; shift += 8u) {
        value |= (uint64_t)lead_fuzz_byte(cursor) << shift;
    }
    return (int64_t)value;
}

static void lead_fuzz_fill_texts(lead_fuzz_cursor *cursor) {
    lead_fuzz_facts.event.name = lead_fuzz_text(cursor, 0);
    lead_fuzz_facts.event.from = lead_fuzz_text(cursor, 1);
    lead_fuzz_facts.event.until = lead_fuzz_text(cursor, 2);
    lead_fuzz_facts.event.day_words = lead_fuzz_text(cursor, 9);
    lead_fuzz_facts.shift.place = lead_fuzz_text(cursor, 3);
    lead_fuzz_facts.shift.from = lead_fuzz_text(cursor, 4);
    lead_fuzz_facts.shift.until = lead_fuzz_text(cursor, 5);
    lead_fuzz_facts.shift.other = lead_fuzz_text(cursor, 6);
    lead_fuzz_facts.next.name = lead_fuzz_text(cursor, 7);
    lead_fuzz_facts.next.day_words = lead_fuzz_text(cursor, 8);
    lead_fuzz_facts.next.from = lead_fuzz_text(cursor, 10);
    lead_fuzz_facts.next.until = lead_fuzz_text(cursor, 11);
    lead_fuzz_facts.next.full_day = lead_fuzz_text(cursor, 12);
    lead_fuzz_facts.cancelled_name = lead_fuzz_text(cursor, 13);
}

static void lead_fuzz_fill(lead_fuzz_cursor *cursor) {
    uint8_t flags = lead_fuzz_byte(cursor);
    memset(&lead_fuzz_facts, 0, sizeof lead_fuzz_facts);
    lead_fuzz_facts.events_known = (flags & 1u) != 0;
    lead_fuzz_facts.event.is_running = (flags & 2u) != 0;
    lead_fuzz_facts.event.is_earlier = (flags & 4u) != 0;
    lead_fuzz_facts.event.has_clock = (flags & 8u) != 0;
    lead_fuzz_facts.next.has_full = (flags & 16u) != 0;
    lead_fuzz_facts.event.start_utc = lead_fuzz_i64(cursor);
    lead_fuzz_facts.event.now_utc = lead_fuzz_i64(cursor);
    lead_fuzz_facts.more = lead_fuzz_byte(cursor);
    lead_fuzz_facts.over = lead_fuzz_byte(cursor);
    lead_fuzz_facts.shift.state = lead_fuzz_byte(cursor);
    lead_fuzz_fill_texts(cursor);
}

static void lead_fuzz_check_all(void) {
    core_str_t first = lead_put_name(&lead_fuzz_facts, lead_fuzz_one);
    core_str_t second = lead_put_name(&lead_fuzz_facts, lead_fuzz_two);
    lead_fuzz_check_line(first, second, false);
    first = lead_put_when(&lead_fuzz_facts, lead_fuzz_one);
    second = lead_put_when(&lead_fuzz_facts, lead_fuzz_two);
    lead_fuzz_check_line(first, second, false);
    first = lead_put_opens(&lead_fuzz_facts, lead_fuzz_one);
    second = lead_put_opens(&lead_fuzz_facts, lead_fuzz_two);
    lead_fuzz_check_line(first, second, false);
    first = lead_put_first(&lead_fuzz_facts, lead_fuzz_one);
    second = lead_put_first(&lead_fuzz_facts, lead_fuzz_two);
    lead_fuzz_check_line(first, second, true);
    first = lead_put_second(&lead_fuzz_facts, lead_fuzz_one);
    second = lead_put_second(&lead_fuzz_facts, lead_fuzz_two);
    lead_fuzz_check_line(first, second, true);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    lead_fuzz_cursor cursor = {.data = data, .size = size, .offset = 0};
    lead_fuzz_fill(&cursor);
    lead_fuzz_check_all();
    if (lead_fuzz_facts.shift.state != LEAD_SHIFT_NONE) {
        lead_fuzz_require(strcmp(lead_fuzz_one, "You do not work tonight.") != 0);
    }
    return 0;
}

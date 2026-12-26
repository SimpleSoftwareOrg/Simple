#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/face/lead/lead.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { LEAD_FUZZ_TEXT_MAX = 512 };

typedef struct lead_fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t offset;
} lead_fuzz_cursor;

static lead_facts lead_fuzz_facts;
static lead_words lead_fuzz_one;
static lead_words lead_fuzz_two;
static char lead_fuzz_pool[LEAD_EVENTS_MAX * 3u + 5u][LEAD_FUZZ_TEXT_MAX + 1u];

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

static void lead_fuzz_check_done(const lead_words *words, uint8_t state) {
    size_t first_len = strlen(words->first);
    size_t second_len = strlen(words->second);
    lead_fuzz_check_clean(words->name, sizeof words->name);
    lead_fuzz_check_clean(words->first, sizeof words->first);
    lead_fuzz_check_clean(words->second, sizeof words->second);
    if (first_len > 0) lead_fuzz_require(words->first[first_len - 1u] == '.');
    if (second_len > 0) lead_fuzz_require(words->second[second_len - 1u] == '.');
    if (state != LEAD_SHIFT_NONE) lead_fuzz_require(strcmp(words->second, "You do not work tonight.") != 0);
}

static void lead_fuzz_fill(lead_fuzz_cursor *cursor) {
    size_t slot = 0;
    memset(&lead_fuzz_facts, 0, sizeof lead_fuzz_facts);
    lead_fuzz_facts.count = lead_fuzz_byte(cursor) % 10u;
    lead_fuzz_facts.events_left = lead_fuzz_byte(cursor);
    lead_fuzz_facts.events_known = (lead_fuzz_byte(cursor) & 1u) != 0;
    for (uint32_t index = 0; index < lead_fuzz_facts.count && index < LEAD_EVENTS_MAX; index++) {
        uint8_t flags = lead_fuzz_byte(cursor);
        lead_fuzz_facts.events[index].name = lead_fuzz_text(cursor, slot++);
        lead_fuzz_facts.events[index].from = lead_fuzz_text(cursor, slot++);
        lead_fuzz_facts.events[index].until = lead_fuzz_text(cursor, slot++);
        lead_fuzz_facts.events[index].is_running = (flags & 1u) != 0;
        lead_fuzz_facts.events[index].is_over = (flags & 2u) != 0;
    }
    lead_fuzz_facts.shift.state = lead_fuzz_byte(cursor);
    lead_fuzz_facts.shift.event = lead_fuzz_byte(cursor);
    lead_fuzz_facts.shift.place = lead_fuzz_text(cursor, slot++);
    lead_fuzz_facts.shift.from = lead_fuzz_text(cursor, slot++);
    lead_fuzz_facts.shift.until = lead_fuzz_text(cursor, slot++);
    lead_fuzz_facts.next.name = lead_fuzz_text(cursor, slot++);
    lead_fuzz_facts.next.day_words = lead_fuzz_text(cursor, slot++);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    lead_fuzz_cursor cursor = {.data = data, .size = size, .offset = 0};
    lead_result first = LEAD_DONE;
    lead_result second = LEAD_DONE;
    lead_fuzz_fill(&cursor);
    first = lead_write(&lead_fuzz_facts, &lead_fuzz_one);
    second = lead_write(&lead_fuzz_facts, &lead_fuzz_two);
    lead_fuzz_require(first == second);
    lead_fuzz_require(memcmp(&lead_fuzz_one, &lead_fuzz_two, sizeof lead_fuzz_one) == 0);
    lead_fuzz_require(lead_fuzz_one.result == first);
    if (first != LEAD_DONE) {
        lead_fuzz_require(lead_fuzz_one.name[0] == '\0' && lead_fuzz_one.first[0] == '\0' && lead_fuzz_one.second[0] == '\0');
        lead_fuzz_require(lead_fuzz_one.event == LEAD_NO_EVENT);
        return 0;
    }
    lead_fuzz_check_done(&lead_fuzz_one, lead_fuzz_facts.shift.state);
    return 0;
}

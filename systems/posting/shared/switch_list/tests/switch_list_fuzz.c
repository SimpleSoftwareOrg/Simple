#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/switch_list/switch_list.h"

typedef struct switch_list_fuzz_facts {
    const switch_list_item *items;
    uint32_t count;
    uint8_t is_reversed;
    uint8_t reserved[3];
} switch_list_fuzz_facts;

static switch_list_item switch_list_fuzz_items[64];
static char switch_list_fuzz_text[64][64];
static char switch_list_fuzz_output[256];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint8_t switch_list_fuzz_pick(const uint8_t *data, size_t size, size_t index) {
    if (size == 0) return 0;
    return data[index % size];
}

static uint64_t switch_list_fuzz_number(const uint8_t *data, size_t size, size_t start) {
    uint64_t value = 0;
    for (uint32_t byte = 0; byte < 8u; byte++) {
        uint64_t piece = switch_list_fuzz_pick(data, size, start + byte);
        piece <<= byte * 8u;
        value |= piece;
    }
    return value;
}

static uint8_t switch_list_fuzz_choice(const uint8_t *data, size_t size, size_t start, uint32_t limit) {
    uint32_t raw = switch_list_fuzz_pick(data, size, start) % limit;
    uint8_t out = 0;
    memcpy(&out, &raw, 1u);
    return out;
}

static void switch_list_fuzz_fill_text(const uint8_t *data, size_t size, uint32_t index, switch_list_item *item) {
    size_t base = (size_t)index * 32u;
    uint32_t length = switch_list_fuzz_choice(data, size, base + 61u, 32u);
    for (uint32_t byte = 0; byte < length; byte++) {
        uint8_t source = switch_list_fuzz_pick(data, size, base + 62u + byte);
        memcpy(&switch_list_fuzz_text[index][byte], &source, 1u);
    }
    item->text.ptr = switch_list_fuzz_text[index];
    item->text.len = length;
}

static switch_list_item switch_list_fuzz_item(const uint8_t *data, size_t size, uint32_t index) {
    switch_list_item item = {0};
    size_t base = (size_t)index * 32u;
    uint64_t due_bits;
    uint64_t revision_bits;
    uint32_t revision = 0;
    uint32_t kind;
    for (uint32_t byte = 0; byte < SWITCH_LIST_ID_BYTES; byte++) {
        item.post_id[byte] = switch_list_fuzz_pick(data, size, base + byte);
        item.pub_id[byte] = switch_list_fuzz_pick(data, size, base + 16u + byte);
    }
    due_bits = switch_list_fuzz_number(data, size, base + 32u);
    memcpy(&item.due_utc, &due_bits, 8u);
    item.week_sum = switch_list_fuzz_number(data, size, base + 40u);
    revision_bits = switch_list_fuzz_number(data, size, base + 48u);
    memcpy(&revision, &revision_bits, 4u);
    item.revision = revision;
    kind = switch_list_fuzz_choice(data, size, base + 56u, 3u) + 1u;
    memcpy(&item.kind, &kind, 1u);
    item.week = switch_list_fuzz_choice(data, size, base + 57u, 3u);
    item.waits = switch_list_fuzz_choice(data, size, base + 58u, 8u);
    item.is_under_way = switch_list_fuzz_choice(data, size, base + 59u, 2u);
    switch_list_fuzz_fill_text(data, size, index, &item);
    return item;
}

static void switch_list_fuzz_build(const uint8_t *data, size_t size, switch_list_fuzz_facts *facts) {
    uint32_t count = 0;
    *facts = (switch_list_fuzz_facts){0};
    for (uint32_t index = 0; index < 64u; index++) {
        if ((size_t)index * 8u >= size) break;
        switch_list_fuzz_items[index] = switch_list_fuzz_item(data, size, index);
        count = index + 1u;
    }
    facts->items = switch_list_fuzz_items;
    facts->count = count;
}

static bool switch_list_fuzz_read(const void *facts, uint32_t place, switch_list_item *out) {
    const switch_list_fuzz_facts *source = facts;
    uint32_t index = place;
    if (source == NULL || place >= source->count) return false;
    if (source->is_reversed != 0) index = source->count - 1u - place;
    if (index >= source->count) return false;
    *out = source->items[index];
    return true;
}

static void switch_list_fuzz_must(bool holds) {
    if (!holds) __builtin_trap();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static switch_list_fuzz_facts facts;
    switch_list_ask ask = {0};
    switch_list_sum forward;
    switch_list_sum reverse;
    switch_list_text text;
    uint32_t capacity;
    switch_list_fuzz_build(data, size, &facts);
    ask.facts = &facts;
    ask.read = switch_list_fuzz_read;
    ask.tool = "switch_set";
    ask.now_utc = 0;
    ask.places = facts.count;
    ask.channel = switch_list_fuzz_pick(data, size, 0);
    ask.from = switch_list_fuzz_pick(data, size, 1);
    ask.is_code_wrong = switch_list_fuzz_choice(data, size, 2, 2u);
    switch_list_sum_of(&ask, &forward);
    facts.is_reversed = 1u;
    switch_list_sum_of(&ask, &reverse);
    switch_list_fuzz_must(forward.count == reverse.count);
    switch_list_fuzz_must(forward.changed == reverse.changed);
    switch_list_fuzz_must(memcmp(forward.code, reverse.code, SWITCH_LIST_CODE_CHARS) == 0);
    facts.is_reversed = 0;
    capacity = switch_list_fuzz_pick(data, size, 3);
    text = (switch_list_text){switch_list_fuzz_output, capacity, 0, false, {0}};
    switch_list_write(&text, &ask, &forward);
    switch_list_fuzz_must(text.used <= text.cap);
    switch_list_fuzz_must(switch_list_code_fits(&forward, (core_str_t){forward.code, SWITCH_LIST_CODE_CHARS}));
    return 0;
}

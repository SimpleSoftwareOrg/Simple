#include <stddef.h>
#include <string.h>

#include "lib/io/markpage/markpage.h"
#include "lib/io/markpage/src/markpage_internal.h"

enum {
    COUNT_AT = 4,
    NUMBER_AT = 8,
    NOTE_AT = 16,
    PLACE_BYTES = MARKPAGE_BYTES / 2,
    PLACE_MOST = NOTE_AT + MARKPAGE_NOTE_BYTES,
    HALF_BITS = 4,
    HALF_VALUES = 16
};

static const uint64_t last_number = INT64_MAX;

static const uint32_t half_sums[HALF_VALUES] = {0x00000000u, 0x105EC76Fu, 0x20BD8EDEu, 0x30E349B1u, 0x417B1DBCu, 0x5125DAD3u,
                                                0x61C69362u, 0x7198540Du, 0x82F63B78u, 0x92A8FC17u, 0xA24BB5A6u, 0xB21572C9u,
                                                0xC38D26C4u, 0xD3D3E1ABu, 0xE330A81Au, 0xF36E6F75u};

static uint32_t load32(const unsigned char *bytes) {
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

static uint64_t load64(const unsigned char *bytes) {
    return load32(bytes) | (uint64_t)load32(bytes + sizeof(uint32_t)) << 32;
}

static void store32(unsigned char *bytes, uint32_t value) {
    for (uint32_t index = 0; index < sizeof value; index++) bytes[index] = (value >> (8 * index)) & 0xFFu;
}

static void store64(unsigned char *bytes, uint64_t value) {
    for (uint32_t index = 0; index < sizeof value; index++) bytes[index] = (value >> (8 * index)) & 0xFFu;
}

static uint32_t sum_of(const unsigned char *bytes, size_t count) {
    uint32_t sum = UINT32_MAX;
    for (size_t index = 0; index < count; index++) {
        sum ^= bytes[index];
        sum = (sum >> HALF_BITS) ^ half_sums[sum % HALF_VALUES];
        sum = (sum >> HALF_BITS) ^ half_sums[sum % HALF_VALUES];
    }
    return sum ^ UINT32_MAX;
}

static unsigned char *place_of(const markpage *page, uint64_t number) {
    return page->bytes + (number & 1u) * PLACE_BYTES;
}

static uint64_t whole_number(const unsigned char *place, uint32_t side) {
    uint32_t count = load32(place + COUNT_AT);
    uint64_t number = load64(place + NUMBER_AT);
    if (count > MARKPAGE_NOTE_BYTES || number > last_number || (number & 1u) != side) return 0;
    return sum_of(place + COUNT_AT, NOTE_AT - COUNT_AT + (size_t)count) == load32(place) ? number : 0;
}

void markpage_begin(markpage *page) {
    uint64_t even = whole_number(page->bytes, 0);
    uint64_t odd = whole_number(page->bytes + PLACE_BYTES, 1);
    page->number = even > odd ? even : odd;
}

void markpage_sim(markpage *page, unsigned char memory[MARKPAGE_BYTES]) {
    *page = (markpage){.bytes = memory};
    markpage_begin(page);
}

static void write_note(const markpage *page, const void *bytes, uint32_t count) {
    unsigned char place[PLACE_MOST] = {0};
    store32(place + COUNT_AT, count);
    store64(place + NUMBER_AT, page->number);
    if (count > 0) memcpy(place + NOTE_AT, bytes, count);
    store32(place, sum_of(place + COUNT_AT, NOTE_AT - COUNT_AT + (size_t)count));
    memcpy(place_of(page, page->number), place, NOTE_AT + (size_t)count);
}

bool markpage_put(void *context, const void *bytes, uint32_t count) {
    markpage *page = context;
    if (page->bytes == NULL || count > MARKPAGE_NOTE_BYTES || (bytes == NULL && count > 0)) return false;
    if (page->number == last_number) {
        memset(page->bytes, 0, MARKPAGE_BYTES);
        page->number = 0;
    }
    page->number++;
    write_note(page, bytes, count);
    return true;
}

uint32_t markpage_get(void *context, void *bytes, uint32_t cap) {
    const markpage *page = context;
    const unsigned char *place;
    uint32_t count;
    if (page->bytes == NULL || page->number == 0) return 0;
    place = place_of(page, page->number);
    if (whole_number(place, page->number & 1u) != page->number) return 0;
    count = load32(place + COUNT_AT);
    if (count == 0 || count > cap) return 0;
    memcpy(bytes, place + NOTE_AT, count);
    return count;
}

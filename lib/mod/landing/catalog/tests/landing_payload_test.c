#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/catalog/landing_catalog.h"
#include "lib/mod/landing/catalog/tests/landing_kit.h"
#include "lib/rt/evcat/evcat.h"

enum { LONGEST = 224 + 4096, ROOM = LONGEST + 1, ONE_BYTE = 1 };

typedef struct spot {
    const ev_entry *entry;
    const ev_field *field;
    unsigned char *event;
} spot;

static unsigned char bytes[ROOM];

static uint64_t bound(const ev_field *field, bool high) {
    if (!field->bounded) return high ? UINT64_MAX : 0;
    int64_t limit = high ? field->high : field->low;
    return limit < 0 ? UINT64_MAX : (uint64_t)limit;
}

static void put(const ev_field *field, unsigned char *event, uint64_t value) {
    uint32_t width = landing_kit_width(field->scalar);
    for (uint32_t index = 0; index < field->count; index++) landing_kit_put(event + field->offset + index * width, width, value);
}

static uint32_t rows_most(const ev_entry *entry) {
    return entry->tail == EV_TAIL_RECORDS ? entry->tail_max_bytes / entry->tail_record_bytes : 0;
}

static uint32_t tail_bytes(const ev_entry *entry, bool high) {
    uint64_t text = 0;
    for (uint32_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].role == EV_TAIL_PART) text += bound(&entry->fields[index], high);
    }
    return high && entry->tail == EV_TAIL_RECORDS ? entry->tail_max_bytes : text & UINT16_MAX;
}

static uint32_t fill(const ev_entry *entry, bool high) {
    uint32_t rows = high ? rows_most(entry) : 0;
    memset(bytes, 0, sizeof bytes);
    for (uint32_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        put(field, bytes, field->role == EV_TAIL_COUNT ? rows : bound(field, high));
    }
    for (uint32_t row = 0; row < rows; row++) {
        unsigned char *place = bytes + entry->fixed_bytes + row * entry->tail_record_bytes;
        for (uint32_t index = 0; index < entry->tail_field_count; index++) put(&entry->tail_fields[index], place, bound(&entry->tail_fields[index], high));
    }
    return entry->fixed_bytes + tail_bytes(entry, high);
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, bytes, length);
    return layout == EVCAT_VALID ? evcat_values(entry, bytes, length) : layout;
}

static void t_the_smallest_and_the_largest_record_pass(ctest_t *test) {
    uint32_t longest = 0;
    for (uint32_t place = 0; place < LANDING_KIT_ENTRIES; place++) {
        const ev_entry *entry = landing_library.entries[place];
        uint32_t small = fill(entry, false);
        CHECK_EQ_I64(test, verdict(entry, small), EVCAT_VALID);
        CHECK(test, verdict(entry, small - ONE_BYTE) != EVCAT_VALID);
        uint32_t large = fill(entry, true);
        CHECK_EQ_I64(test, verdict(entry, large), EVCAT_VALID);
        CHECK(test, verdict(entry, large + ONE_BYTE) != EVCAT_VALID);
        CHECK_EQ_U64(test, large, evcat_payload_max(entry));
        if (large > longest) longest = large;
    }
    CHECK_EQ_U64(test, longest, LONGEST);
}

static void check_edge(ctest_t *test, const spot *place, bool high) {
    const ev_entry *entry = place->entry;
    const ev_field *field = place->field;
    uint32_t length = entry->fixed_bytes + entry->tail_max_bytes;
    uint64_t edge = bound(field, high);
    uint32_t width = landing_kit_width(field->scalar);
    put(field, place->event, edge);
    CHECK_EQ_I64(test, verdict(entry, length), EVCAT_VALID);
    uint64_t last = width == sizeof edge ? UINT64_MAX : (1ULL << 8 * width) - 1;
    bool at_the_end = edge == (high ? last : 0);
    if (at_the_end) return;
    put(field, place->event, high ? edge + 1 : edge - 1);
    CHECK_EQ_I64(test, verdict(entry, length), EVCAT_OUT_OF_RANGE);
    put(field, place->event, edge);
}

static void check_field(ctest_t *test, const ev_entry *entry, const ev_field *field, unsigned char *event) {
    if (field->role != EV_PLAIN || !field->bounded) return;
    const spot place = {.entry = entry, .field = field, .event = event};
    check_edge(test, &place, false);
    check_edge(test, &place, true);
}

static void t_each_range_holds_at_its_edges(ctest_t *test) {
    for (uint32_t place = 0; place < LANDING_KIT_ENTRIES; place++) {
        const ev_entry *entry = landing_library.entries[place];
        fill(entry, true);
        for (uint32_t index = 0; index < entry->field_count; index++) check_field(test, entry, &entry->fields[index], bytes);
        uint32_t last = rows_most(entry) == 0 ? 0 : rows_most(entry) - 1;
        unsigned char *row = bytes + entry->fixed_bytes + last * entry->tail_record_bytes;
        for (uint32_t index = 0; index < entry->tail_field_count; index++) check_field(test, entry, &entry->tail_fields[index], row);
    }
}

static void check_length(ctest_t *test, const ev_entry *entry, const ev_field *field) {
    uint32_t length = entry->fixed_bytes + entry->tail_max_bytes;
    uint64_t most = field->role == EV_TAIL_COUNT ? rows_most(entry) : bound(field, true);
    put(field, bytes, most - ONE_BYTE);
    CHECK(test, verdict(entry, length) != EVCAT_VALID);
    if (most != UINT8_MAX) put(field, bytes, most + ONE_BYTE);
    if (most != UINT8_MAX) CHECK(test, verdict(entry, length) != EVCAT_VALID);
    put(field, bytes, most);
}

static void t_the_length_of_a_tail_is_what_its_fields_say(ctest_t *test) {
    for (uint32_t place = 0; place < LANDING_KIT_ENTRIES; place++) {
        const ev_entry *entry = landing_library.entries[place];
        fill(entry, true);
        for (uint32_t index = 0; index < entry->field_count; index++) {
            if (entry->fields[index].role != EV_PLAIN) check_length(test, entry, &entry->fields[index]);
        }
    }
}

static void t_what_is_free_for_later_stays_zero(ctest_t *test) {
    uint32_t found = 0;
    for (uint32_t place = 0; place < LANDING_KIT_ENTRIES; place++) {
        const ev_entry *entry = landing_library.entries[place];
        uint32_t length = fill(entry, false);
        for (uint32_t index = 0; index < entry->field_count; index++) {
            const ev_field *field = &entry->fields[index];
            if (strncmp(field->name, "later", sizeof "later" - 1) != 0) continue;
            put(field, bytes, ONE_BYTE);
            CHECK_EQ_I64(test, verdict(entry, length), EVCAT_OUT_OF_RANGE);
            put(field, bytes, 0);
            found++;
        }
    }
    CHECK(test, found > LANDING_KIT_ENTRIES);
}

CTEST_SUITE("landing_payload",
            {"the_smallest_and_the_largest_record_pass", t_the_smallest_and_the_largest_record_pass},
            {"each_range_holds_at_its_edges", t_each_range_holds_at_its_edges},
            {"the_length_of_a_tail_is_what_its_fields_say", t_the_length_of_a_tail_is_what_its_fields_say},
            {"what_is_free_for_later_stays_zero", t_what_is_free_for_later_stays_zero})

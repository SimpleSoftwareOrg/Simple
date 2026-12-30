#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_faults/fault/catalog/fault_catalog.h"
#include "systems/factory_faults/fault/catalog/tests/fault_kit.h"

enum { ROOM = 4096, TAIL_PARTS = 2 };

typedef struct fault_text_edge {
    fault_kit_line line;
    uint32_t parts[TAIL_PARTS];
    evcat_validity layout;
    evcat_validity values;
} fault_text_edge;

static unsigned char payload[ROOM];

static const ev_entry *entry_at(size_t index) {
    return fault_catalog.entries[index];
}

static void put(const fault_kit_field *field, uint32_t element, uint64_t value) {
    uint32_t width = fault_kit_width(field->scalar);
    memcpy(payload + field->offset + (size_t)element * width, &value, width);
}

static void put_values(const fault_kit_layout *layout, bool most) {
    memset(payload, 0, sizeof payload);
    for (size_t index = 0; index < layout->field_count; index++) {
        const fault_kit_field *field = &layout->fields[index];
        uint64_t value = most ? UINT64_MAX : 0;
        if (field->bounded) value = (uint64_t)(most ? field->high : field->low);
        for (uint32_t element = 0; element < field->count; element++) put(field, element, value);
    }
}

static uint32_t put_parts(const fault_kit_layout *layout, const uint32_t parts[TAIL_PARTS]) {
    uint32_t length = layout->fixed_bytes;
    size_t part = 0;
    put_values(layout, false);
    for (size_t index = 0; index < layout->field_count; index++) {
        if (layout->fields[index].role != EV_TAIL_PART) continue;
        put(&layout->fields[index], 0, parts[part]);
        length += parts[part];
        part++;
    }
    memset(payload + layout->fixed_bytes, 'a', length - layout->fixed_bytes);
    return length;
}

static evcat_validity verdict(size_t index, uint32_t length) {
    evcat_validity layout = evcat_layout(entry_at(index), payload, length);
    return layout == EVCAT_VALID ? evcat_values(entry_at(index), payload, length) : layout;
}

static uint32_t least_tail(const fault_kit_layout *layout) {
    uint32_t bytes = 0;
    for (size_t index = 0; index < layout->field_count; index++) {
        if (layout->fields[index].role == EV_TAIL_PART && layout->fields[index].low > 0) bytes++;
    }
    return bytes;
}

static void t_the_smallest_and_the_largest_record_are_valid(ctest_t *test) {
    for (size_t index = 0; index < FAULT_KIT_ENTRIES; index++) {
        const fault_kit_layout *layout = &fault_kit_layouts[index];
        uint32_t least = layout->fixed_bytes + least_tail(layout);
        uint32_t most = layout->fixed_bytes + layout->tail_max_bytes;
        put_values(layout, false);
        CHECK_EQ_I64(test, verdict(index, least), EVCAT_VALID);
        CHECK_EQ_I64(test, verdict(index, layout->fixed_bytes - 1), EVCAT_SHORT);
        CHECK_EQ_I64(test, verdict(index, least + 1), layout->tail_max_bytes == 0 ? EVCAT_LONG : EVCAT_TAIL_MISMATCH);
        put_values(layout, true);
        memset(payload + layout->fixed_bytes, 'a', layout->tail_max_bytes);
        CHECK_EQ_I64(test, verdict(index, most), EVCAT_VALID);
        CHECK_EQ_I64(test, verdict(index, most + 1), EVCAT_LONG);
    }
}

static void check_values(ctest_t *test, size_t index, evcat_validity want) {
    CHECK_EQ_I64(test, evcat_values(entry_at(index), payload, fault_kit_layouts[index].fixed_bytes), want);
}

static void check_edges(ctest_t *test, size_t index, const fault_kit_field *field) {
    uint32_t bits = 8 * fault_kit_width(field->scalar);
    uint64_t top = bits == 64 ? UINT64_MAX : (1ULL << bits) - 1;
    uint64_t high = field->bounded ? (uint64_t)field->high : top;
    for (uint32_t element = 0; element < field->count; element++) {
        put(field, element, high);
        check_values(test, index, EVCAT_VALID);
        if (high < top) {
            put(field, element, high + 1);
            check_values(test, index, EVCAT_OUT_OF_RANGE);
        }
        if (field->low > 0) {
            put(field, element, (uint64_t)field->low - 1);
            check_values(test, index, EVCAT_OUT_OF_RANGE);
        }
        put(field, element, (uint64_t)field->low);
        check_values(test, index, EVCAT_VALID);
    }
}

static void t_every_range_holds_at_both_edges_and_not_one_beyond(ctest_t *test) {
    for (size_t index = 0; index < FAULT_KIT_ENTRIES; index++) {
        const fault_kit_layout *layout = &fault_kit_layouts[index];
        put_values(layout, false);
        for (size_t place = 0; place < layout->field_count; place++) check_edges(test, index, &layout->fields[place]);
    }
}

static void t_a_free_byte_that_is_set_is_refused(ctest_t *test) {
    for (size_t index = 0; index < FAULT_KIT_ENTRIES; index++) {
        const fault_kit_layout *layout = &fault_kit_layouts[index];
        put_values(layout, false);
        for (size_t place = 0; place < layout->field_count; place++) {
            const fault_kit_field *field = &layout->fields[place];
            if (!field->bounded || field->high != 0) continue;
            for (uint32_t byte = 0; byte < fault_kit_width(field->scalar); byte++) {
                payload[field->offset + byte] = 1;
                check_values(test, index, EVCAT_OUT_OF_RANGE);
                payload[field->offset + byte] = 0;
            }
        }
        check_values(test, index, EVCAT_VALID);
    }
}

static void check_texts(ctest_t *test, const fault_text_edge *edges, size_t count) {
    for (size_t index = 0; index < count; index++) {
        const fault_text_edge *edge = &edges[index];
        uint32_t length = put_parts(&fault_kit_layouts[edge->line], edge->parts);
        CHECK_EQ_I64(test, evcat_layout(entry_at(edge->line), payload, length), edge->layout);
        CHECK_EQ_I64(test, evcat_values(entry_at(edge->line), payload, length), edge->values);
    }
}

static void t_a_name_of_121_bytes_is_refused(ctest_t *test) {
    static const fault_text_edge edges[] = {
        {FAULT_KIT_KINDED, {120}, EVCAT_VALID, EVCAT_VALID},
        {FAULT_KIT_KINDED, {121}, EVCAT_LONG, EVCAT_OUT_OF_RANGE},
        {FAULT_KIT_CONTROL_WANTED, {120}, EVCAT_VALID, EVCAT_VALID},
        {FAULT_KIT_CONTROL_WANTED, {121}, EVCAT_LONG, EVCAT_OUT_OF_RANGE},
        {FAULT_KIT_SWEEP_WANTED, {120}, EVCAT_VALID, EVCAT_VALID},
        {FAULT_KIT_SWEEP_WANTED, {121}, EVCAT_LONG, EVCAT_OUT_OF_RANGE},
        {FAULT_KIT_EXCUSE_WANTED, {120, 1}, EVCAT_VALID, EVCAT_VALID},
        {FAULT_KIT_EXCUSE_WANTED, {121, 1}, EVCAT_VALID, EVCAT_OUT_OF_RANGE},
    };
    check_texts(test, edges, sizeof edges / sizeof edges[0]);
}

static void t_an_empty_name_of_a_kind_is_refused(ctest_t *test) {
    static const fault_text_edge edges[] = {
        {FAULT_KIT_KINDED, {0}, EVCAT_VALID, EVCAT_OUT_OF_RANGE},
        {FAULT_KIT_KINDED, {1}, EVCAT_VALID, EVCAT_VALID},
        {FAULT_KIT_SWEEP_WANTED, {0}, EVCAT_VALID, EVCAT_OUT_OF_RANGE},
        {FAULT_KIT_SWEEP_WANTED, {1}, EVCAT_VALID, EVCAT_VALID},
        {FAULT_KIT_CONTROL_WANTED, {0}, EVCAT_VALID, EVCAT_VALID},
        {FAULT_KIT_EXCUSE_WANTED, {0, 1}, EVCAT_VALID, EVCAT_VALID},
    };
    check_texts(test, edges, sizeof edges / sizeof edges[0]);
}

static void t_the_name_of_a_check_has_at_most_256_bytes(ctest_t *test) {
    static const fault_text_edge edges[] = {
        {FAULT_KIT_ANSWERED, {0}, EVCAT_VALID, EVCAT_VALID},
        {FAULT_KIT_ANSWERED, {256}, EVCAT_VALID, EVCAT_VALID},
        {FAULT_KIT_ANSWERED, {257}, EVCAT_LONG, EVCAT_OUT_OF_RANGE},
    };
    check_texts(test, edges, sizeof edges / sizeof edges[0]);
}

static void t_a_reason_has_1_to_2088_bytes(ctest_t *test) {
    static const fault_text_edge edges[] = {
        {FAULT_KIT_EXCUSE_WANTED, {0, 0}, EVCAT_VALID, EVCAT_OUT_OF_RANGE},
        {FAULT_KIT_EXCUSE_WANTED, {120, 2088}, EVCAT_VALID, EVCAT_VALID},
        {FAULT_KIT_EXCUSE_WANTED, {0, 2089}, EVCAT_VALID, EVCAT_OUT_OF_RANGE},
        {FAULT_KIT_EXCUSE_WANTED, {120, 2089}, EVCAT_LONG, EVCAT_OUT_OF_RANGE},
    };
    check_texts(test, edges, sizeof edges / sizeof edges[0]);
}

CTEST_SUITE("fault_payload",
            {"the_smallest_and_the_largest_record_are_valid", t_the_smallest_and_the_largest_record_are_valid},
            {"every_range_holds_at_both_edges_and_not_one_beyond", t_every_range_holds_at_both_edges_and_not_one_beyond},
            {"a_free_byte_that_is_set_is_refused", t_a_free_byte_that_is_set_is_refused},
            {"a_name_of_121_bytes_is_refused", t_a_name_of_121_bytes_is_refused},
            {"an_empty_name_of_a_kind_is_refused", t_an_empty_name_of_a_kind_is_refused},
            {"the_name_of_a_check_has_at_most_256_bytes", t_the_name_of_a_check_has_at_most_256_bytes},
            {"a_reason_has_1_to_2088_bytes", t_a_reason_has_1_to_2088_bytes})

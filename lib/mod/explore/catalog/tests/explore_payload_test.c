#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/catalog/explore_catalog.h"
#include "lib/mod/explore/catalog/tests/explore_kit.h"
#include "lib/rt/evcat/evcat.h"

enum { NAME_BYTES_AT = 116, LONGEST_TEST_NAME = 82, SPARE_BYTES = 69 };

static unsigned char payload[EXPLORE_KIT_BYTES];

static const ev_entry *entry_at(uint32_t index) {
    return explore_library.entries[index];
}

static uint64_t highest(const explore_kit_field *field) {
    if (field->bounded) return (uint64_t)field->high;
    return explore_kit_width(field->scalar) == 8 ? UINT64_MAX : (1ULL << 8 * explore_kit_width(field->scalar)) - 1;
}

static void put_all(const explore_kit_field *fields, size_t count, unsigned char *base, bool high) {
    for (size_t index = 0; index < count; index++) {
        uint32_t width = explore_kit_width(fields[index].scalar);
        uint64_t value = high ? highest(&fields[index]) : (uint64_t)fields[index].low;
        for (uint32_t element = 0; element < fields[index].count; element++) {
            explore_kit_put(base + fields[index].offset + element * width, width, value);
        }
    }
}

static uint32_t build(uint32_t index, bool high) {
    const explore_kit_layout *layout = &explore_kit_layouts[index];
    memset(payload, 0, sizeof payload);
    put_all(layout->fields, layout->field_count, payload, high);
    uint32_t length = explore_kit_length(index, payload);
    for (uint32_t place = layout->fixed_bytes; layout->row_bytes != 0 && place < length; place += layout->row_bytes) {
        put_all(layout->row, layout->row_count, payload + place, high);
    }
    return length;
}

static evcat_validity verdict(uint32_t index, uint32_t length) {
    evcat_validity layout = evcat_layout(entry_at(index), payload, length);
    return layout == EVCAT_VALID ? evcat_values(entry_at(index), payload, length) : layout;
}

static void t_every_smallest_record_is_valid_and_has_one_length(ctest_t *test) {
    for (uint32_t index = 0; index < EXPLORE_KIT_ENTRIES; index++) {
        const explore_kit_layout *layout = &explore_kit_layouts[index];
        uint32_t length = build(index, false);
        evcat_validity longer = layout->tail == EV_TAIL_NONE ? EVCAT_LONG : EVCAT_TAIL_MISMATCH;
        CHECK_EQ_I64(test, verdict(index, length), EVCAT_VALID);
        CHECK_EQ_I64(test, evcat_layout(entry_at(index), payload, layout->fixed_bytes - 1), EVCAT_SHORT);
        CHECK_EQ_I64(test, evcat_layout(entry_at(index), payload, length + 1), longer);
    }
}

static void t_every_largest_record_is_valid_and_no_byte_longer(ctest_t *test) {
    for (uint32_t index = 0; index < EXPLORE_KIT_ENTRIES; index++) {
        const explore_kit_layout *layout = &explore_kit_layouts[index];
        uint32_t length = build(index, true);
        CHECK_EQ_U64(test, length, layout->fixed_bytes + layout->tail_max_bytes);
        CHECK_EQ_I64(test, verdict(index, length), EVCAT_VALID);
        CHECK_EQ_I64(test, verdict(index, length + 1), EVCAT_LONG);
        CHECK_EQ_I64(test, verdict(index, length - 1), layout->tail == EV_TAIL_NONE ? EVCAT_SHORT : EVCAT_TAIL_MISMATCH);
    }
}

typedef struct spot {
    uint32_t index;
    uint32_t width;
    unsigned char *place;
} spot;

static evcat_validity verdict_with(spot here, uint64_t value) {
    explore_kit_put(here.place, here.width, value);
    return evcat_values(entry_at(here.index), payload, explore_kit_length(here.index, payload));
}

static void check_field(ctest_t *test, uint32_t index, const explore_kit_field *field, unsigned char *base) {
    uint32_t width = explore_kit_width(field->scalar);
    uint64_t top = width == 8 ? UINT64_MAX : (1ULL << 8 * width) - 1;
    uint64_t high = highest(field);
    for (uint32_t element = 0; element < field->count; element++) {
        spot here = {index, width, base + field->offset + element * width};
        CHECK_EQ_I64(test, verdict_with(here, high), EVCAT_VALID);
        if (high < top) CHECK_EQ_I64(test, verdict_with(here, high + 1), EVCAT_OUT_OF_RANGE);
        if (field->low > 0) CHECK_EQ_I64(test, verdict_with(here, (uint64_t)field->low - 1), EVCAT_OUT_OF_RANGE);
        CHECK_EQ_I64(test, verdict_with(here, (uint64_t)field->low), EVCAT_VALID);
    }
}

static void t_every_range_holds_at_both_edges_and_not_one_beyond(ctest_t *test) {
    for (uint32_t index = 0; index < EXPLORE_KIT_ENTRIES; index++) {
        const explore_kit_layout *layout = &explore_kit_layouts[index];
        build(index, false);
        for (size_t place = 0; place < layout->field_count; place++) {
            if (layout->fields[place].role == EV_PLAIN) check_field(test, index, &layout->fields[place], payload);
        }
        for (size_t place = 0; place < layout->row_count; place++) {
            check_field(test, index, &layout->row[place], payload + layout->fixed_bytes);
        }
    }
}

static void check_length_field(ctest_t *test, uint32_t index, const explore_kit_field *field) {
    build(index, false);
    explore_kit_put(payload + field->offset, 2, (uint64_t)field->high);
    CHECK_EQ_I64(test, evcat_layout(entry_at(index), payload, explore_kit_length(index, payload)), EVCAT_VALID);
    explore_kit_put(payload + field->offset, 2, (uint64_t)field->high + 1);
    CHECK(test, verdict(index, explore_kit_length(index, payload)) != EVCAT_VALID);
    if (field->low == 0) return;
    explore_kit_put(payload + field->offset, 2, (uint64_t)field->low - 1);
    CHECK_EQ_I64(test, verdict(index, explore_kit_length(index, payload)), EVCAT_OUT_OF_RANGE);
}

static void t_every_text_is_refused_one_byte_too_long_and_too_short(ctest_t *test) {
    size_t texts = 0;
    for (uint32_t index = 0; index < EXPLORE_KIT_ENTRIES; index++) {
        for (size_t place = 0; place < explore_kit_layouts[index].field_count; place++) {
            const explore_kit_field *field = &explore_kit_layouts[index].fields[place];
            if (field->role != EV_TAIL_PART) continue;
            check_length_field(test, index, field);
            texts++;
        }
    }
    CHECK_EQ_U64(test, texts, 7);
}

static size_t check_spare(ctest_t *test, uint32_t index, const explore_kit_field *field) {
    uint32_t bytes = explore_kit_width(field->scalar) * field->count;
    for (uint32_t place = 0; place < bytes; place++) {
        uint32_t length = build(index, false);
        payload[field->offset + place] = 1;
        CHECK_EQ_I64(test, verdict(index, length), EVCAT_OUT_OF_RANGE);
    }
    return bytes;
}

static void t_a_spare_byte_that_is_set_is_refused(ctest_t *test) {
    size_t spares = 0;
    for (uint32_t index = 0; index < EXPLORE_KIT_ENTRIES; index++) {
        for (size_t place = 0; place < explore_kit_layouts[index].field_count; place++) {
            const explore_kit_field *field = &explore_kit_layouts[index].fields[place];
            if (field->bounded && field->high == 0) spares += check_spare(test, index, field);
        }
    }
    CHECK_EQ_U64(test, spares, SPARE_BYTES);
}

static uint32_t judged_with(uint32_t rows) {
    const explore_kit_layout *layout = &explore_kit_layouts[EXPLORE_KIT_JUDGED];
    build(EXPLORE_KIT_JUDGED, false);
    explore_kit_put(payload + offsetof(explore_judged, count), 2, rows);
    for (uint32_t row = 0; row < rows; row++) {
        put_all(layout->row, layout->row_count, payload + EXPLORE_JUDGED_BYTES + row * EXPLORE_JUDGED_ROW_BYTES, false);
    }
    return EXPLORE_JUDGED_BYTES + rows * EXPLORE_JUDGED_ROW_BYTES;
}

static void t_judged_has_1_to_256_rows(ctest_t *test) {
    CHECK_EQ_I64(test, verdict(EXPLORE_KIT_JUDGED, judged_with(0)), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, verdict(EXPLORE_KIT_JUDGED, judged_with(1)), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(EXPLORE_KIT_JUDGED, judged_with(EXPLORE_JUDGED_MOST)), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(EXPLORE_KIT_JUDGED, judged_with(EXPLORE_JUDGED_MOST + 1)), EVCAT_LONG);
}

static void t_a_list_that_does_not_agree_with_its_count_is_refused(ctest_t *test) {
    uint32_t length = judged_with(3);
    CHECK_EQ_I64(test, verdict(EXPLORE_KIT_JUDGED, length), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(EXPLORE_KIT_JUDGED, length - EXPLORE_JUDGED_ROW_BYTES), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(EXPLORE_KIT_JUDGED, length + EXPLORE_JUDGED_ROW_BYTES), EVCAT_TAIL_MISMATCH);
}

static evcat_validity target_named(uint32_t bytes) {
    build(EXPLORE_KIT_TARGET, false);
    explore_kit_put(payload + NAME_BYTES_AT, 2, bytes);
    return verdict(EXPLORE_KIT_TARGET, EXPLORE_TARGET_BYTES + bytes);
}

static void t_the_longest_name_of_a_random_input_fits(ctest_t *test) {
    CHECK_EQ_I64(test, target_named(LONGEST_TEST_NAME), EVCAT_VALID);
    CHECK_EQ_I64(test, target_named(128), EVCAT_VALID);
    CHECK_EQ_I64(test, target_named(129), EVCAT_LONG);
}

CTEST_SUITE("explore_payload",
            {"every_smallest_record_is_valid_and_has_one_length", t_every_smallest_record_is_valid_and_has_one_length},
            {"every_largest_record_is_valid_and_no_byte_longer", t_every_largest_record_is_valid_and_no_byte_longer},
            {"every_range_holds_at_both_edges_and_not_one_beyond", t_every_range_holds_at_both_edges_and_not_one_beyond},
            {"every_text_is_refused_one_byte_too_long_and_too_short", t_every_text_is_refused_one_byte_too_long_and_too_short},
            {"a_spare_byte_that_is_set_is_refused", t_a_spare_byte_that_is_set_is_refused},
            {"judged_has_1_to_256_rows", t_judged_has_1_to_256_rows},
            {"a_list_that_does_not_agree_with_its_count_is_refused", t_a_list_that_does_not_agree_with_its_count_is_refused},
            {"the_longest_name_of_a_random_input_fits", t_the_longest_name_of_a_random_input_fits})

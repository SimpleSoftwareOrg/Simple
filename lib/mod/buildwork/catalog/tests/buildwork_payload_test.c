#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/buildwork/catalog/buildwork_catalog.h"
#include "lib/mod/buildwork/catalog/tests/buildwork_kit.h"
#include "lib/rt/evcat/evcat.h"

enum { ROOM = BUILDWORK_ASKED_BYTES + BUILDWORK_QUESTION_MOST + BUILDWORK_PROOF_ROW_BYTES };

static unsigned char payload[ROOM];

static const ev_entry *entry_at(size_t index) {
    return buildwork_library.entries[index];
}

static void put(const buildwork_kit_field *field, uint32_t base, uint32_t element, uint64_t value) {
    uint32_t width = buildwork_kit_width(field->scalar);
    buildwork_kit_set(payload + base + field->offset + element * width, width, value);
}

static void put_lows(const buildwork_kit_field *fields, size_t count, uint32_t base) {
    for (size_t index = 0; index < count; index++) {
        for (uint32_t element = 0; element < fields[index].count; element++) put(&fields[index], base, element, (uint64_t)fields[index].low);
    }
}

static uint32_t build(const buildwork_kit_layout *layout, uint32_t behind) {
    memset(payload, 0, sizeof payload);
    put_lows(layout->fields, layout->field_count, 0);
    for (size_t index = 0; index < layout->field_count; index++) {
        if (layout->fields[index].role != EV_PLAIN) put(&layout->fields[index], 0, 0, behind);
    }
    uint32_t each = layout->row_bytes == 0 ? 1 : layout->row_bytes;
    for (uint32_t row = 0; layout->row_bytes != 0 && row < behind; row++) {
        put_lows(layout->row, layout->row_count, layout->fixed_bytes + row * each);
    }
    return layout->fixed_bytes + behind * each;
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    return layout == EVCAT_VALID ? evcat_values(entry, payload, length) : layout;
}

static uint32_t least_behind(const buildwork_kit_layout *layout) {
    return layout->row_bytes == BUILDWORK_PROOF_ROW_BYTES ? 1 : 0;
}

static void t_every_smallest_record_is_valid_and_has_one_length(ctest_t *test) {
    for (size_t index = 0; index < BUILDWORK_KIT_ENTRIES; index++) {
        const buildwork_kit_layout *layout = &buildwork_kit_layouts[index];
        uint32_t length = build(layout, least_behind(layout));
        evcat_validity longer = layout->tail == EV_TAIL_NONE ? EVCAT_LONG : EVCAT_TAIL_MISMATCH;
        CHECK_EQ_I64(test, verdict(entry_at(index), length), EVCAT_VALID);
        CHECK_EQ_I64(test, evcat_layout(entry_at(index), payload, layout->fixed_bytes - 1), EVCAT_SHORT);
        CHECK_EQ_I64(test, evcat_layout(entry_at(index), payload, length + 1), longer);
    }
}

static void check_field(ctest_t *test, const ev_entry *entry, const buildwork_kit_field *field, uint32_t base) {
    uint32_t length = base == 0 ? entry->fixed_bytes : entry->fixed_bytes + entry->tail_record_bytes;
    uint64_t top = buildwork_kit_width(field->scalar) == 8 ? UINT64_MAX : (1ULL << 8 * buildwork_kit_width(field->scalar)) - 1;
    uint64_t high = field->bounded ? (uint64_t)field->high : top;
    for (uint32_t element = 0; element < field->count; element++) {
        put(field, base, element, high);
        CHECK_EQ_I64(test, evcat_values(entry, payload, length), EVCAT_VALID);
        if (high < top) {
            put(field, base, element, high + 1);
            CHECK_EQ_I64(test, evcat_values(entry, payload, length), EVCAT_OUT_OF_RANGE);
        }
        if (field->low > 0) {
            put(field, base, element, (uint64_t)field->low - 1);
            CHECK_EQ_I64(test, evcat_values(entry, payload, length), EVCAT_OUT_OF_RANGE);
        }
        put(field, base, element, (uint64_t)field->low);
        CHECK_EQ_I64(test, evcat_values(entry, payload, length), EVCAT_VALID);
    }
}

static void t_every_range_holds_at_both_edges_and_not_one_beyond(ctest_t *test) {
    for (size_t index = 0; index < BUILDWORK_KIT_ENTRIES; index++) {
        const buildwork_kit_layout *layout = &buildwork_kit_layouts[index];
        for (size_t place = 0; place < layout->field_count; place++) {
            if (layout->fields[place].role != EV_PLAIN) continue;
            build(layout, 0);
            if (layout->row_bytes == BUILDWORK_PROOF_ROW_BYTES) build(layout, 1);
            CHECK_EQ_I64(test, layout->fields[place].offset < layout->fixed_bytes, true);
            check_field(test, entry_at(index), &layout->fields[place], 0);
        }
        for (size_t place = 0; place < layout->row_count; place++) {
            build(layout, 1);
            check_field(test, entry_at(index), &layout->row[place], layout->fixed_bytes);
        }
    }
}

static void check_behind(ctest_t *test, size_t index, uint32_t behind, evcat_validity want) {
    uint32_t length = build(&buildwork_kit_layouts[index], behind);
    CHECK_EQ_I64(test, verdict(entry_at(index), length), want);
}

static void t_a_question_has_at_most_8192_bytes(ctest_t *test) {
    check_behind(test, BUILDWORK_KIT_ASKED, 0, EVCAT_VALID);
    check_behind(test, BUILDWORK_KIT_ASKED, 8192, EVCAT_VALID);
    check_behind(test, BUILDWORK_KIT_ASKED, 8193, EVCAT_LONG);
}

static void t_an_answer_has_room_for_256_reds(ctest_t *test) {
    check_behind(test, BUILDWORK_KIT_ANSWERED, 0, EVCAT_VALID);
    check_behind(test, BUILDWORK_KIT_ANSWERED, 64, EVCAT_VALID);
    check_behind(test, BUILDWORK_KIT_ANSWERED, 256, EVCAT_VALID);
    check_behind(test, BUILDWORK_KIT_ANSWERED, 257, EVCAT_LONG);
}

static void t_a_proof_has_1_to_32_rows_and_room_for_64(ctest_t *test) {
    check_behind(test, BUILDWORK_KIT_PROOF_ASKED, 0, EVCAT_OUT_OF_RANGE);
    check_behind(test, BUILDWORK_KIT_PROOF_ASKED, 1, EVCAT_VALID);
    check_behind(test, BUILDWORK_KIT_PROOF_ASKED, 32, EVCAT_VALID);
    check_behind(test, BUILDWORK_KIT_PROOF_ASKED, 33, EVCAT_OUT_OF_RANGE);
    check_behind(test, BUILDWORK_KIT_PROOF_ASKED, 64, EVCAT_OUT_OF_RANGE);
    check_behind(test, BUILDWORK_KIT_PROOF_ASKED, 65, EVCAT_LONG);
}

static void t_the_count_and_the_rows_agree(ctest_t *test) {
    uint32_t length = build(&buildwork_kit_layouts[BUILDWORK_KIT_ANSWERED], 3);
    CHECK_EQ_I64(test, verdict(&buildwork_answered_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(&buildwork_answered_entry, length - BUILDWORK_RED_BYTES), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(&buildwork_answered_entry, length + BUILDWORK_RED_BYTES), EVCAT_TAIL_MISMATCH);
    length = build(&buildwork_kit_layouts[BUILDWORK_KIT_ASKED], 630);
    CHECK_EQ_I64(test, verdict(&buildwork_asked_entry, length - 1), EVCAT_TAIL_MISMATCH);
}

CTEST_SUITE("buildwork_payload",
            {"every_smallest_record_is_valid_and_has_one_length", t_every_smallest_record_is_valid_and_has_one_length},
            {"every_range_holds_at_both_edges_and_not_one_beyond", t_every_range_holds_at_both_edges_and_not_one_beyond},
            {"a_question_has_at_most_8192_bytes", t_a_question_has_at_most_8192_bytes},
            {"an_answer_has_room_for_256_reds", t_an_answer_has_room_for_256_reds},
            {"a_proof_has_1_to_32_rows_and_room_for_64", t_a_proof_has_1_to_32_rows_and_room_for_64},
            {"the_count_and_the_rows_agree", t_the_count_and_the_rows_agree})

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_checks/book/catalog/book_read.h"
#include "systems/factory_checks/book/catalog/checks_book_catalog.h"
#include "systems/factory_checks/book/catalog/tests/book_kit.h"

static unsigned char payload[BOOK_KIT_BYTES];

static const ev_entry *entry_at(size_t index) {
    return checks_book_catalog.entries[index];
}

static void put(const book_kit_field *field, uint32_t base, uint32_t element, uint64_t value) {
    uint32_t width = book_kit_width(field->scalar);
    catalog_book_kit_set(payload + base + field->offset + element * width, width, value);
}

static void put_lows(const book_kit_field *fields, size_t count, uint32_t base) {
    for (size_t index = 0; index < count; index++) {
        for (uint32_t element = 0; element < fields[index].count; element++) put(&fields[index], base, element, (uint64_t)fields[index].low);
    }
}

static uint32_t build(const book_kit_layout *layout, uint32_t behind) {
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

static uint32_t least_behind(size_t index) {
    return book_kit_layouts[index].tail == EV_TAIL_NONE || index == BOOK_KIT_LOOKED ? 0 : 1;
}

static void check_behind(ctest_t *test, size_t index, uint32_t behind, evcat_validity want) {
    CHECK_EQ_I64(test, verdict(entry_at(index), build(&book_kit_layouts[index], behind)), want);
}

static void t_every_smallest_record_is_valid_and_has_one_length(ctest_t *test) {
    for (size_t index = 0; index < BOOK_KIT_ENTRIES; index++) {
        const book_kit_layout *layout = &book_kit_layouts[index];
        uint32_t length = build(layout, least_behind(index));
        evcat_validity longer = layout->tail == EV_TAIL_NONE ? EVCAT_LONG : EVCAT_TAIL_MISMATCH;
        CHECK_EQ_I64(test, verdict(entry_at(index), length), EVCAT_VALID);
        CHECK_EQ_I64(test, evcat_layout(entry_at(index), payload, layout->fixed_bytes - 1), EVCAT_SHORT);
        CHECK_EQ_I64(test, evcat_layout(entry_at(index), payload, length + 1), longer);
    }
}

static void check_value(ctest_t *test, const ev_entry *entry, uint32_t length, evcat_validity want) {
    CHECK_EQ_I64(test, evcat_values(entry, payload, length), want);
}

static void check_field(ctest_t *test, size_t index, const book_kit_field *field, bool is_row) {
    const book_kit_layout *layout = &book_kit_layouts[index];
    const ev_entry *entry = entry_at(index);
    uint32_t base = is_row ? layout->fixed_bytes : 0;
    uint32_t length = build(layout, is_row ? 1 : least_behind(index));
    uint64_t top = book_kit_width(field->scalar) == 8 ? UINT64_MAX : (1ULL << 8 * book_kit_width(field->scalar)) - 1;
    uint64_t high = field->bounded ? (uint64_t)field->high : top;
    for (uint32_t element = 0; element < field->count; element++) {
        put(field, base, element, high);
        check_value(test, entry, length, EVCAT_VALID);
        if (high < top) {
            put(field, base, element, high + 1);
            check_value(test, entry, length, EVCAT_OUT_OF_RANGE);
        }
        if (field->low > 0) {
            put(field, base, element, (uint64_t)field->low - 1);
            check_value(test, entry, length, EVCAT_OUT_OF_RANGE);
        }
        put(field, base, element, (uint64_t)field->low);
        check_value(test, entry, length, EVCAT_VALID);
    }
}

static void t_every_range_holds_at_both_edges_and_not_one_beyond(ctest_t *test) {
    for (size_t index = 0; index < BOOK_KIT_ENTRIES; index++) {
        const book_kit_layout *layout = &book_kit_layouts[index];
        for (size_t place = 0; place < layout->field_count; place++) {
            if (layout->fields[place].role == EV_PLAIN) check_field(test, index, &layout->fields[place], false);
        }
        for (size_t place = 0; place < layout->row_count; place++) {
            check_field(test, index, &layout->row[place], true);
        }
    }
}

static void t_a_record_with_701_rows_is_refused(ctest_t *test) {
    check_behind(test, BOOK_KIT_COUNTED, 0, EVCAT_OUT_OF_RANGE);
    check_behind(test, BOOK_KIT_COUNTED, 1, EVCAT_VALID);
    check_behind(test, BOOK_KIT_COUNTED, 700, EVCAT_VALID);
    check_behind(test, BOOK_KIT_COUNTED, 701, EVCAT_LONG);
}

static void t_a_name_of_161_bytes_is_refused(ctest_t *test) {
    check_behind(test, BOOK_KIT_KNOWN, 0, EVCAT_OUT_OF_RANGE);
    check_behind(test, BOOK_KIT_KNOWN, 1, EVCAT_VALID);
    check_behind(test, BOOK_KIT_KNOWN, 160, EVCAT_VALID);
    check_behind(test, BOOK_KIT_KNOWN, 161, EVCAT_LONG);
}

static void t_a_path_of_201_bytes_is_refused(ctest_t *test) {
    check_behind(test, BOOK_KIT_CORNER, 0, EVCAT_OUT_OF_RANGE);
    check_behind(test, BOOK_KIT_CORNER, 200, EVCAT_VALID);
    check_behind(test, BOOK_KIT_CORNER, 201, EVCAT_LONG);
}

static void t_a_gone_with_2049_rows_is_refused(ctest_t *test) {
    check_behind(test, BOOK_KIT_GONE, 0, EVCAT_OUT_OF_RANGE);
    check_behind(test, BOOK_KIT_GONE, 1, EVCAT_VALID);
    check_behind(test, BOOK_KIT_GONE, 2048, EVCAT_VALID);
    check_behind(test, BOOK_KIT_GONE, 2049, EVCAT_LONG);
}

static void t_a_look_with_257_held_rows_is_refused(ctest_t *test) {
    check_behind(test, BOOK_KIT_LOOKED, 0, EVCAT_VALID);
    check_behind(test, BOOK_KIT_LOOKED, 256, EVCAT_VALID);
    check_behind(test, BOOK_KIT_LOOKED, 257, EVCAT_LONG);
}

static void t_the_count_and_the_rows_agree(ctest_t *test) {
    uint32_t length = build(&book_kit_layouts[BOOK_KIT_COUNTED], 3);
    CHECK_EQ_I64(test, verdict(&book_counted_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(&book_counted_entry, length - BOOK_COUNTED_ROW_BYTES), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(&book_counted_entry, length + BOOK_COUNTED_ROW_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_a_move_to_removed_without_a_yes_passes_the_ranges(ctest_t *test) {
    static const book_kit_change changes[] = {
        {BOOK_KIT_GONE_BY_LIST, "yes=0", NULL},
        {BOOK_KIT_GONE_BY_LIST, "yes=0 yes_form=0", NULL},
        {BOOK_KIT_GONE_BY_LIST, "proof=0", NULL},
    };
    static book_kit_record record;
    for (size_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        CHECK(test, book_kit_read(core_str_from_cstr(book_kit_good[changes[index].line]), &record));
        CHECK(test, book_kit_is_valid(&record) && book_kit_is_sound(&record));
        CHECK(test, catalog_book_kit_apply(&record, &changes[index]));
        CHECK(test, book_kit_is_valid(&record));
        CHECK(test, !book_kit_is_sound(&record));
    }
}

CTEST_SUITE("book_payload",
            {"every_smallest_record_is_valid_and_has_one_length", t_every_smallest_record_is_valid_and_has_one_length},
            {"every_range_holds_at_both_edges_and_not_one_beyond", t_every_range_holds_at_both_edges_and_not_one_beyond},
            {"a_record_with_701_rows_is_refused", t_a_record_with_701_rows_is_refused},
            {"a_name_of_161_bytes_is_refused", t_a_name_of_161_bytes_is_refused},
            {"a_path_of_201_bytes_is_refused", t_a_path_of_201_bytes_is_refused},
            {"a_gone_with_2049_rows_is_refused", t_a_gone_with_2049_rows_is_refused},
            {"a_look_with_257_held_rows_is_refused", t_a_look_with_257_held_rows_is_refused},
            {"the_count_and_the_rows_agree", t_the_count_and_the_rows_agree},
            {"a_move_to_removed_without_a_yes_passes_the_ranges", t_a_move_to_removed_without_a_yes_passes_the_ranges})

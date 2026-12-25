#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/catalog/explore_catalog.h"
#include "lib/mod/explore/catalog/tests/explore_kit.h"
#include "lib/rt/evcat/evcat.h"

static void expect_row(ctest_t *test, const ev_field *row, const explore_kit_field *want) {
    CHECK_EQ_STR(test, row->name, want->name);
    CHECK_EQ_I64(test, row->scalar, want->scalar);
    CHECK_EQ_I64(test, row->role, want->role);
    CHECK_EQ_U64(test, row->offset, want->offset);
    CHECK_EQ_U64(test, row->count, want->count);
    CHECK_EQ_I64(test, row->bounded, want->bounded);
    CHECK_EQ_I64(test, row->low, want->low);
    CHECK_EQ_I64(test, row->high, want->high);
}

static void t_every_field_stands_as_in_the_layout(ctest_t *test) {
    for (size_t index = 0; index < EXPLORE_KIT_ENTRIES; index++) {
        const ev_entry *entry = explore_library.entries[index];
        const explore_kit_layout *layout = &explore_kit_layouts[index];
        CHECK_EQ_U64(test, entry->field_count, layout->field_count);
        for (size_t place = 0; place < layout->field_count && place < entry->field_count; place++) {
            expect_row(test, &entry->fields[place], &layout->fields[place]);
        }
        CHECK_EQ_U64(test, entry->tail_field_count, layout->row_count);
        for (size_t place = 0; place < layout->row_count && place < entry->tail_field_count; place++) {
            expect_row(test, &entry->tail_fields[place], &layout->row[place]);
        }
    }
}

static void t_every_entry_has_its_size_tail_border_and_use(ctest_t *test) {
    for (size_t index = 0; index < EXPLORE_KIT_ENTRIES; index++) {
        const ev_entry *entry = explore_library.entries[index];
        const explore_kit_layout *layout = &explore_kit_layouts[index];
        evcat_report report;
        CHECK_EQ_STR(test, entry->name, layout->name);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_U64(test, entry->fixed_bytes, layout->fixed_bytes);
        CHECK_EQ_I64(test, entry->tail, layout->tail);
        CHECK_EQ_U64(test, entry->tail_max_bytes, layout->tail_max_bytes);
        CHECK_EQ_U64(test, entry->tail_record_bytes, layout->row_bytes);
        CHECK_EQ_I64(test, evcat_entry_check(entry, &report), EVCAT_OK);
    }
}

static size_t check_spares(ctest_t *test, const ev_field *fields, size_t count) {
    size_t spares = 0;
    for (size_t index = 0; index < count; index++) {
        CHECK(test, fields[index].role != EV_RESERVED);
        if (!fields[index].bounded || fields[index].high != 0) continue;
        CHECK_EQ_I64(test, fields[index].role, EV_PLAIN);
        spares++;
    }
    return spares;
}

static void t_spare_can_grow(ctest_t *test) {
    size_t spares = 0;
    for (size_t index = 0; index < explore_library.entry_count; index++) {
        const ev_entry *entry = explore_library.entries[index];
        spares += check_spares(test, entry->fields, entry->field_count);
        spares += check_spares(test, entry->tail_fields, entry->tail_field_count);
    }
    CHECK_EQ_U64(test, spares, 19);
}

static void t_the_sizes_are_those_of_the_layout(ctest_t *test) {
    static const uint32_t longest[EXPLORE_KIT_ENTRIES] = {256, 72, 4120, 256, 72, 336, 40, 88, 48, 40, 24, 224, 32, 1120, 80, 24, 40, 32};
    for (size_t index = 0; index < EXPLORE_KIT_ENTRIES; index++) {
        CHECK_EQ_U64(test, evcat_payload_max(explore_library.entries[index]), longest[index]);
    }
}

CTEST_SUITE("explore_rows",
            {"every_field_stands_as_in_the_layout", t_every_field_stands_as_in_the_layout},
            {"every_entry_has_its_size_tail_border_and_use", t_every_entry_has_its_size_tail_border_and_use},
            {"spare_can_grow", t_spare_can_grow},
            {"the_sizes_are_those_of_the_layout", t_the_sizes_are_those_of_the_layout})

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_faults/fault/catalog/fault_catalog.h"
#include "systems/factory_faults/fault/catalog/tests/fault_kit.h"

enum { FREE_FIELDS = 28, LARGEST_RECORD = 2272 };

static void expect_row(ctest_t *test, const ev_field *row, const fault_kit_field *want) {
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
    for (size_t index = 0; index < FAULT_KIT_ENTRIES; index++) {
        const ev_entry *entry = fault_catalog.entries[index];
        const fault_kit_layout *layout = &fault_kit_layouts[index];
        CHECK_EQ_U64(test, entry->field_count, layout->field_count);
        for (size_t place = 0; place < layout->field_count && place < entry->field_count; place++) {
            expect_row(test, &entry->fields[place], &layout->fields[place]);
        }
    }
}

static void t_every_entry_has_its_size_tail_border_and_use(ctest_t *test) {
    for (size_t index = 0; index < FAULT_KIT_ENTRIES; index++) {
        const ev_entry *entry = fault_catalog.entries[index];
        const fault_kit_layout *layout = &fault_kit_layouts[index];
        CHECK_EQ_STR(test, entry->name, layout->name);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_U64(test, entry->fixed_bytes, layout->fixed_bytes);
        CHECK_EQ_I64(test, entry->tail, layout->tail_max_bytes > 0 ? EV_TAIL_TEXT : EV_TAIL_NONE);
        CHECK_EQ_U64(test, entry->tail_max_bytes, layout->tail_max_bytes);
        CHECK(test, evcat_payload_max(entry) <= LARGEST_RECORD);
    }
    CHECK_EQ_U64(test, evcat_payload_max(&fault_excuse_wanted_entry), LARGEST_RECORD);
}

static void t_no_field_is_reserved(ctest_t *test) {
    size_t free_fields = 0;
    for (size_t index = 0; index < FAULT_KIT_ENTRIES; index++) {
        const ev_entry *entry = fault_catalog.entries[index];
        for (size_t place = 0; place < entry->field_count; place++) {
            const ev_field *field = &entry->fields[place];
            bool is_free = strncmp(field->name, "later_", sizeof "later_" - 1) == 0;
            CHECK(test, field->role != EV_RESERVED);
            CHECK_EQ_I64(test, is_free, field->bounded && field->high == 0);
            if (is_free) free_fields++;
        }
    }
    CHECK_EQ_U64(test, free_fields, FREE_FIELDS);
}

CTEST_SUITE("fault_rows",
            {"every_field_stands_as_in_the_layout", t_every_field_stands_as_in_the_layout},
            {"every_entry_has_its_size_tail_border_and_use", t_every_entry_has_its_size_tail_border_and_use},
            {"no_field_is_reserved", t_no_field_is_reserved})

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/buildwork/catalog/buildwork_catalog.h"
#include "lib/mod/buildwork/catalog/tests/buildwork_kit.h"
#include "lib/rt/evcat/evcat.h"

static void expect_row(ctest_t *test, const ev_field *row, const buildwork_kit_field *want) {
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
    for (size_t index = 0; index < BUILDWORK_KIT_ENTRIES; index++) {
        const ev_entry *entry = buildwork_library.entries[index];
        const buildwork_kit_layout *layout = &buildwork_kit_layouts[index];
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
    for (size_t index = 0; index < BUILDWORK_KIT_ENTRIES; index++) {
        const ev_entry *entry = buildwork_library.entries[index];
        const buildwork_kit_layout *layout = &buildwork_kit_layouts[index];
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
    for (size_t index = 0; index < buildwork_library.entry_count; index++) {
        const ev_entry *entry = buildwork_library.entries[index];
        spares += check_spares(test, entry->fields, entry->field_count);
        spares += check_spares(test, entry->tail_fields, entry->tail_field_count);
    }
    CHECK_EQ_U64(test, spares, 14);
}

static void t_a_step_with_the_longest_record_fits_an_event(ctest_t *test) {
    CHECK_EQ_U64(test, evcat_payload_max(&buildwork_asked_entry), 8448);
    CHECK_EQ_U64(test, evcat_payload_max(&buildwork_answered_entry), 4344);
    CHECK_EQ_U64(test, evcat_payload_max(&buildwork_proof_asked_entry), 3688);
}

CTEST_SUITE("buildwork_rows",
            {"every_field_stands_as_in_the_layout", t_every_field_stands_as_in_the_layout},
            {"every_entry_has_its_size_tail_border_and_use", t_every_entry_has_its_size_tail_border_and_use},
            {"spare_can_grow", t_spare_can_grow},
            {"a_step_with_the_longest_record_fits_an_event", t_a_step_with_the_longest_record_fits_an_event})

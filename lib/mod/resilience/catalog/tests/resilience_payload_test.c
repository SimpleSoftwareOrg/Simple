#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/resilience/catalog/tests/resilience_kit.h"
#include "lib/rt/evcat/evcat.h"

static unsigned char payload[RESILIENCE_KIT_BYTES + 1];

static uint32_t put_least(uint32_t entry) {
    const resilience_kit_layout *layout = resilience_kit_read_layout();
    memset(payload, 0, sizeof payload);
    for (uint32_t index = 0; index < layout->count; index++) {
        const resilience_kit_field *field = &layout->fields[index];
        if (field->entry == entry) resilience_kit_put(payload + field->offset, resilience_kit_width(field->scalar), field->low);
    }
    return layout->bytes[entry];
}

static evcat_validity verdict(uint32_t entry, uint32_t bytes) {
    const ev_entry *row = resilience_library.entries[entry];
    evcat_validity layout = evcat_layout(row, payload, bytes);
    return layout != EVCAT_VALID ? layout : evcat_values(row, payload, bytes);
}

static void expect_values(ctest_t *test, const resilience_kit_field *field, uint32_t part) {
    uint32_t width = resilience_kit_width(field->scalar);
    uint32_t bytes = put_least(field->entry);
    unsigned char *place = payload + field->offset + (size_t)part * width;
    uint64_t most = UINT64_MAX >> (64 - 8 * width);
    resilience_kit_put(place, width, field->bounded ? field->high : most);
    CHECK_EQ_I64(test, verdict(field->entry, bytes), EVCAT_VALID);
    if (field->bounded && field->high < most) {
        resilience_kit_put(place, width, field->high + 1);
        CHECK_EQ_I64(test, verdict(field->entry, bytes), EVCAT_OUT_OF_RANGE);
    }
    if (field->bounded && field->low > 0) {
        resilience_kit_put(place, width, field->low - 1);
        CHECK_EQ_I64(test, verdict(field->entry, bytes), EVCAT_OUT_OF_RANGE);
    }
}

static void t_each_field_takes_its_range_and_nothing_beyond(ctest_t *test) {
    const resilience_kit_layout *layout = resilience_kit_read_layout();
    CHECK(test, layout->whole);
    for (uint32_t index = 0; index < layout->count; index++) {
        for (uint32_t part = 0; part < layout->fields[index].count; part++) expect_values(test, &layout->fields[index], part);
    }
}

static void t_each_spare_field_is_refused_with_1(ctest_t *test) {
    const resilience_kit_layout *layout = resilience_kit_read_layout();
    uint32_t spares = 0;
    for (uint32_t index = 0; index < layout->count; index++) {
        const resilience_kit_field *field = &layout->fields[index];
        if (!core_str_starts_with(field->name, core_str_from_cstr("spare"))) continue;
        uint32_t bytes = put_least(field->entry);
        CHECK(test, field->bounded && field->high == 0);
        payload[field->offset] = 1;
        CHECK_EQ_I64(test, verdict(field->entry, bytes), EVCAT_OUT_OF_RANGE);
        spares += field->count * resilience_kit_width(field->scalar);
    }
    CHECK_EQ_U64(test, spares, 90);
}

static void t_each_entry_has_one_length(ctest_t *test) {
    for (uint32_t entry = 0; entry < RESILIENCE_KIT_ENTRIES; entry++) {
        uint32_t bytes = put_least(entry);
        CHECK_EQ_I64(test, verdict(entry, bytes), EVCAT_VALID);
        CHECK_EQ_I64(test, verdict(entry, bytes - 1), EVCAT_SHORT);
        CHECK_EQ_I64(test, verdict(entry, bytes + 1), EVCAT_LONG);
    }
}

CTEST_SUITE("resilience_payload",
            {"each_field_takes_its_range_and_nothing_beyond", t_each_field_takes_its_range_and_nothing_beyond},
            {"each_spare_field_is_refused_with_1", t_each_spare_field_is_refused_with_1},
            {"each_entry_has_one_length", t_each_entry_has_one_length})

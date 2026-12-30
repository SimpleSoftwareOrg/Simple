#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/mod/resilience/catalog/tests/resilience_kit.h"

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static const char *scalar_name(ev_scalar scalar) {
    if (scalar == EV_U8) return "u8";
    if (scalar == EV_U16) return "u16";
    if (scalar == EV_U32) return "u32";
    if (scalar == EV_U64) return "u64";
    if (scalar == EV_I64) return "i64";
    return scalar == EV_CHAR ? "char" : "other";
}

static void expect_field(ctest_t *test, const ev_field *have, const resilience_kit_field *want) {
    CHECK(test, core_str_eq(word(have->name), want->name));
    CHECK(test, core_str_eq(word(scalar_name(have->scalar)), want->scalar));
    CHECK_EQ_I64(test, have->role, EV_PLAIN);
    CHECK_EQ_U64(test, have->offset, want->offset);
    CHECK_EQ_U64(test, have->count, want->count);
    CHECK_EQ_I64(test, have->bounded, want->bounded);
    CHECK(test, have->low >= 0 && have->high >= 0);
    CHECK_EQ_U64(test, (uint64_t)have->low, want->low);
    CHECK_EQ_U64(test, (uint64_t)have->high, want->high);
}

static void t_each_field_stands_where_the_layout_says(ctest_t *test) {
    const resilience_kit_layout *layout = resilience_kit_read_layout();
    uint32_t next = 0;
    CHECK(test, layout->whole);
    CHECK_EQ_U64(test, resilience_library.entry_count, RESILIENCE_KIT_ENTRIES);
    for (uint32_t place = 0; place < RESILIENCE_KIT_ENTRIES; place++) {
        const ev_entry *entry = resilience_library.entries[place];
        CHECK_EQ_U64(test, entry->fixed_bytes, layout->bytes[place]);
        for (uint32_t index = 0; index < entry->field_count && next < layout->count; index++) {
            CHECK_EQ_U64(test, layout->fields[next].entry, place);
            expect_field(test, &entry->fields[index], &layout->fields[next]);
            next++;
        }
    }
    CHECK_EQ_U64(test, next, layout->count);
}

static void t_each_entry_has_its_name_and_its_place(ctest_t *test) {
    const resilience_kit_layout *layout = resilience_kit_read_layout();
    for (uint32_t place = 0; place < RESILIENCE_KIT_ENTRIES; place++) {
        core_str_t name = word(resilience_library.entries[place]->name);
        CHECK(test, core_str_starts_with(name, word("resilience.")));
        (void)resilience_kit_next(&name, ".");
        CHECK(test, core_str_eq(name, layout->names[place]));
    }
}

static void t_no_text_in_resilience(ctest_t *test) {
    for (uint32_t place = 0; place < RESILIENCE_KIT_ENTRIES; place++) {
        const ev_entry *entry = resilience_library.entries[place];
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
        CHECK_EQ_U64(test, entry->tail_max_bytes, 0);
    }
}

CTEST_SUITE("resilience_rows",
            {"each_field_stands_where_the_layout_says", t_each_field_stands_where_the_layout_says},
            {"each_entry_has_its_name_and_its_place", t_each_entry_has_its_name_and_its_place},
            {"no_text_in_resilience", t_no_text_in_resilience})

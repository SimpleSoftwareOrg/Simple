#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/design/stub/tests/designstub_kit.h"

static const char header_path[] = "lib/mod/door/catalog/door_catalog.h";
static const char source_path[] = "lib/mod/door/catalog/door_catalog.c";

static int build_moved(const char *fields) {
    designstub_kit_open();
    designstub_kit_leaf("app.one.book", "systems/app/one/book", "door.scan", "one.refused");
    designstub_kit_add("in door.moved from scanner\non door.moved gives one.refused\nevent door.moved draft ");
    designstub_kit_add(fields);
    designstub_kit_add("\n");
    return designstub_kit_build();
}

static bool is_refused(const char *fields, const char *rule) {
    return build_moved(fields) == 1 && designstub_kit_refused("leaf00.design", 19u, rule);
}

static void t_padding_and_ranges_and_size_asserts_are_emitted(ctest_t *test) {
    CHECK_EQ_I64(test, build_moved("code:u8(1..4) ticket:u64(0..1000) tag:char[3]"), 0);
    CHECK(test, designstub_kit_file_contains(header_path, "    uint8_t reserved_pad_1[7];\n    uint64_t ticket;\n"));
    CHECK(test, designstub_kit_file_contains(header_path, "    char tag[3];\n    uint8_t reserved_pad_19[5];\n"));
    CHECK(test, designstub_kit_file_contains(header_path, "_Static_assert(sizeof(door_moved) == 24, \"door.moved\");"));
    CHECK(test, designstub_kit_file_contains(header_path, "_Static_assert(offsetof(door_moved, ticket) == 8, \"offset\");"));
    CHECK(test, designstub_kit_file_contains(source_path, ".role = EV_RESERVED, .offset = offsetof(door_moved, reserved_pad_1), .count = 7}"));
    CHECK(test, designstub_kit_file_contains(source_path, ".bounded = true, .low = 1, .high = 4"));
    CHECK(test, designstub_kit_file_contains(source_path, ".bounded = true, .low = 0, .high = 1000"));
}

static const struct {
    const char *fields;
    const char *rule;
} refused_layouts[] = {
    {"ticket:float", "bad_type"},
    {"ticket:u8[0]", "bad_type"},
    {"ticket:char[257]", "bad_type"},
    {"ticket:u8(9..2)", "bad_range"},
    {"ticket:char(1..2)", "bad_range"},
    {"ticket:u8(0..256)", "bad_range"},
    {"ticket:u8(-1..5)", "bad_range"},
    {"ticket:i8(-129..5)", "bad_range"},
    {"ticket:u64[33]", "event_too_large"},
    {"ticket:u8[256] extra:u8", "event_too_large"},
};

static void t_an_event_that_cannot_be_laid_out_names_its_line(ctest_t *test) {
    for (size_t index = 0; index < sizeof refused_layouts / sizeof refused_layouts[0]; index++) {
        CHECK(test, is_refused(refused_layouts[index].fields, refused_layouts[index].rule));
    }
    CHECK_EQ_I64(test, build_moved("ticket:u8[256]"), 0);
    CHECK_EQ_I64(test, build_moved("ticket:i8(-128..127) extra:u8(0..255)"), 0);
}

static void t_a_missing_draft_is_refused_with_its_line(ctest_t *test) {
    designstub_kit_open();
    designstub_kit_leaf("app.one.book", "systems/app/one/book", "door.scan", "one.refused");
    designstub_kit_add("in door.moved from scanner\non door.moved gives one.refused\n");
    CHECK_EQ_I64(test, designstub_kit_build(), 1);
    CHECK(test, designstub_kit_refused("leaf00.design", 17u, "missing_draft"));
}

static void t_a_second_draft_with_other_fields_names_its_line(ctest_t *test) {
    designstub_kit_open();
    designstub_kit_leaf("app.one.book", "systems/app/one/book", "door.scan", "one.refused");
    designstub_kit_leaf("app.two.list", "systems/app/two/list", "door.wait", "two.refused");
    designstub_kit_add("event door.scan draft ticket:u32\n");
    CHECK_EQ_I64(test, designstub_kit_build(), 1);
    CHECK(test, designstub_kit_refused("leaf01.design", 17u, "other_layout"));
}

static void t_an_error_names_the_file_of_the_event(ctest_t *test) {
    designstub_kit_open();
    designstub_kit_leaf("app.two.list", "systems/app/two/list", "door.wait", "two.refused");
    designstub_kit_leaf("app.one.book", "systems/app/one/book", "door.scan", "one.refused");
    designstub_kit_add("event door.extra draft ticket:u64 ticket_too:float\n");
    CHECK_EQ_I64(test, designstub_kit_build(), 1);
    CHECK(test, designstub_kit_refused("leaf01.design", 17u, "bad_type"));
}

static uint32_t names_in_event(const designstub_event *event, const char *name) {
    uint32_t count = 0u;
    for (uint32_t index = 0; index < event->field_count; index++) {
        if (strcmp(designstub_kit_state.fields[event->first_field + index].name, name) == 0) count++;
    }
    return count;
}

static bool fields_are_different(void) {
    const designstub_event *event = &designstub_kit_state.events[0];
    if (strcmp(event->name, "door.moved") != 0) return false;
    for (uint32_t index = 0; index < event->field_count; index++) {
        if (names_in_event(event, designstub_kit_state.fields[event->first_field + index].name) != 1u) return false;
    }
    return true;
}

static void t_padding_takes_a_name_that_no_field_has(ctest_t *test) {
    CHECK_EQ_I64(test, build_moved("code:u8 ticket:u64 reserved_pad_1:u8"), 0);
    CHECK(test, fields_are_different());
    CHECK(test, designstub_kit_file_contains(header_path, "uint8_t reserved_pad_1_1[7];"));
    CHECK(test, designstub_kit_file_contains(header_path, "uint8_t reserved_pad_1;"));
    CHECK(test, designstub_kit_file_contains(header_path, "_Static_assert(offsetof(door_moved, reserved_pad_1) == 16,"));
    CHECK_EQ_I64(test, build_moved("code:u8 ticket:u64 reserved_pad_1:u8 reserved_pad_1_1:u8"), 0);
    CHECK(test, fields_are_different());
    CHECK(test, designstub_kit_file_contains(header_path, "uint8_t reserved_pad_1_2[7];"));
}

static void t_a_field_named_twice_is_refused_by_the_form(ctest_t *test) {
    CHECK_EQ_I64(test, build_moved("code:u8 code:u8"), 2);
    CHECK(test, designstub_kit_refused("leaf00.design", 19u, "twice"));
}

static void t_signed_ranges_are_written_as_c_numbers(ctest_t *test) {
    CHECK_EQ_I64(test, build_moved("ticket:i64(-9223372036854775808..9223372036854775807)"), 0);
    CHECK(test, designstub_kit_file_contains(source_path, ".low = INT64_MIN, .high = 9223372036854775807}"));
    CHECK_EQ_I64(test, build_moved("ticket:i64(-1..1) extra:u8"), 0);
    CHECK(test, designstub_kit_file_contains(source_path, ".low = -1, .high = 1}"));
}

CTEST_SUITE("designstub_layout",
            {"padding_and_ranges_and_size_asserts_are_emitted", t_padding_and_ranges_and_size_asserts_are_emitted},
            {"an_event_that_cannot_be_laid_out_names_its_line", t_an_event_that_cannot_be_laid_out_names_its_line},
            {"a_missing_draft_is_refused_with_its_line", t_a_missing_draft_is_refused_with_its_line},
            {"a_second_draft_with_other_fields_names_its_line", t_a_second_draft_with_other_fields_names_its_line},
            {"an_error_names_the_file_of_the_event", t_an_error_names_the_file_of_the_event},
            {"padding_takes_a_name_that_no_field_has", t_padding_takes_a_name_that_no_field_has},
            {"a_field_named_twice_is_refused_by_the_form", t_a_field_named_twice_is_refused_by_the_form},
            {"signed_ranges_are_written_as_c_numbers", t_signed_ranges_are_written_as_c_numbers})

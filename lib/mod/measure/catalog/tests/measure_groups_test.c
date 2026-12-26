#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/measure/catalog/measure_catalog.h"

static const ev_entry *const trace[] = {&measure_tap_entry, &measure_wire_entry, &measure_step_entry};
static const ev_entry *const use[] = {&measure_visit_entry, &measure_seen_entry, &measure_trouble_entry};
static const char *const harmless[] = {"source", "reserved", "screen_bytes", "element_bytes"};

static bool is_harmless(const char *name) {
    for (size_t index = 0; index < sizeof harmless / sizeof harmless[0]; index++) {
        if (strcmp(harmless[index], name) == 0) return true;
    }
    return false;
}

static bool has_field(const ev_entry *entry, const char *name) {
    for (size_t index = 0; index < entry->field_count; index++) {
        if (strcmp(entry->fields[index].name, name) == 0) return true;
    }
    return false;
}

static const char *shared_field(const ev_entry *one, const ev_entry *other) {
    for (size_t index = 0; index < one->field_count; index++) {
        const char *name = one->fields[index].name;
        if (!is_harmless(name) && has_field(other, name)) return name;
    }
    return "";
}

static void t_r3_use_and_trace_share_no_field(ctest_t *test) {
    for (size_t index = 0; index < sizeof use / sizeof use[0]; index++) {
        for (size_t other = 0; other < sizeof trace / sizeof trace[0]; other++) {
            CHECK_EQ_STR(test, shared_field(use[index], trace[other]), "");
        }
    }
}

static void t_a_visit_with_a_press_number_would_be_found(ctest_t *test) {
    ev_field fields[2] = {{.name = "source"}, {.name = "press_number"}};
    const ev_entry visit = {.name = "measure.visit", .fields = fields, .field_count = 2};
    CHECK_EQ_STR(test, shared_field(&visit, &measure_tap_entry), "press_number");
    CHECK_EQ_STR(test, shared_field(&visit, &measure_wire_entry), "press_number");
    fields[1].name = "visit";
    CHECK_EQ_STR(test, shared_field(&visit, &measure_seen_entry), "visit");
}

static void t_a_press_has_the_same_fields_in_tap_and_wire(ctest_t *test) {
    CHECK(test, has_field(&measure_tap_entry, "press_session") && has_field(&measure_wire_entry, "press_session"));
    CHECK(test, has_field(&measure_tap_entry, "press_number") && has_field(&measure_wire_entry, "press_number"));
    CHECK(test, has_field(&measure_wire_entry, "connection") && has_field(&measure_wire_entry, "line"));
}

CTEST_SUITE("measure_groups",
            {"r3_use_and_trace_share_no_field", t_r3_use_and_trace_share_no_field},
            {"a_visit_with_a_press_number_would_be_found", t_a_visit_with_a_press_number_would_be_found},
            {"a_press_has_the_same_fields_in_tap_and_wire", t_a_press_has_the_same_fields_in_tap_and_wire})

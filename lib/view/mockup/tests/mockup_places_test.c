#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/mockup/mockup_places.h"

static uint32_t places_kind(const char *component, const char *place) {
    for (uint32_t index = 0; index < mockup_component_count; index++) {
        const mockup_component *part = &mockup_components[index];
        if (strcmp(part->name, component) != 0) continue;
        for (uint32_t row = part->first; row < part->first + part->count; row++) {
            if (strcmp(mockup_places[row].name, place) == 0) return mockup_places[row].kind;
        }
    }
    return 0;
}

static uint32_t places_effect(const char *name) {
    for (uint32_t index = 0; index < mockup_function_count; index++) {
        if (strcmp(mockup_functions[index].name, name) == 0) return mockup_functions[index].effect;
    }
    return 0;
}

static void t_every_row_belongs_to_one_component(ctest_t *test) {
    uint32_t next = 0;
    CHECK_EQ_U64(test, mockup_catalog_count, 15);
    CHECK_EQ_U64(test, mockup_component_count, 81);
    for (uint32_t index = 0; index < mockup_component_count; index++) {
        const mockup_component *part = &mockup_components[index];
        CHECK_EQ_U64(test, part->first, next);
        CHECK(test, part->count > 0 && part->catalog < mockup_catalog_count);
        CHECK(test, (part->name[0] == '\0') == (index == 0));
        next += part->count;
    }
    CHECK_EQ_U64(test, next, 538);
    CHECK_EQ_U64(test, mockup_place_count, 538);
}

static void t_the_places_that_act_or_name_parts_are_there(ctest_t *test) {
    uint32_t kinds[MOCKUP_PLAIN + 1] = {0};
    for (uint32_t row = 0; row < mockup_place_count; row++) kinds[mockup_places[row].kind]++;
    CHECK_EQ_U64(test, kinds[MOCKUP_PART], 12);
    CHECK_EQ_U64(test, kinds[MOCKUP_PARTS], 28);
    CHECK_EQ_U64(test, kinds[MOCKUP_ACTION], 25);
    CHECK_EQ_U64(test, kinds[MOCKUP_BOUND], 218);
    CHECK_EQ_U64(test, kinds[MOCKUP_PLAIN], 255);
    CHECK_EQ_U64(test, places_kind("", "id"), MOCKUP_PART);
    CHECK_EQ_U64(test, places_kind("Tabs", "tabs[].child"), MOCKUP_PART);
    CHECK_EQ_U64(test, places_kind("Row", "children"), MOCKUP_PARTS);
    CHECK_EQ_U64(test, places_kind("DiffView", "foldAction"), MOCKUP_ACTION);
    CHECK_EQ_U64(test, places_kind("Button", "@checks[].condition"), MOCKUP_BOUND);
    CHECK_EQ_U64(test, places_kind("TreeList", "rows[].sign"), MOCKUP_PLAIN);
    CHECK_EQ_U64(test, places_kind("Tabs", "tabs"), 0);
}

static void t_functions_are_marked(ctest_t *test) {
    CHECK_EQ_U64(test, mockup_function_count, 22);
    CHECK_EQ_U64(test, places_effect("openUrl"), MOCKUP_OPENS);
    CHECK_EQ_U64(test, places_effect("navigate"), MOCKUP_OPENS);
    CHECK_EQ_U64(test, places_effect("formatDate"), MOCKUP_COMPUTES);
    CHECK_EQ_U64(test, places_effect("send"), 0);
}

CTEST_SUITE("mockup_places",
            {"every_row_belongs_to_one_component", t_every_row_belongs_to_one_component},
            {"the_places_that_act_or_name_parts_are_there", t_the_places_that_act_or_name_parts_are_there},
            {"functions_are_marked", t_functions_are_marked})

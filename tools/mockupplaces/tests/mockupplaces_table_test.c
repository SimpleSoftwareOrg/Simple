#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/mockup/mockup_places_text.h"
#include "tools/mockupplaces/small_json.h"
#include "tools/mockupplaces/small_table_txt.h"
#include "tools/mockupplaces/tests/mockupplaces_kit.h"

enum { TABLE_SOURCE = 65536 };

static char table_first[TABLE_SOURCE];

static uint32_t table_count(const char *text, const char *words) {
    uint32_t count = 0;
    for (const char *place = strstr(text, words); place != NULL; place = strstr(place + 1, words)) count++;
    return count;
}

static void t_the_table_in_the_tree_is_the_one_the_program_writes(ctest_t *test) {
    CHECK_EQ_STR(test, mockupplaces_kit_written(mockupplaces_kit_real()), (const char *)mockup_places_text);
}

static void t_two_runs_give_the_same_bytes(ctest_t *test) {
    const char *written = mockupplaces_kit_written(mockupplaces_kit_real());
    size_t length = strlen(written);
    CHECK_EQ_U64(test, length, 31970);
    if (length >= sizeof table_first) return;
    memcpy(table_first, written, length + 1);
    CHECK_EQ_STR(test, mockupplaces_kit_written(mockupplaces_kit_real()), table_first);
}

static void t_every_component_of_every_catalog_has_its_rows(ctest_t *test) {
    static const struct {
        const char *name;
        const char *entry;
        uint32_t components;
        uint32_t reserved;
    } catalogs[] = {
        {"\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",", "\", .catalog = 0, .first", 19, 0},
        {"\"io.github.simplesoftwareorg.jui.chart.v1\",", "\", .catalog = 1, .first", 7, 0},
        {"\"io.github.simplesoftwareorg.jui.code.v1\",", "\", .catalog = 2, .first", 1, 0},
        {"\"io.github.simplesoftwareorg.jui.display.v1\",", "\", .catalog = 3, .first", 6, 0},
        {"\"io.github.simplesoftwareorg.jui.dock.v1\",", "\", .catalog = 4, .first", 2, 0},
        {"\"io.github.simplesoftwareorg.jui.edit.v1\",", "\", .catalog = 5, .first", 1, 0},
        {"\"io.github.simplesoftwareorg.jui.form.v1\",", "\", .catalog = 6, .first", 8, 0},
        {"\"io.github.simplesoftwareorg.jui.log.v1\",", "\", .catalog = 7, .first", 1, 0},
        {"\"io.github.simplesoftwareorg.jui.mark.v1\",", "\", .catalog = 8, .first", 2, 0},
        {"\"io.github.simplesoftwareorg.jui.nav.v1\",", "\", .catalog = 9, .first", 7, 0},
        {"\"io.github.simplesoftwareorg.jui.overlay.v1\",", "\", .catalog = 10, .first", 8, 0},
        {"\"io.github.simplesoftwareorg.jui.pos.v1\",", "\", .catalog = 11, .first", 4, 0},
        {"\"io.github.simplesoftwareorg.jui.table.v1\",", "\", .catalog = 12, .first", 6, 0},
        {"\"io.github.simplesoftwareorg.jui.track.v1\",", "\", .catalog = 13, .first", 2, 0},
        {"\"io.github.simplesoftwareorg.jui.work.v1\",", "\", .catalog = 14, .first", 7, 0},
    };
    const char *written = mockupplaces_kit_written(mockupplaces_kit_real());
    for (size_t index = 0; index < sizeof catalogs / sizeof *catalogs; index++) {
        CHECK_EQ_U64(test, table_count(written, catalogs[index].name), 1);
        CHECK_EQ_U64(test, table_count(written, catalogs[index].entry), catalogs[index].components);
    }
}

static void t_a_part_in_a_list_in_an_object_is_found(ctest_t *test) {
    const char *functions = "{\"example.small\":{\"double\":\"computes\",\"leave\":\"opens\",\"fetch\":\"asks\"}}";
    mockupplaces_input input = mockupplaces_kit_one((const char *)mockupplaces_small, functions);
    input.extensions = core_str_from_cstr("{\"Label\":{\"more\":{\"$ref\":\"common_types.json#/$defs/DynamicBoolean\"}}}");
    CHECK_EQ_STR(test, mockupplaces_kit_written(input), (const char *)mockupplaces_small_table);
}

CTEST_SUITE("mockupplaces_table",
            {"the_table_in_the_tree_is_the_one_the_program_writes", t_the_table_in_the_tree_is_the_one_the_program_writes},
            {"two_runs_give_the_same_bytes", t_two_runs_give_the_same_bytes},
            {"every_component_of_every_catalog_has_its_rows", t_every_component_of_every_catalog_has_its_rows},
            {"a_part_in_a_list_in_an_object_is_found", t_a_part_in_a_list_in_an_object_is_found})

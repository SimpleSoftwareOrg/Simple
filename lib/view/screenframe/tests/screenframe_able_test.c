#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenframe/caps_able_json.h"
#include "lib/view/screenframe/caps_older_json.h"
#include "lib/view/screenframe/screenframe.h"

enum { ABLE_ARENA_BYTES = 1048576 };

static const char able_whole[] =
    "{\"1.0\":{\"supportedCatalogIds\":[\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"]},"
    "\"org_simplesoftware_jui_limits\":{\"messageDepth\":50,\"stringBytes\":8192},\"org_simplesoftware_jui_window\":{},"
    "\"org_simplesoftware_jui_basic\":{\"Text\":[\"juiVerbatim\"],\"TextField\":[\"readOnly\",\"maxLength\"],\"Button\":[\"juiShortcut\"]}}";

static bool able_of(core_str_t capabilities) {
    static _Alignas(16) unsigned char bytes[ABLE_ARENA_BYTES];
    core_arena_t arena;
    if (!core_arena_init(&arena, bytes, sizeof bytes)) return false;
    bool able = screenframe_draws_verbatim(capabilities, &arena);
    return able && core_arena_used(&arena) == 0;
}

static void t_a_page_that_names_the_flag_draws_words_as_they_stand(ctest_t *test) {
    CHECK(test, able_of(core_str_from_cstr(able_whole)));
    CHECK(test, able_of(core_str_from_cstr("{\"org_simplesoftware_jui_basic\":{\"Text\":[\"juiOther\",\"juiVerbatim\"]}}")));
}

static void t_the_renderer_s_own_lines_of_two_versions(ctest_t *test) {
    CHECK(test, able_of(core_str_from_cstr((const char *)caps_able_json)));
    CHECK(test, !able_of(core_str_from_cstr((const char *)caps_older_json)));
}

static void t_an_older_page_does_not(ctest_t *test) {
    static const char *const pages[] = {
        "",
        "{}",
        "null",
        "[]",
        "{\"1.0\":{\"supportedCatalogIds\":[\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"]}}",
        "{\"org_simplesoftware_jui_basic\":{}}",
        "{\"org_simplesoftware_jui_basic\":{\"Text\":[]}}",
        "{\"org_simplesoftware_jui_basic\":{\"Text\":[\"juiOther\"]}}",
        "{\"org_simplesoftware_jui_basic\":{\"TextField\":[\"readOnly\",\"maxLength\"],\"Button\":[\"juiShortcut\"]}}",
    };
    for (size_t index = 0; index < sizeof pages / sizeof *pages; index++) CHECK(test, !able_of(core_str_from_cstr(pages[index])));
}

static void t_a_flag_in_another_place_or_form_does_not_count(ctest_t *test) {
    static const char *const pages[] = {
        "{\"org_simplesoftware_jui_basic\":{\"TextField\":[\"juiVerbatim\"]}}",
        "{\"org_simplesoftware_jui_basic\":{\"Text\":\"juiVerbatim\"}}",
        "{\"org_simplesoftware_jui_basic\":{\"Text\":{\"juiVerbatim\":true}}}",
        "{\"org_simplesoftware_jui_basic\":{\"Text\":{\"juiOther\":\"juiVerbatim\"}}}",
        "{\"org_simplesoftware_jui_basic\":{\"Text\":[[\"juiVerbatim\"]]}}",
        "{\"org_simplesoftware_jui_basic\":{\"Text\":[\"juiverbatim\",\"juiVerbatim2\",\"\"]}}",
        "{\"org_simplesoftware_jui_basic\":[{\"Text\":[\"juiVerbatim\"]}]}",
        "{\"1.0\":{\"org_simplesoftware_jui_basic\":{\"Text\":[\"juiVerbatim\"]}}}",
        "{\"Text\":[\"juiVerbatim\"]}",
    };
    for (size_t index = 0; index < sizeof pages / sizeof *pages; index++) CHECK(test, !able_of(core_str_from_cstr(pages[index])));
}

static void t_cut_and_too_long_ones_do_not_count(ctest_t *test) {
    static char bytes[SCREENFRAME_CAPABILITIES_MAX + 1];
    size_t length = strlen(able_whole);
    for (size_t cut = 0; cut < length; cut++) CHECK(test, !able_of((core_str_t){.ptr = able_whole, .len = cut}));
    memset(bytes, ' ', sizeof bytes);
    memcpy(bytes, able_whole, length);
    CHECK(test, able_of((core_str_t){.ptr = bytes, .len = SCREENFRAME_CAPABILITIES_MAX}));
    CHECK(test, !able_of((core_str_t){.ptr = bytes, .len = sizeof bytes}));
}

CTEST_SUITE("screenframe_able",
            {"a_page_that_names_the_flag_draws_words_as_they_stand", t_a_page_that_names_the_flag_draws_words_as_they_stand},
            {"the_renderer_s_own_lines_of_two_versions", t_the_renderer_s_own_lines_of_two_versions},
            {"an_older_page_does_not", t_an_older_page_does_not},
            {"a_flag_in_another_place_or_form_does_not_count", t_a_flag_in_another_place_or_form_does_not_count},
            {"cut_and_too_long_ones_do_not_count", t_cut_and_too_long_ones_do_not_count})

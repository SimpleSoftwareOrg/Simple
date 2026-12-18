#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"

static const char *const listed[] = {"lamp_light", NULL, "lamp_list"};
static const declare_server server = {.name = "x", .service_tools = listed, .service_tool_count = 3};

static bool may(const declare_server *asked, const char *tool) {
    const declare_table table = {.server = asked};
    return declare_service_may(&table, core_str_from_cstr(tool));
}

static void t_only_listed_names_are_allowed(ctest_t *test) {
    CHECK(test, may(&server, "lamp_light"));
    CHECK(test, may(&server, "lamp_list"));
    CHECK(test, !may(&server, "lamp_drop"));
    CHECK(test, !may(&server, "lamp_lis"));
    CHECK(test, !may(&server, "lamp_lists"));
    CHECK(test, !may(&server, "Lamp_list"));
    CHECK(test, !may(&server, ""));
}

static void t_no_list_allows_nothing(ctest_t *test) {
    static const declare_server bare = {.name = "x"};
    static const declare_server counted = {.name = "x", .service_tool_count = 1};
    static const declare_server empty = {.name = "x", .service_tools = listed};
    CHECK(test, !may(NULL, "lamp_light"));
    CHECK(test, !may(&bare, "lamp_light"));
    CHECK(test, !may(&counted, "lamp_light"));
    CHECK(test, !may(&empty, "lamp_light"));
    CHECK(test, !declare_service_may(NULL, core_str_from_cstr("lamp_light")));
    CHECK(test, !declare_service_may(&(const declare_table){.server = &server}, (core_str_t){NULL, 4}));
}

CTEST_SUITE("declare_service", {"only_listed_names_are_allowed", t_only_listed_names_are_allowed},
            {"no_list_allows_nothing", t_no_list_allows_nothing})

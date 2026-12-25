#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"

static const char *const listed[] = {"lamp_light", NULL, "lamp_list"};
static const declare_service rows[] = {{.email = "a@service.test", .tools = listed, .identity = 4, .tool_count = 3},
                                       {.email = "b@service.test", .tools = listed, .identity = 5}};
static const declare_server server = {.name = "x", .services = rows, .service_count = 2};

static bool calls(const declare_service *service, const char *tool) {
    return declare_service_calls(service, core_str_from_cstr(tool));
}

static void t_a_service_is_found_by_its_identity(ctest_t *test) {
    const declare_table table = {.server = &server};
    static const declare_server bare = {.name = "x", .service_count = 1};
    const declare_table without = {.server = &bare};
    CHECK(test, declare_service_of(&table, 4) == &rows[0]);
    CHECK(test, declare_service_of(&table, 5) == &rows[1]);
    CHECK(test, declare_service_of(&table, 2) == NULL && declare_service_of(&table, 6) == NULL);
    CHECK(test, declare_service_of(&without, 4) == NULL);
    CHECK(test, declare_service_of(&(const declare_table){.server = NULL}, 4) == NULL);
    CHECK(test, declare_service_of(NULL, 4) == NULL);
}

static void t_only_the_exact_listed_names_may_be_called(ctest_t *test) {
    CHECK(test, calls(&rows[0], "lamp_light") && calls(&rows[0], "lamp_list"));
    CHECK(test, !calls(&rows[0], "lamp_lis") && !calls(&rows[0], "lamp_lists") && !calls(&rows[0], "Lamp_list"));
    CHECK(test, !calls(&rows[0], "") && !declare_service_calls(&rows[0], (core_str_t){NULL, 4}));
}

static void t_a_service_without_a_list_may_call_nothing(ctest_t *test) {
    static const declare_service counted = {.identity = 4, .tool_count = 1};
    CHECK(test, !calls(&rows[1], "lamp_light"));
    CHECK(test, !calls(&counted, "lamp_light"));
    CHECK(test, !calls(NULL, "lamp_light"));
}

CTEST_SUITE("declare_worker", {"a_service_is_found_by_its_identity", t_a_service_is_found_by_its_identity},
            {"only_the_exact_listed_names_may_be_called", t_only_the_exact_listed_names_may_be_called},
            {"a_service_without_a_list_may_call_nothing", t_a_service_without_a_list_may_call_nothing})

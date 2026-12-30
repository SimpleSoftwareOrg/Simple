#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"

static const char *const listed[] = {"lamp_light", NULL, "lamp_list"};
static const char *const desk_listed[] = {"desk_claim", "desk_blob"};
static const char *const inbox_listed[] = {"inbox_submit", "inbox_known"};
static const declare_server server = {.name = "x", .service_tools = listed, .desk_tools = desk_listed,
                                      .inbox_tools = inbox_listed, .service_tool_count = 3,
                                      .desk_tool_count = 2, .inbox_tool_count = 2};

static bool may(const declare_server *asked, const char *tool) {
    const declare_table table = {.server = asked};
    return declare_service_may(&table, core_str_from_cstr(tool));
}

static bool may_as(uint8_t caller, const char *tool) {
    const declare_table table = {.server = &server};
    return declare_service_may_as(&table, caller, core_str_from_cstr(tool));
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

static void t_each_service_is_limited_to_its_own_list(ctest_t *test) {
    static const struct {
        uint8_t caller;
        const char *tool;
        bool allowed;
    } cases[] = {
        {CALL_CALLER_READER, "lamp_light", true},  {CALL_CALLER_READER, "desk_claim", false},
        {CALL_CALLER_READER, "inbox_submit", false}, {CALL_CALLER_DESK, "desk_claim", true},
        {CALL_CALLER_DESK, "lamp_light", false},   {CALL_CALLER_DESK, "inbox_submit", false},
        {CALL_CALLER_INBOX, "inbox_known", true},  {CALL_CALLER_INBOX, "desk_blob", false},
        {CALL_CALLER_PERSON, "lamp_light", false}, {CALL_CALLER_LOGGED, "desk_claim", false},
        {0, "lamp_light", false},                  {6, "inbox_submit", false},
        {255, "desk_claim", false},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK_EQ_I64(test, may_as(cases[index].caller, cases[index].tool), cases[index].allowed);
    }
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
            {"each_service_is_limited_to_its_own_list", t_each_service_is_limited_to_its_own_list},
            {"no_list_allows_nothing", t_no_list_allows_nothing})

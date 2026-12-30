#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootapp/rootapp.h"

enum { ROOM_BYTES = 4096, ROOM_ROWS = 64 };

static _Alignas(8) unsigned char states[ROOM_BYTES];
static _Alignas(8) unsigned char tables[ROOM_BYTES];
static _Alignas(8) evplan_kind kinds[ROOM_ROWS];
static rootapp application;

static const ev_system lone = {.name = "front", .step_bytes = 1024};
static const ev_system *const systems[] = {&lone};
static const ev_application small = {.name = "demo", .systems = systems, .system_count = 1};
static const evhost_config small_host = {.application = &small};

static evseat_room room_of(void) {
    return (evseat_room){.states = states, .state_bytes = sizeof states, .tables = tables, .table_bytes = sizeof tables,
                         .plan = {.kinds = kinds, .kind_cap = 1}};
}

static bool local_allowed;

static const char *refusal(const rootapp_export *exported) {
    const evseat_room room = room_of();
    const rootapp_host host = {.room = &room, .local_allowed = local_allowed};
    rootapp_state state = rootapp_begin(&application, exported, &host);
    for (uint32_t turn = 0; state == ROOTAPP_GOING && turn < EV_MAX_SYSTEMS + 1u; turn++) state = rootapp_turn(&application);
    return state == ROOTAPP_REFUSED ? application.sentence : "taken";
}

static void t_another_boundary_is_refused(ctest_t *test) {
    static const char SENTENCE[] = "the application was built for another version of the program";
    static const root_config config = {.host = &small_host};
    rootapp_export exported = {.contract = ROOTAPP_CONTRACT + 1u, .shape = ROOTAPP_SHAPE, .text = ROOTAPP_TEXT, .config = &config};
    CHECK_EQ_STR(test, refusal(&exported), SENTENCE);
    exported = (rootapp_export){.contract = ROOTAPP_CONTRACT, .shape = ROOTAPP_SHAPE + 1u, .text = ROOTAPP_TEXT, .config = &config};
    CHECK_EQ_STR(test, refusal(&exported), SENTENCE);
    exported = (rootapp_export){.contract = ROOTAPP_CONTRACT, .shape = ROOTAPP_SHAPE, .text = ROOTAPP_TEXT + 1u, .config = &config};
    CHECK_EQ_STR(test, refusal(&exported), SENTENCE);
    CHECK_EQ_STR(test, refusal(NULL), "the application is missing");
}

static void t_an_application_that_is_not_whole_is_refused(ctest_t *test) {
    static const evhost_config empty_host;
    root_config config = {.host = NULL};
    const rootapp_export exported = {.contract = ROOTAPP_CONTRACT, .shape = ROOTAPP_SHAPE, .text = ROOTAPP_TEXT, .config = &config};
    CHECK_EQ_STR(test, refusal(&exported), "the application is not whole");
    config.host = &empty_host;
    CHECK_EQ_STR(test, refusal(&exported), "the application is not whole");
}

static void t_drivers_and_memory_of_the_application_are_refused(ctest_t *test) {
    static const root_driver_spec driver;
    static const evhost_config own_host = {.application = &small, .memory = {.bytes = states}};
    root_config config = {.host = &small_host, .drivers = &driver};
    const rootapp_export exported = {.contract = ROOTAPP_CONTRACT, .shape = ROOTAPP_SHAPE, .text = ROOTAPP_TEXT, .config = &config};
    CHECK_EQ_STR(test, refusal(&exported), "the application brings drivers of its own");
    config = (root_config){.host = &own_host};
    CHECK_EQ_STR(test, refusal(&exported), "the application brings memory or ports of its own");
}

static void t_only_the_program_decides_about_a_local_sign_in(ctest_t *test) {
    static const char SENTENCE[] = "the application wants a local sign-in, and this program does not allow one";
    static const root_config config = {.host = &small_host, .local_access = true};
    static const rootapp_export exported = {.contract = ROOTAPP_CONTRACT, .shape = ROOTAPP_SHAPE, .text = ROOTAPP_TEXT, .config = &config};
    local_allowed = false;
    CHECK_EQ_STR(test, refusal(&exported), SENTENCE);
    local_allowed = true;
    CHECK(test, strcmp(refusal(&exported), SENTENCE) != 0);
    local_allowed = false;
}

static void t_a_room_that_is_too_small_is_named_with_both_numbers(ctest_t *test) {
    static const root_config config = {.host = &small_host};
    static const rootapp_export exported = {.contract = ROOTAPP_CONTRACT, .shape = ROOTAPP_SHAPE, .text = ROOTAPP_TEXT, .config = &config};
    const char *sentence = refusal(&exported);
    CHECK(test, strstr(sentence, "the application needs ") == sentence);
    CHECK(test, strstr(sentence, " rows of the plan, this program has 1") != NULL);
    CHECK_EQ_I64(test, rootapp_turn(&application), ROOTAPP_REFUSED);
    CHECK_EQ_I64(test, rootapp_begin(NULL, &exported, NULL), ROOTAPP_REFUSED);
}

CTEST_SUITE("rootapp",
            {"another_boundary_is_refused", t_another_boundary_is_refused},
            {"an_application_that_is_not_whole_is_refused", t_an_application_that_is_not_whole_is_refused},
            {"drivers_and_memory_of_the_application_are_refused", t_drivers_and_memory_of_the_application_are_refused},
            {"only_the_program_decides_about_a_local_sign_in", t_only_the_program_decides_about_a_local_sign_in},
            {"a_room_that_is_too_small_is_named_with_both_numbers", t_a_room_that_is_too_small_is_named_with_both_numbers})

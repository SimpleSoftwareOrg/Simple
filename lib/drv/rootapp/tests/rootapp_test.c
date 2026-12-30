#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootapp/rootapp.h"

enum { ROOM_BYTES = 4096, ROOM_ROWS = 64, PAGE_BYTES = 256, PAGE_ALIGN = ROOT_PAGE_ROOM_ALIGN };

static _Alignas(8) unsigned char states[ROOM_BYTES];
static _Alignas(8) unsigned char tables[ROOM_BYTES];
static _Alignas(8) evplan_kind kinds[ROOM_ROWS];
static _Alignas(PAGE_ALIGN) unsigned char page_room[PAGE_BYTES];
static unsigned char *page_at = page_room;
static rootapp application;

static const ev_system lone = {.name = "front", .step_bytes = 1024};
static const ev_system *const systems[] = {&lone};
static const ev_application small = {.name = "demo", .systems = systems, .system_count = 1};
static const evhost_config small_host = {.application = &small};

static evseat_room room_of(void) {
    return (evseat_room){.states = states, .state_bytes = sizeof states, .tables = tables, .table_bytes = sizeof tables,
                         .plan = {.kinds = kinds, .kind_cap = 1}};
}

static rootapp_export whole(const root_config *config) {
    return (rootapp_export){.contract = ROOTAPP_CONTRACT, .text = {ROOTAPP_TEXT_0, ROOTAPP_TEXT_1, ROOTAPP_TEXT_2, ROOTAPP_TEXT_3},
                            .shape = ROOTAPP_SHAPE, .config = config};
}

static bool local_allowed;

static const char *refusal(const rootapp_export *exported) {
    const evseat_room room = room_of();
    const rootapp_host host = {.room = &room, .page_room = page_at, .page_room_bytes = PAGE_BYTES, .local_allowed = local_allowed};
    rootapp_state state = rootapp_begin(&application, exported, &host);
    for (uint32_t turn = 0; state == ROOTAPP_GOING && turn < EV_MAX_SYSTEMS + 1u; turn++) state = rootapp_turn(&application);
    return state == ROOTAPP_REFUSED ? application.sentence : "taken";
}

static void t_another_boundary_is_refused(ctest_t *test) {
    static const char SENTENCE[] = "the application was built for another version of the program";
    static const root_config config = {.host = &small_host};
    rootapp_export exported = whole(&config);
    exported.contract++;
    CHECK_EQ_STR(test, refusal(&exported), SENTENCE);
    exported = whole(&config);
    exported.shape++;
    CHECK_EQ_STR(test, refusal(&exported), SENTENCE);
    for (size_t index = 0; index < ROOTAPP_TEXTS; index++) {
        exported = whole(&config);
        exported.text[index]++;
        CHECK_EQ_STR(test, refusal(&exported), SENTENCE);
    }
    CHECK_EQ_STR(test, refusal(NULL), "the application is missing");
}

static void t_an_application_that_is_not_whole_is_refused(ctest_t *test) {
    static const evhost_config empty_host;
    root_config config = {.host = NULL};
    const rootapp_export exported = whole(&config);
    CHECK_EQ_STR(test, refusal(&exported), "the application is not whole");
    config.host = &empty_host;
    CHECK_EQ_STR(test, refusal(&exported), "the application is not whole");
}

static void t_drivers_and_memory_of_the_application_are_refused(ctest_t *test) {
    static const root_driver_spec driver;
    static const evhost_config own_host = {.application = &small, .memory = {.bytes = states}};
    root_config config = {.host = &small_host, .drivers = &driver};
    const rootapp_export exported = whole(&config);
    CHECK_EQ_STR(test, refusal(&exported), "the application brings drivers of its own");
    config = (root_config){.host = &own_host};
    CHECK_EQ_STR(test, refusal(&exported), "the application brings memory or ports of its own");
}

static void t_only_the_program_decides_about_a_local_sign_in(ctest_t *test) {
    static const char SENTENCE[] = "the application wants a local sign-in, and this program does not allow one";
    static const root_config config = {.host = &small_host, .local_access = true};
    const rootapp_export exported = whole(&config);
    local_allowed = false;
    CHECK_EQ_STR(test, refusal(&exported), SENTENCE);
    local_allowed = true;
    CHECK(test, strcmp(refusal(&exported), SENTENCE) != 0);
    local_allowed = false;
}

static void t_only_the_program_says_which_file_the_application_is(ctest_t *test) {
    const root_config config = {.host = &small_host, .application = "000000000000"};
    const evseat_room room = room_of();
    const rootapp_host host = {.room = &room, .digits = "fedcba987654"};
    const rootapp_export exported = whole(&config);
    CHECK_EQ_I64(test, rootapp_begin(&application, &exported, &host), ROOTAPP_GOING);
    CHECK_EQ_STR(test, application.config.application, "fedcba987654");
}

static void t_a_room_that_is_too_small_is_named_with_both_numbers(ctest_t *test) {
    static const root_config config = {.host = &small_host};
    const rootapp_export exported = whole(&config);
    const char *sentence = refusal(&exported);
    CHECK(test, strstr(sentence, "the application needs ") == sentence);
    CHECK(test, strstr(sentence, " rows of the plan, this program has 1") != NULL);
    CHECK_EQ_I64(test, rootapp_turn(&application), ROOTAPP_REFUSED);
    CHECK_EQ_I64(test, rootapp_begin(NULL, &exported, NULL), ROOTAPP_REFUSED);
}

static void t_the_page_gets_the_room_of_the_program(ctest_t *test) {
    static const char SENTENCE[] = "the page of the application needs more room than this program has";
    static root_club_page switched = {.room_bytes = PAGE_BYTES, .room_align = PAGE_ALIGN};
    static const root_club_page page = {.room_bytes = PAGE_BYTES, .room_align = 1, .switched = &switched};
    static const root_config config = {.host = &small_host, .club_page = &page};
    const rootapp_export exported = whole(&config);
    CHECK(test, strcmp(refusal(&exported), SENTENCE) != 0);
    CHECK(test, application.page.asks.context == page_room && application.page.presses.context == page_room);
    CHECK(test, application.page.switched == &application.switched && application.switched.asks.context == page_room);
    switched.room_bytes++;
    CHECK_EQ_STR(test, refusal(&exported), SENTENCE);
    switched.room_bytes--;
    switched.room_align = PAGE_ALIGN - 1;
    CHECK_EQ_STR(test, refusal(&exported), SENTENCE);
    switched.room_align = PAGE_ALIGN;
    page_at = NULL;
    CHECK_EQ_STR(test, refusal(&exported), SENTENCE);
    page_at = page_room;
}

static void t_a_page_without_a_room_keeps_its_own(ctest_t *test) {
    const root_club_page page = {.asks = {.context = states}, .presses = {.context = tables}};
    static root_club_page seated;
    CHECK(test, root_club_page_seat(&seated, &page, NULL, 0));
    CHECK(test, seated.asks.context == states && seated.presses.context == tables);
    CHECK(test, !root_club_page_seat(NULL, &page, NULL, 0) && !root_club_page_seat(&seated, NULL, NULL, 0));
}

CTEST_SUITE("rootapp",
            {"another_boundary_is_refused", t_another_boundary_is_refused},
            {"an_application_that_is_not_whole_is_refused", t_an_application_that_is_not_whole_is_refused},
            {"drivers_and_memory_of_the_application_are_refused", t_drivers_and_memory_of_the_application_are_refused},
            {"only_the_program_decides_about_a_local_sign_in", t_only_the_program_decides_about_a_local_sign_in},
            {"the_page_gets_the_room_of_the_program", t_the_page_gets_the_room_of_the_program},
            {"a_page_without_a_room_keeps_its_own", t_a_page_without_a_room_keeps_its_own},
            {"only_the_program_says_which_file_the_application_is", t_only_the_program_says_which_file_the_application_is},
            {"a_room_that_is_too_small_is_named_with_both_numbers", t_a_room_that_is_too_small_is_named_with_both_numbers})

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "lib/drv/pageserve/pageserve.h"

enum { DESK_PLACES = PAGESERVE_CONNECTIONS, DESK_STEPS = 512, DESK_LINES = 32768 };

typedef struct desk_look {
    const char *address;
    const char *email;
    uint32_t person;
} desk_look;

static const desk_look DESK_LOOKS[DESK_PLACES] = {
    {"/", "caller01@example.org", 1}, {"/shifts", "caller02@example.org", 2}, {"/", "caller06@example.org", 0}, {"/shifts", "caller03@example.org", 3},
    {"/", "caller05@example.org", 0}, {"/", "caller02@example.org", 2}, {"/night/2027-01-16", "caller03@example.org", 3}, {"/menu", "caller04@example.org", 4}};

static char desk_bytes[DESK_PLACES][DESK_LINES];
static char desk_alone[DESK_PLACES][DESK_LINES];
static core_buf_t desk_lines[DESK_PLACES];
static pageserve_step desk_steps[DESK_PLACES];

static const pageserve_asks *desk_asks(void) {
    return &clubd_blocks_page.asks;
}

static bool desk_club(void) {
    return page_kit_start("PAGE_BLOCKS=on\nPAGE_LINKS=keys=https://keys.example.org;site=https://www.example.org\n") && page_kit_club();
}

static bool desk_begin(uint32_t place, const desk_look *look) {
    uint8_t standing = look->person == 0 ? PAGESERVE_NOBODY : PAGESERVE_KNOWN;
    pageserve_ask ask = {.address = core_str_from_cstr(look->address), .email = core_str_from_cstr(look->email),
                         .person = {.number = look->person, .standing = standing}, .wide = 412, .line = 38,
                         .now_utc = hostsim_wall_ms(&clubd_kit_sim) / 1000};
    memset(desk_bytes[place], 0, sizeof desk_bytes[place]);
    desk_steps[place] = PAGESERVE_MORE;
    desk_asks()->ops->turn_to(desk_asks()->context, place);
    return core_buf_init(&desk_lines[place], desk_bytes[place], sizeof desk_bytes[place] - 1u) && desk_asks()->ops->begin(desk_asks()->context, &ask);
}

static bool desk_begin_viewer(const char *address) {
    pageserve_ask ask = {.address = core_str_from_cstr(address), .person = {.standing = PAGESERVE_VIEWER}, .wide = 412, .line = 38,
                         .now_utc = hostsim_wall_ms(&clubd_kit_sim) / 1000};
    memset(desk_bytes[4], 0, sizeof desk_bytes[4]);
    desk_steps[4] = PAGESERVE_MORE;
    desk_asks()->ops->turn_to(desk_asks()->context, 4);
    return core_buf_init(&desk_lines[4], desk_bytes[4], sizeof desk_bytes[4] - 1u) && desk_asks()->ops->begin(desk_asks()->context, &ask);
}

static pageserve_step desk_step(uint32_t place) {
    if (desk_steps[place] != PAGESERVE_MORE && desk_steps[place] != PAGESERVE_WAITS) return desk_steps[place];
    desk_asks()->ops->turn_to(desk_asks()->context, place);
    desk_steps[place] = desk_asks()->ops->step(desk_asks()->context, &desk_lines[place]);
    return desk_steps[place];
}

static pageserve_step desk_finish(uint32_t place) {
    for (uint32_t count = 0; count < DESK_STEPS; count++) (void)desk_step(place);
    return desk_steps[place];
}

static void desk_check_alone(ctest_t *test) {
    for (uint32_t place = 0; place < DESK_PLACES; place++) {
        CHECK(test, desk_begin(0, &DESK_LOOKS[place]));
        CHECK_EQ_U64(test, desk_finish(0), PAGESERVE_DONE);
        CHECK(test, strlen(desk_bytes[0]) > 0);
        memcpy(desk_alone[place], desk_bytes[0], sizeof desk_alone[place]);
    }
}

static void t_eight_looks_step_by_step_in_turn_are_not_mixed_up(ctest_t *test) {
    CHECK(test, desk_club());
    desk_check_alone(test);
    for (uint32_t place = 0; place < DESK_PLACES; place++) CHECK(test, desk_begin(place, &DESK_LOOKS[place]));
    for (uint32_t turn = 0; turn < DESK_STEPS; turn++) {
        for (uint32_t place = 0; place < DESK_PLACES; place++) (void)desk_step(DESK_PLACES - 1u - place);
    }
    for (uint32_t place = 0; place < DESK_PLACES; place++) {
        CHECK_EQ_U64(test, desk_steps[place], PAGESERVE_DONE);
        CHECK_EQ_STR(test, desk_bytes[place], desk_alone[place]);
    }
}

static void t_a_second_reader_of_the_first_page_waits_for_the_first(ctest_t *test) {
    CHECK(test, desk_club() && desk_begin(3, &DESK_LOOKS[2]) && desk_begin(5, &DESK_LOOKS[4]));
    CHECK_EQ_U64(test, desk_step(3), PAGESERVE_MORE);
    CHECK_EQ_U64(test, desk_step(5), PAGESERVE_WAITS);
    CHECK_EQ_U64(test, desk_step(5), PAGESERVE_WAITS);
    CHECK_EQ_U64(test, desk_finish(3), PAGESERVE_DONE);
    CHECK_EQ_U64(test, desk_finish(5), PAGESERVE_DONE);
}

static void t_a_look_that_is_dropped_makes_room(ctest_t *test) {
    CHECK(test, desk_club() && desk_begin(3, &DESK_LOOKS[2]) && desk_begin(5, &DESK_LOOKS[4]));
    CHECK_EQ_U64(test, desk_step(3), PAGESERVE_MORE);
    desk_asks()->ops->turn_to(desk_asks()->context, 3);
    desk_asks()->ops->drop(desk_asks()->context);
    CHECK_EQ_U64(test, desk_asks()->ops->step(desk_asks()->context, &desk_lines[3]), PAGESERVE_FAILED);
    CHECK_EQ_U64(test, desk_finish(5), PAGESERVE_DONE);
    CHECK(test, desk_begin(3, &DESK_LOOKS[1]));
    CHECK_EQ_U64(test, desk_finish(3), PAGESERVE_DONE);
}

static void t_a_look_that_cannot_begin_keeps_no_place(ctest_t *test) {
    static const desk_look gone = {"/", "caller02@example.org", 99};
    CHECK(test, desk_club() && !desk_begin(4, &gone) && clubd_blocks_free());
    CHECK(test, desk_begin(4, &DESK_LOOKS[1]) && !desk_begin(4, &gone) && clubd_blocks_free());
}

static void t_a_first_page_that_cannot_begin_keeps_no_place(ctest_t *test) {
    CHECK(test, desk_club() && desk_begin_viewer("/?area=pay") && !clubd_blocks_free());
    CHECK_EQ_U64(test, desk_finish(4), PAGESERVE_FAILED);
    CHECK(test, clubd_blocks_free());
}

static void t_a_person_removed_loses_only_their_own_look(ctest_t *test) {
    CHECK(test, desk_club() && desk_begin(0, &DESK_LOOKS[3]) && desk_begin(6, &DESK_LOOKS[1]));
    CHECK_EQ_U64(test, desk_step(0), PAGESERVE_MORE);
    CHECK_EQ_U64(test, desk_step(6), PAGESERVE_MORE);
    CHECK(test, keys_kit_call("caller01", "people", "\"action\":\"remove\",\"person\":2"));
    CHECK_EQ_U64(test, desk_finish(6), PAGESERVE_FAILED);
    CHECK_EQ_STR(test, desk_bytes[6], "");
    CHECK_EQ_U64(test, desk_finish(0), PAGESERVE_DONE);
}

static void t_the_shift_of_tonight_stands_once_on_the_first_page(ctest_t *test) {
    CHECK(test, desk_club() && desk_begin(0, &DESK_LOOKS[5]) && desk_begin(1, &DESK_LOOKS[1]));
    CHECK_EQ_U64(test, desk_finish(0), PAGESERVE_DONE);
    CHECK(test, strstr(desk_bytes[0], "\"my_position\":\"Bar\"") != NULL && strstr(desk_bytes[0], "\"near\":\"tonight\"") == NULL);
    CHECK_EQ_U64(test, desk_finish(1), PAGESERVE_DONE);
    CHECK(test, strstr(desk_bytes[1], "\"night_day\":\"2027-01-15\"") != NULL && strstr(desk_bytes[1], "\"near\":\"tonight\"") != NULL);
}

static void t_who_does_not_work_tonight_reads_of_no_other_shift(ctest_t *test) {
    CHECK(test, desk_club() && desk_begin(0, &DESK_LOOKS[0]));
    CHECK_EQ_U64(test, desk_finish(0), PAGESERVE_DONE);
    CHECK(test, strstr(desk_bytes[0], "You do not work tonight.") != NULL && strstr(desk_bytes[0], "No other shift") == NULL);
}

static void t_without_an_owner_nobody_gets_a_page(ctest_t *test) {
    CHECK(test, desk_club() && clubd_blocks_page.owned(desk_asks()->context));
    CHECK(test, page_kit_start_without_owner());
    clubd_blocks_page.told(desk_asks()->context, &(root_page_facts){.ports = &clubd_kit_sim.memory.pages.ports});
    CHECK(test, !clubd_blocks_page.owned(desk_asks()->context));
}

CTEST_SUITE("clubd_page_blocks_desk", {"eight_looks_step_by_step_in_turn_are_not_mixed_up", t_eight_looks_step_by_step_in_turn_are_not_mixed_up},
            {"a_second_reader_of_the_first_page_waits_for_the_first", t_a_second_reader_of_the_first_page_waits_for_the_first},
            {"a_look_that_is_dropped_makes_room", t_a_look_that_is_dropped_makes_room},
            {"a_look_that_cannot_begin_keeps_no_place", t_a_look_that_cannot_begin_keeps_no_place},
            {"a_first_page_that_cannot_begin_keeps_no_place", t_a_first_page_that_cannot_begin_keeps_no_place},
            {"a_person_removed_loses_only_their_own_look", t_a_person_removed_loses_only_their_own_look},
            {"the_shift_of_tonight_stands_once_on_the_first_page", t_the_shift_of_tonight_stands_once_on_the_first_page},
            {"who_does_not_work_tonight_reads_of_no_other_shift", t_who_does_not_work_tonight_reads_of_no_other_shift},
            {"without_an_owner_nobody_gets_a_page", t_without_an_owner_nobody_gets_a_page})

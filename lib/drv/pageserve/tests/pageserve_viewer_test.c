#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/src/pageserve_internal.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"
#include "lib/sim/hostsim/hostsim.h"

enum { VIEWER_NOW_HOUR_MS = 3600000, VIEWER_LONG = 129 };

static const char VIEWER_LOOK[] = "/look?at=/&wide=412&line=38";
static const char VIEWER_SLOW[] = "/look?at=/slow&wide=412&line=38";
static const char VIEWER_SAID[] = "I viewer 10:00: look 1\n";

static core_str_t viewer_named;

static bool viewer_start(void) {
    if (!pageserve_kit_start()) return false;
    pageserve_kit_driver.config.signin.site.token.audience = hostsim_setting("audience");
    viewer_named = hostsim_setting("reader_client_id");
    pageserve_kit_driver.config.signin.site.viewer = &viewer_named;
    return viewer_named.len > 0;
}

static pageserve_kit_ask viewer_ask(const char *target, const char *name) {
    pageserve_kit_ask ask = pageserve_kit_get(target);
    ask.token = pageserve_kit_token(name);
    return ask;
}

static uint32_t viewer_told(const char *target, const char *name) {
    pageserve_kit_ask ask = viewer_ask(target, name);
    return pageserve_kit_told(&ask);
}

static uint32_t viewer_filled(const char *target, uint32_t most) {
    uint32_t count = 0;
    while (count < most && viewer_told(target, "service_reader") == 200) count++;
    return count;
}

static pageserve_kit_client *viewer_send(const char *target) {
    pageserve_kit_ask ask = viewer_ask(target, "service_reader");
    return pageserve_kit_send(&ask);
}

static void viewer_the_one_login_of_the_settings_looks_and_is_no_person(ctest_t *test) {
    CHECK(test, viewer_start());
    CHECK_EQ_U64(test, viewer_told("/", "service_reader"), 200);
    CHECK_EQ_U64(test, viewer_told("/app/bfd2632829b8/club.js", "service_reader"), 200);
    CHECK_EQ_U64(test, viewer_told("/app/in", "service_reader"), 200);
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "service_reader"), 200);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 1);
    CHECK_EQ_U64(test, pageserve_kit_asked.persons, 0);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.person.standing, PAGESERVE_VIEWER);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.person.number, 0);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.email.len, 0);
}

static void viewer_without_the_setting_it_is_nobody(ctest_t *test) {
    CHECK(test, viewer_start());
    pageserve_kit_driver.config.signin.site.viewer = NULL;
    CHECK_EQ_U64(test, viewer_told("/", "service_reader"), 403);
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "service_reader"), 403);
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "service_no_name"), 401);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 0);
}

static void viewer_every_other_login_of_a_program_is_refused(ctest_t *test) {
    static const struct { const char *name; uint32_t status; } rows[] = {
        {"service_other", 403}, {"service_name_128", 403}, {"service_name_129", 401}, {"service_no_name", 401}, {"service_empty_name", 401},
        {"email_missing", 401}, {"email_empty", 401}, {"email_and_client", 403}, {"page01", 401}, {"caller01", 200}};
    CHECK(test, viewer_start());
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK_EQ_U64(test, viewer_told("/", rows[index].name), rows[index].status);
        CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, rows[index].name), rows[index].status);
    }
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 1);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.person.standing, PAGESERVE_KNOWN);
}

static void viewer_the_login_opens_only_its_own_page(ctest_t *test) {
    CHECK(test, viewer_start());
    pageserve_kit_driver.config.signin.site.token.audience = hostsim_setting("page_audience");
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "service_reader"), 401);
}

static void viewer_nothing_but_a_look_passes(ctest_t *test) {
    static const char *const methods[] = {"POST", "PUT", "DELETE", "PATCH", "HEAD", "OPTIONS"};
    static const char *const targets[] = {"/", "/press", "/receipt", "/text", "/look?at=/&wide=412&line=38"};
    CHECK(test, viewer_start());
    for (size_t method = 0; method < sizeof methods / sizeof methods[0]; method++) {
        for (size_t target = 0; target < sizeof targets / sizeof targets[0]; target++) {
            pageserve_kit_ask ask = viewer_ask(targets[target], "service_reader");
            ask.method = methods[method];
            ask.origin = pageserve_kit_origin;
            CHECK_EQ_U64(test, pageserve_kit_told(&ask), 403);
        }
    }
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 0);
}

static void viewer_a_new_kind_of_address_is_closed_until_it_is_opened_by_name(ctest_t *test) {
    pageserve_slot *slot = &pageserve_kit_driver.slots[0];
    CHECK(test, viewer_start());
    slot->person.standing = PAGESERVE_VIEWER;
    for (uint32_t route = 0; route <= PAGESERVE_ROUTES; route++) {
        bool opened = route == PAGESERVE_ROUTE_SHELL || route == PAGESERVE_ROUTE_SIGNED_IN || route == PAGESERVE_ROUTE_FILE || route == PAGESERVE_ROUTE_LOOK;
        CHECK_EQ_U64(test, pageserve_viewer_status(&pageserve_kit_driver, slot, (pageserve_route)route, 0), opened ? 0 : 403);
        CHECK_EQ_U64(test, slot->signed_in, opened);
    }
    memset(slot, 0, sizeof *slot);
}

static void viewer_ten_looks_and_sixty_files_a_minute(ctest_t *test) {
    CHECK(test, viewer_start());
    CHECK_EQ_U64(test, viewer_filled(VIEWER_LOOK, 40), 10);
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "service_reader"), 429);
    CHECK_EQ_U64(test, viewer_filled("/", 90), 60);
    CHECK_EQ_U64(test, viewer_told("/", "service_reader"), 429);
    pageserve_kit_wait(59999);
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "service_reader"), 429);
    CHECK_EQ_U64(test, viewer_told("/", "service_reader"), 429);
    pageserve_kit_wait(1);
    CHECK_EQ_U64(test, viewer_filled(VIEWER_LOOK, 40), 10);
    CHECK_EQ_U64(test, viewer_filled("/", 90), 60);
}

static void viewer_a_spent_budget_takes_nothing_from_a_person(ctest_t *test) {
    CHECK(test, viewer_start());
    CHECK_EQ_U64(test, viewer_filled(VIEWER_LOOK, 40), 10);
    for (uint32_t index = 0; index < PAGESERVE_PERSONS; index++) CHECK(test, !pageserve_kit_driver.counters.persons[index].used);
    for (uint32_t index = 0; index < PAGESERVE_LOOKS; index++) CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "caller01"), 200);
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "caller01"), 429);
}

static void viewer_looks_one_at_a_time_and_a_person_beside_it(ctest_t *test) {
    pageserve_kit_client *first;
    pageserve_kit_client *second;
    pageserve_kit_client *person;
    pageserve_kit_ask ask;
    CHECK(test, viewer_start());
    pageserve_kit_asked.steps_needed = 3;
    first = viewer_send(VIEWER_LOOK);
    second = viewer_send(VIEWER_LOOK);
    ask = viewer_ask(VIEWER_LOOK, "caller01");
    person = pageserve_kit_send(&ask);
    pageserve_kit_turns(10);
    CHECK_EQ_U64(test, pageserve_kit_status(first), 200);
    CHECK_EQ_U64(test, pageserve_kit_status(second), 429);
    CHECK(test, second->closed);
    CHECK_EQ_U64(test, pageserve_kit_status(person), 200);
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "service_reader"), 200);
}

static void viewer_holds_at_most_half_of_the_connections(ctest_t *test) {
    pageserve_kit_client *clients[6];
    CHECK(test, viewer_start());
    for (uint32_t index = 0; index < 6; index++) {
        clients[index] = viewer_send("/");
        clients[index]->window = 1;
    }
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_open_slots(), 4);
    CHECK(test, clients[4]->closed && clients[5]->closed && !clients[3]->closed);
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "caller01"), 200);
}

static void viewer_every_look_is_a_line_with_its_hour_and_number(ctest_t *test) {
    CHECK(test, viewer_start());
    CHECK_EQ_U64(test, viewer_told("/", "service_reader"), 200);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "");
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "service_reader"), 200);
    CHECK_EQ_STR(test, pageserve_kit_lines(), VIEWER_SAID);
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "service_reader"), 200);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "I viewer 10:00: look 1\nI viewer 10:00: look 2\n");
    pageserve_kit_wait(VIEWER_NOW_HOUR_MS);
    pageserve_kit_lines_reset();
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "service_reader"), 200);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "I viewer 11:00: look 1\n");
}

static void viewer_is_in_no_count_of_people(ctest_t *test) {
    CHECK(test, viewer_start());
    CHECK_EQ_U64(test, viewer_told("/look?at=/&wide=412&line=38&trouble=1,3", "service_reader"), 200);
    pageserve_kit_asked.ends = PAGESERVE_FAILED;
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "service_reader"), 503);
    CHECK_EQ_U64(test, viewer_filled(VIEWER_LOOK, 1), 0);
    CHECK_EQ_U64(test, pageserve_kit_driver.night.people_count + pageserve_kit_driver.night.phone + pageserve_kit_driver.night.wide, 0);
    CHECK_EQ_U64(test, pageserve_kit_driver.hour.page_count + pageserve_kit_driver.hour.others + pageserve_kit_driver.hour.limited, 0);
    CHECK_EQ_U64(test, pageserve_kit_driver.hour.troubles[0] + pageserve_kit_driver.hour.troubles[2], 0);
    CHECK_EQ_U64(test, pageserve_kit_driver.hour.failed, 2);
}

static void viewer_a_look_the_page_refuses_is_in_no_count_either(ctest_t *test) {
    CHECK(test, viewer_start());
    pageserve_kit_asked.refuses = true;
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "service_reader"), 400);
    CHECK_EQ_U64(test, pageserve_kit_driver.hour.others, 0);
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "caller01"), 400);
    CHECK_EQ_U64(test, pageserve_kit_driver.hour.others, 1);
}

static void viewer_the_name_in_the_settings_fits(ctest_t *test) {
    static pageserve driver;
    static char name[VIEWER_LONG];
    pageserve_config config;
    core_str_t named = {name, VIEWER_LONG - 1};
    memset(name, 'a', sizeof name);
    CHECK(test, pageserve_kit_start());
    config = pageserve_kit_driver.config;
    config.signin.site.viewer = &named;
    CHECK(test, pageserve_init(&driver, &config));
    named.len = VIEWER_LONG;
    CHECK(test, !pageserve_init(&driver, &config));
    named = (core_str_t){NULL, 1};
    CHECK(test, !pageserve_init(&driver, &config));
    named = (core_str_t){name, 0};
    CHECK(test, !pageserve_init(&driver, &config));
}

static pageserve_kit_client *viewer_person(const char *target) {
    pageserve_kit_ask ask = viewer_ask(target, "caller01");
    return pageserve_kit_send(&ask);
}

static bool viewer_slow(uint32_t places) {
    if (!viewer_start()) return false;
    pageserve_kit_open_places(places);
    pageserve_kit_asked.slow_steps = UINT32_MAX;
    pageserve_kit_asked.steps_needed = 3;
    return true;
}

static void viewer_a_look_of_it_that_waits_holds_nobody_up(ctest_t *test) {
    CHECK(test, viewer_slow(2));
    pageserve_kit_client *slow = viewer_send(VIEWER_SLOW);
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.person.standing, PAGESERVE_VIEWER);
    for (uint32_t index = 0; index < 5; index++) CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "caller01"), 200);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.person.standing, PAGESERVE_KNOWN);
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "service_reader"), 429);
    CHECK_EQ_U64(test, pageserve_kit_status(slow), 0);
    pageserve_kit_asked.slow_steps = 0;
    pageserve_kit_wait(PAGESERVE_AGAIN_MS);
    pageserve_kit_turns(5);
    CHECK_EQ_U64(test, pageserve_kit_status(slow), 200);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 6);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 0);
}

static void viewer_the_last_place_is_for_people(ctest_t *test) {
    CHECK(test, viewer_slow(2));
    pageserve_kit_client *slow = viewer_person(VIEWER_SLOW);
    pageserve_kit_turns(2);
    pageserve_kit_client *look = viewer_send(VIEWER_LOOK);
    pageserve_kit_turns(4);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 1);
    CHECK_EQ_U64(test, pageserve_kit_idle(), PAGESERVE_POLL_MS);
    CHECK_EQ_U64(test, viewer_told(VIEWER_LOOK, "caller01"), 200);
    CHECK_EQ_U64(test, pageserve_kit_status(look), 0);
    pageserve_kit_asked.slow_steps = 0;
    pageserve_kit_wait(PAGESERVE_AGAIN_MS);
    pageserve_kit_turns(12);
    CHECK_EQ_U64(test, pageserve_kit_status(slow), 200);
    CHECK_EQ_U64(test, pageserve_kit_status(look), 200);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.person.standing, PAGESERVE_VIEWER);
}

static void viewer_a_look_of_it_that_is_late_or_left_is_dropped_in_its_own_place(ctest_t *test) {
    CHECK(test, viewer_slow(3));
    pageserve_kit_client *person = viewer_person(VIEWER_SLOW);
    pageserve_kit_turns(2);
    pageserve_kit_client *left = viewer_send(VIEWER_SLOW);
    pageserve_kit_turns(2);
    left->gone = true;
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 1);
    CHECK_EQ_U64(test, pageserve_kit_asked.dropped, 1);
    pageserve_kit_wait(1000);
    pageserve_kit_client *late = viewer_send(VIEWER_SLOW);
    pageserve_kit_turns(2);
    pageserve_kit_wait(4000);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_status(person), 503);
    pageserve_kit_wait(1000);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_status(late), 503);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 3);
    CHECK_EQ_U64(test, pageserve_kit_asked.dropped, 1);
}

static void viewer_never_fetches_ahead(ctest_t *test) {
    CHECK(test, viewer_start());
    CHECK_EQ_U64(test, viewer_told("/look?at=/&wide=412&line=38&ahead=1", "service_reader"), 429);
    CHECK_EQ_U64(test, viewer_told("/look?ahead=1&at=/&wide=412&line=38", "service_reader"), 429);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 0);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "");
    CHECK_EQ_U64(test, viewer_filled(VIEWER_LOOK, 40), 10);
}

CTEST_SUITE("pageserve_viewer",
            {"viewer_never_fetches_ahead", viewer_never_fetches_ahead},
            {"a_look_of_it_that_waits_holds_nobody_up", viewer_a_look_of_it_that_waits_holds_nobody_up},
            {"the_last_place_is_for_people", viewer_the_last_place_is_for_people},
            {"a_look_of_it_that_is_late_or_left_is_dropped_in_its_own_place", viewer_a_look_of_it_that_is_late_or_left_is_dropped_in_its_own_place},
            {"the_one_login_of_the_settings_looks_and_is_no_person", viewer_the_one_login_of_the_settings_looks_and_is_no_person},
            {"without_the_setting_it_is_nobody", viewer_without_the_setting_it_is_nobody},
            {"every_other_login_of_a_program_is_refused", viewer_every_other_login_of_a_program_is_refused},
            {"the_login_opens_only_its_own_page", viewer_the_login_opens_only_its_own_page},
            {"nothing_but_a_look_passes", viewer_nothing_but_a_look_passes},
            {"a_new_kind_of_address_is_closed_until_it_is_opened_by_name", viewer_a_new_kind_of_address_is_closed_until_it_is_opened_by_name},
            {"ten_looks_and_sixty_files_a_minute", viewer_ten_looks_and_sixty_files_a_minute},
            {"a_spent_budget_takes_nothing_from_a_person", viewer_a_spent_budget_takes_nothing_from_a_person},
            {"looks_one_at_a_time_and_a_person_beside_it", viewer_looks_one_at_a_time_and_a_person_beside_it},
            {"holds_at_most_half_of_the_connections", viewer_holds_at_most_half_of_the_connections},
            {"every_look_is_a_line_with_its_hour_and_number", viewer_every_look_is_a_line_with_its_hour_and_number},
            {"is_in_no_count_of_people", viewer_is_in_no_count_of_people},
            {"a_look_the_page_refuses_is_in_no_count_either", viewer_a_look_the_page_refuses_is_in_no_count_either},
            {"the_name_in_the_settings_fits", viewer_the_name_in_the_settings_fits})

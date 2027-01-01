#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/look_kit.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { NEXT_LAST = 20833, NEXT_MONTH_AGO = 20804, NEXT_OWNER = 1, NEXT_STAFF = 2 };

static const int64_t NEXT_MORNING = 1800090000;
static const char NEXT_VIEWED[] = "PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n";
static const char NEXT_TWO[] = ",\"next\":[\"/night/2027-01-16\",\"/night/2027-01-15\"]";
static const char NEXT_FOUR[] =
    ",\"next\":[\"/night/2027-01-16\",\"/night/2027-01-15\",\"/night/2027-01-15/money\",\"/night/2027-01-15/sold\"]";
static const char NEXT_THREE[] = ",\"next\":[\"/night/2027-01-16\",\"/night/2027-01-15\",\"/night/2027-01-15/money\"]";
static const char NEXT_MONEY[] = ",\"next\":[\"/night/2027-01-15/money\",\"/night/2027-01-15/sold\"]";

static const char NEXT_OLD_MONEY[] = ",\"next\":[\"/night/2026-12-17/money\",\"/night/2026-12-17/sold\"]";

static bool next_sold_on(int32_t night) {
    mix_sales_book *book = (mix_sales_book *)(uintptr_t)clubd_page_state(&clubd_kit_sim.memory.pages.ports, "mix.book", sizeof(mix_sales_book));
    if (book == NULL) return false;
    book->nights[night % MIX_SALES_NIGHTS] = (mix_sales_night){.night = night, .receipts = 1};
    return true;
}

static bool next_sold(void) {
    return next_sold_on(NEXT_LAST);
}

static bool next_costs(void) {
    static char sure[512];
    static const char line[] = "\"action\":\"add_cost_line\",\"name\":\"Cloakroom\",\"how\":\"per_night\",\"result\":\"cost\"";
    unsigned number = 0;
    if (!keys_kit_call("caller01", "money", line)) return false;
    const char *seen = strstr(keys_kit_reply, "seen ");
    if (seen == NULL || sscanf(seen, "seen %u", &number) != 1) return false;
    const int written = snprintf(sure, sizeof sure, "%s,\"confirm\":true,\"seen\":%u", line, number);
    return written > 0 && (size_t)written < sizeof sure && keys_kit_call("caller01", "money", sure);
}

static bool next_start(const char *more) {
    if (!page_kit_start(more) || !page_kit_club()) return false;
    hostsim_wall_set(&clubd_kit_sim, NEXT_MORNING);
    return true;
}

static bool next_looks(const char *target, const char *token) {
    clubd_kit_sim.client_count = 0;
    return page_kit_get(target, token) == 200 && !page_kit_says("There is no such page for you.");
}

static bool next_names(const char *target, const char *token, const char *wanted) {
    return next_looks(target, token) && page_kit_says(wanted);
}

static bool next_names_none(const char *target, const char *token) {
    return next_looks(target, token) && !page_kit_says("\"next\":");
}

static void t_an_owner_hears_the_coming_night_then_the_last_one_with_its_money(ctest_t *test) {
    CHECK(test, next_start("PAGE_BLOCKS=on\n") && next_costs() && next_sold());
    CHECK(test, next_names("/look?at=/&wide=412&line=38", "page01", NEXT_FOUR));
    CHECK(test, next_names("/look?at=/nights&wide=412&line=38", "page01", NEXT_FOUR));
    CHECK(test, next_names("/look?at=/night/2027-01-15&wide=412&line=38", "page01", NEXT_MONEY));
}

static void t_only_money_that_the_night_leads_to_is_named(ctest_t *test) {
    CHECK(test, next_start("PAGE_BLOCKS=on\n"));
    CHECK(test, next_names("/look?at=/nights&wide=412&line=38", "page01", NEXT_TWO));
    CHECK(test, next_names_none("/look?at=/night/2027-01-15&wide=412&line=38", "page01"));
    CHECK(test, next_sold());
    CHECK(test, next_names("/look?at=/nights&wide=412&line=38", "page01", NEXT_THREE));
    CHECK(test, next_costs());
    CHECK(test, next_names("/look?at=/night/2027-01-14&wide=412&line=38", "page01", ",\"next\":[\"/night/2027-01-14/money\"]"));
    CHECK(test, next_names("/look?at=/night/2027-01-15&wide=412&line=38", "page01", NEXT_MONEY));
}

static void t_a_night_of_last_month_names_its_own_money_and_what_it_sold(ctest_t *test) {
    CHECK(test, next_start("PAGE_BLOCKS=on\n"));
    CHECK(test, next_names_none("/look?at=/night/2026-12-17&wide=412&line=38", "page01"));
    CHECK(test, next_sold_on(NEXT_MONTH_AGO));
    CHECK(test, next_names("/look?at=/night/2026-12-17&wide=412&line=38", "page01", ",\"next\":[\"/night/2026-12-17/money\"]"));
    CHECK(test, next_costs());
    CHECK(test, next_names("/look?at=/night/2026-12-17&wide=412&line=38", "page01", NEXT_OLD_MONEY));
}

static void t_the_night_of_today_names_its_own_money(ctest_t *test) {
    CHECK(test, next_start("PAGE_BLOCKS=on\n") && next_costs());
    CHECK(test, next_names("/look?at=/night/2027-01-16&wide=412&line=38", "page01", ",\"next\":[\"/night/2027-01-16/money\"]"));
}

static void t_staff_hears_no_page_that_it_may_not_open(ctest_t *test) {
    CHECK(test, next_start("PAGE_BLOCKS=on\n") && next_costs() && next_sold());
    CHECK(test, next_names("/look?at=/&wide=412&line=38", "page02", NEXT_TWO));
    CHECK(test, next_names("/look?at=/nights&wide=412&line=38", "page02", NEXT_TWO));
    CHECK(test, next_names_none("/look?at=/night/2027-01-15&wide=412&line=38", "page02"));
}

static bool next_heard(uint32_t seat, const char *wanted) {
    return look_kit_finish(seat) && strstr(clubd_look_kit_lines(seat), wanted) != NULL;
}

static bool next_apart(uint32_t owner_steps) {
    if (!clubd_look_kit_begin(0, "/night/2027-01-15", NEXT_OWNER)) return false;
    for (uint32_t step = 0; step < owner_steps; step++) (void)look_kit_step(0);
    if (!clubd_look_kit_begin(1, "/nights", NEXT_STAFF)) return false;
    for (uint32_t step = 0; step < owner_steps; step++) {
        (void)look_kit_step(1);
        (void)look_kit_step(0);
    }
    return next_heard(0, NEXT_MONEY) && next_heard(1, NEXT_TWO) && strstr(clubd_look_kit_lines(1), "/money") == NULL;
}

static void t_two_looks_at_once_keep_their_own_names(ctest_t *test) {
    CHECK(test, next_start("PAGE_BLOCKS=on\n") && next_costs() && next_sold());
    CHECK(test, next_apart(0));
    const uint32_t most = look_kit_steps(0) + look_kit_steps(1);
    CHECK(test, most > 2);
    for (uint32_t steps = 1; steps <= most; steps++) CHECK(test, next_apart(steps));
}

static void t_a_list_read_further_names_none(ctest_t *test) {
    CHECK(test, next_start("PAGE_BLOCKS=on\n") && next_costs() && next_sold());
    CHECK(test, next_names_none("/look?at=/nights?after=b7.e1000000-0000-0000-0000-000000000003&wide=412&line=38", "page01"));
}

static void t_a_page_that_is_off_is_not_named(ctest_t *test) {
    CHECK(test, next_start("PAGE_BLOCKS=on\nPAGE_OFF=/night/{night}/money\n") && next_costs() && next_sold());
    CHECK(test, next_names("/look?at=/nights&wide=412&line=38", "page01", NEXT_TWO));
    CHECK(test, next_names_none("/look?at=/night/2027-01-15&wide=412&line=38", "page01"));
}

static void t_the_viewer_hears_no_money(ctest_t *test) {
    CHECK(test, next_start(NEXT_VIEWED) && next_costs() && next_sold());
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    CHECK(test, next_names("/look?at=/nights&wide=412&line=38", "service_reader", NEXT_TWO));
    CHECK(test, next_names_none("/look?at=/night/2027-01-15&wide=412&line=38", "service_reader"));
}

static void t_other_pages_and_nights_to_come_name_none(ctest_t *test) {
    CHECK(test, next_start("PAGE_BLOCKS=on\n") && next_costs() && next_sold());
    CHECK(test, next_names_none("/look?at=/bar&wide=412&line=38", "page01"));
    CHECK(test, next_names_none("/look?at=/night/2027-01-17&wide=412&line=38", "page01"));
    CHECK(test, next_names_none("/look?at=/night/2027-01-15/money&wide=412&line=38", "page01"));
}

static void t_an_empty_calendar_names_none(ctest_t *test) {
    CHECK(test, next_start("PAGE_BLOCKS=on\n"));
    venue_calendar_calendar *held = (venue_calendar_calendar *)(uintptr_t)clubd_page_state(
        &clubd_kit_sim.memory.pages.ports, "venue.calendar", sizeof(venue_calendar_calendar));
    CHECK(test, held != NULL);
    held->n_events = 0;
    memset(held->events, 0, sizeof held->events);
    CHECK(test, next_names_none("/look?at=/nights&wide=412&line=38", "page01"));
}

CTEST_SUITE("page_next",
            {"an_owner_hears_the_coming_night_then_the_last_one_with_its_money", t_an_owner_hears_the_coming_night_then_the_last_one_with_its_money},
            {"only_money_that_the_night_leads_to_is_named", t_only_money_that_the_night_leads_to_is_named},
            {"a_night_of_last_month_names_its_own_money_and_what_it_sold", t_a_night_of_last_month_names_its_own_money_and_what_it_sold},
            {"the_night_of_today_names_its_own_money", t_the_night_of_today_names_its_own_money},
            {"staff_hears_no_page_that_it_may_not_open", t_staff_hears_no_page_that_it_may_not_open},
            {"two_looks_at_once_keep_their_own_names", t_two_looks_at_once_keep_their_own_names},
            {"a_list_read_further_names_none", t_a_list_read_further_names_none},
            {"a_page_that_is_off_is_not_named", t_a_page_that_is_off_is_not_named},
            {"the_viewer_hears_no_money", t_the_viewer_hears_no_money},
            {"other_pages_and_nights_to_come_name_none", t_other_pages_and_nights_to_come_name_none},
            {"an_empty_calendar_names_none", t_an_empty_calendar_names_none})

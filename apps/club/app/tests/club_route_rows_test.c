#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "ctest/ctest.h"
#include "lib/rt/evdecl/evdecl.h"

enum { ROUTE_ROWS_KEPT_FREE = 32, ROUTE_ROWS_SAID_BYTES = 1024 };

static ev_route g_route_rows[EV_MAX_ROUTES + 1];

static uint32_t history_rows(const ev_route *routes, uint16_t count) {
    uint32_t rows = 0;
    for (uint16_t index = 0; index < count; index++) rows += routes[index].backfill ? 1u : 0u;
    return rows;
}

static uint32_t route_rows(const ev_application *application) {
    uint32_t rows = application->route_count;
    rows += history_rows(application->routes, application->route_count);
    return rows + application->retired_count;
}

static bool route_rows_leave_room(const ev_application *application, char *said, uint32_t capacity) {
    uint32_t rows = route_rows(application);
    said[0] = '\0';
    if (rows + ROUTE_ROWS_KEPT_FREE <= EV_MAX_ROUTES) return true;
    (void)snprintf(said, capacity,
                   "the club may use %u of %u route rows, and %u must stay free: past the last row the server does not start.\n"
                   "A route takes a row, its backfill flag one more for good, a retired route up to one.\n"
                   "What to do: raise EV_MAX_ROUTES (lib/rt/evdecl/evdecl.h) in a change of its own, before the change that adds routes;\n"
                   "the steps are in lib/rt/evlink/README.md, \"Raising the route limit\".\n"
                   "The build with the higher limit must be live before the first build that uses it:\n"
                   "an older build refuses an event file with more rows than its own limit, so there is no rollback to it.",
                   (unsigned)rows, (unsigned)EV_MAX_ROUTES, (unsigned)ROUTE_ROWS_KEPT_FREE);
    return false;
}

static ev_application club_with_rows(uint16_t rows) {
    ev_application application = club_application;
    uint16_t flagged = (uint16_t)(history_rows(club_application.routes, club_application.route_count) & UINT16_MAX);
    uint16_t routes = (uint16_t)(rows - flagged);
    for (uint16_t index = 0; index < routes; index++) {
        g_route_rows[index] = club_application.routes[index < CLUB_ROUTES ? index : 0];
        if (index >= CLUB_ROUTES) g_route_rows[index].backfill = false;
    }
    application.routes = g_route_rows;
    application.route_count = routes;
    return application;
}

static void t_the_club_keeps_32_route_rows_free(ctest_t *test) {
    static char said[ROUTE_ROWS_SAID_BYTES];
    bool room = route_rows_leave_room(&club_application, said, sizeof said);
    if (!room) (void)fprintf(stderr, "club_route_rows: %s\n", said);
    CHECK(test, room);
}

static void t_the_row_after_480_fails_and_says_what_to_do(ctest_t *test) {
    static char said[ROUTE_ROWS_SAID_BYTES];
    ev_application application = club_with_rows(480);
    CHECK_EQ_U64(test, EV_MAX_ROUTES, 512);
    CHECK_EQ_U64(test, route_rows(&application), 480);
    CHECK(test, route_rows_leave_room(&application, said, sizeof said));
    CHECK_EQ_STR(test, said, "");
    application = club_with_rows(481);
    CHECK(test, !route_rows_leave_room(&application, said, sizeof said));
    CHECK(test, strstr(said, "may use 481 of 512 route rows, and 32 must stay free") != NULL);
    CHECK(test, strstr(said, "raise EV_MAX_ROUTES (lib/rt/evdecl/evdecl.h) in a change of its own") != NULL);
    CHECK(test, strstr(said, "must be live before the first build that uses it") != NULL);
    CHECK(test, strstr(said, "there is no rollback to it.") != NULL);
}

static void t_a_flag_takes_a_second_row_and_a_retired_route_one(ctest_t *test) {
    ev_application application = club_with_rows(400);
    uint16_t last = (uint16_t)(application.route_count - 1u);
    g_route_rows[last].backfill = true;
    CHECK_EQ_U64(test, route_rows(&application), 401);
    application.retired = g_route_rows;
    application.retired_count = 3;
    CHECK_EQ_U64(test, route_rows(&application), 404);
}

CTEST_SUITE("club_route_rows", {"the_club_keeps_32_route_rows_free", t_the_club_keeps_32_route_rows_free},
            {"the_row_after_480_fails_and_says_what_to_do", t_the_row_after_480_fails_and_says_what_to_do},
            {"a_flag_takes_a_second_row_and_a_retired_route_one", t_a_flag_takes_a_second_row_and_a_retired_route_one})

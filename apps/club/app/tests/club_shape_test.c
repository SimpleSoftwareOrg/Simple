#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_shape.h"
#include "apps/club/app/tests/club_shape_lock.h"
#include "ctest/ctest.h"

enum { MORE_ROUTES = CLUB_ROUTES + 1, LAST_ROUTE = CLUB_ROUTES - 1, NEW_SYSTEM = CLUB_SYSTEMS, CLUB_SHAPE_SAY_BYTES = 512 };

static const char REMOVED_FIRST[] = "route removed: front call.request_1 -> venue; declare it retired or keep it";

static char g_text[CLUB_SHAPE_BYTES];
static char g_other[CLUB_SHAPE_BYTES];
static ev_route g_routes[MORE_ROUTES];
static const ev_system *g_systems[CLUB_SYSTEMS];
static ev_system g_renamed;
static ev_application g_variant;
static club_shape_report g_report;
static char g_said[CLUB_SHAPE_SAY_BYTES];

static ev_application *variant(void) {
    memcpy(g_routes, club_application.routes, sizeof(ev_route) * CLUB_ROUTES);
    for (uint16_t index = 0; index < CLUB_SYSTEMS; index++) g_systems[index] = club_application.systems[index];
    g_variant = club_application;
    g_variant.routes = g_routes;
    g_variant.systems = g_systems;
    return &g_variant;
}

static club_shape_finding against_lock(const ev_application *application) {
    core_str_t lock = club_shape_lock();
    return club_shape_judge(application, lock.ptr, lock.len, &g_report);
}

static ev_application *with_route(uint16_t from, uint16_t from_kind, uint16_t into, uint16_t into_kind) {
    ev_application *application = variant();
    g_routes[CLUB_ROUTES] = g_routes[0];
    g_routes[CLUB_ROUTES].from = from;
    g_routes[CLUB_ROUTES].from_kind = from_kind;
    g_routes[CLUB_ROUTES].into = into;
    g_routes[CLUB_ROUTES].into_kind = into_kind;
    application->route_count = MORE_ROUTES;
    return application;
}

static void t_the_lock_is_current(ctest_t *test) {
    club_shape_finding finding = against_lock(&club_application);
    size_t bytes = club_shape_say(&g_report, g_said, sizeof g_said);
    if (finding != CLUB_SHAPE_SAME) fprintf(stderr, "club_shape: %.*s\n", (int)bytes, g_said);
    CHECK_EQ_U64(test, finding, CLUB_SHAPE_SAME);
    CHECK_EQ_U64(test, g_report.line, 0);
}

static void t_the_shape_is_written_the_same_twice(ctest_t *test) {
    size_t bytes = club_shape_write(&club_application, g_text, sizeof g_text);
    CHECK(test, bytes > 0);
    CHECK_EQ_U64(test, club_shape_write(&club_application, g_other, sizeof g_other), bytes);
    CHECK_EQ_I64(test, memcmp(g_text, g_other, bytes), 0);
    CHECK_EQ_U64(test, bytes, club_shape_lock().len);
    CHECK_EQ_U64(test, club_shape_write(&club_application, g_text, 16), 0);
}

static void t_the_parts_joined_are_the_whole(ctest_t *test) {
    size_t whole = club_shape_write(&club_application, g_text, sizeof g_text);
    size_t used = 0;
    for (uint16_t part = 0; part <= CLUB_SYSTEMS; part++) {
        size_t bytes = club_shape_write_part(&club_application, part, g_other + used, sizeof g_other - used);
        CHECK(test, bytes > 0);
        used += bytes;
    }
    CHECK_EQ_U64(test, used, whole);
    CHECK_EQ_I64(test, memcmp(g_text, g_other, whole), 0);
    CHECK_EQ_U64(test, club_shape_write_part(&club_application, CLUB_SYSTEMS + 1u, g_other, sizeof g_other), 0);
}

static void t_a_route_stands_with_the_system_it_comes_from(ctest_t *test) {
    static const char money[] = "\nroute money ";
    size_t bytes = club_shape_write_part(&club_application, CLUB_MONEY + 1u, g_text, sizeof g_text - 1u);
    g_text[bytes] = 0;
    CHECK(test, strstr(g_text, money) != NULL);
    CHECK(test, strstr(g_text, "\nroute venue ") == NULL);
    bytes = club_shape_write_part(&club_application, CLUB_VENUE + 1u, g_text, sizeof g_text - 1u);
    g_text[bytes] = 0;
    CHECK(test, strstr(g_text, money) == NULL);
}

static void t_a_known_kind_newly_routed_into_a_known_system_is_unsafe(ctest_t *test) {
    const ev_route *first = &club_application.routes[0];
    ev_application *application = with_route(first->from, first->from_kind, CLUB_MONEY, first->into_kind);
    CHECK_EQ_U64(test, against_lock(application), CLUB_SHAPE_UNSAFE);
    CHECK(test, g_report.line > 0);
}

static void t_a_backfill_flag_is_its_own_line_and_only_stale(ctest_t *test) {
    ev_application *application = variant();
    size_t bytes;
    g_routes[0].backfill = !g_routes[0].backfill;
    CHECK_EQ_U64(test, against_lock(application), CLUB_SHAPE_STALE);
    g_routes[0].backfill = true;
    bytes = club_shape_write(application, g_text, sizeof g_text);
    CHECK(test, bytes > 0 && bytes < sizeof g_text);
    g_text[bytes] = 0;
    CHECK(test, strstr(g_text, "\nbackfill front front.mcp 9 call.request_1 venue venue.foreign 0 call.request_1\n") != NULL);
}

static void t_a_route_from_a_new_kind_is_only_stale(ctest_t *test) {
    const ev_route *first = &club_application.routes[0];
    uint16_t past = (uint16_t)(first->from_kind + EV_SCOPE_KINDS - 1u - first->from_kind % EV_SCOPE_KINDS);
    CHECK_EQ_U64(test, against_lock(with_route(first->from, past, CLUB_MONEY, first->into_kind)), CLUB_SHAPE_STALE);
}

static void t_a_route_into_a_new_system_is_only_stale(ctest_t *test) {
    const ev_route *first = &club_application.routes[0];
    ev_application *application = with_route(first->from, first->from_kind, NEW_SYSTEM, first->into_kind);
    CHECK_EQ_U64(test, against_lock(application), CLUB_SHAPE_STALE);
}

static void t_a_renamed_system_is_refused(ctest_t *test) {
    ev_application *application = variant();
    g_renamed = *club_application.systems[CLUB_MONEY];
    g_renamed.name = "cash";
    g_systems[CLUB_MONEY] = &g_renamed;
    CHECK_EQ_U64(test, against_lock(application), CLUB_SHAPE_SYSTEMS);
}

static void t_reordered_systems_are_refused(ctest_t *test) {
    ev_application *application = variant();
    g_systems[CLUB_VENUE] = club_application.systems[CLUB_MONEY];
    g_systems[CLUB_MONEY] = club_application.systems[CLUB_VENUE];
    CHECK_EQ_U64(test, against_lock(application), CLUB_SHAPE_SYSTEMS);
}

static void t_a_removed_system_is_refused(ctest_t *test) {
    ev_application *application = variant();
    application->system_count = CLUB_SYSTEMS - 1;
    CHECK_EQ_U64(test, against_lock(application), CLUB_SHAPE_SYSTEMS);
}

static bool says(const char *expected) {
    size_t bytes = club_shape_say(&g_report, g_said, sizeof g_said);
    if (bytes == 0) return false;
    if (bytes != strlen(expected) || memcmp(g_said, expected, bytes) != 0) {
        fprintf(stderr, "said: %.*s\n", (int)bytes, g_said);
        return false;
    }
    return true;
}

static void t_an_undeclared_route_removal_is_refused(ctest_t *test) {
    ev_application *application = variant();
    application->route_count = LAST_ROUTE;
    CHECK_EQ_U64(test, against_lock(application), CLUB_SHAPE_REMOVED);
}

static void t_a_removed_known_route_says_which_and_passes_only_when_retired(ctest_t *test) {
    ev_application *application = variant();
    memmove(&g_routes[0], &g_routes[1], sizeof(ev_route) * LAST_ROUTE);
    application->route_count = LAST_ROUTE;
    CHECK_EQ_U64(test, against_lock(application), CLUB_SHAPE_REMOVED);
    CHECK(test, says(REMOVED_FIRST));
    application->retired = &club_application.routes[0];
    application->retired_count = 1;
    CHECK_EQ_U64(test, against_lock(application), CLUB_SHAPE_STALE);
    application->retired = &club_application.routes[1];
    CHECK_EQ_U64(test, against_lock(application), CLUB_SHAPE_REMOVED);
}

static void t_a_declared_route_removal_is_only_stale(ctest_t *test) {
    ev_application *application = variant();
    application->route_count = LAST_ROUTE;
    application->retired = &club_application.routes[LAST_ROUTE];
    application->retired_count = 1;
    CHECK_EQ_U64(test, against_lock(application), CLUB_SHAPE_STALE);
}

static void t_a_retired_route_never_leaves_the_list(ctest_t *test) {
    ev_application *application = variant();
    size_t bytes;
    application->route_count = LAST_ROUTE;
    application->retired = &club_application.routes[LAST_ROUTE];
    application->retired_count = 1;
    bytes = club_shape_write(application, g_other, sizeof g_other);
    CHECK(test, bytes > 0);
    CHECK_EQ_U64(test, club_shape_judge(application, g_other, bytes, &g_report), CLUB_SHAPE_SAME);
    application->retired_count = 0;
    CHECK_EQ_U64(test, club_shape_judge(application, g_other, bytes, &g_report), CLUB_SHAPE_RETIRED);
}

static void t_a_lock_that_is_not_a_shape_is_refused(ctest_t *test) {
    static const char bad[] = "lock 1 club\n";
    CHECK_EQ_U64(test, club_shape_judge(&club_application, bad, sizeof bad - 1u, &g_report), CLUB_SHAPE_LOCK);
    CHECK_EQ_U64(test, club_shape_judge(&club_application, "shape club", 10, &g_report), CLUB_SHAPE_LOCK);
    CHECK_EQ_U64(test, club_shape_judge(&club_application, NULL, 0, &g_report), CLUB_SHAPE_LOCK);
}

CTEST_SUITE("club_shape", {"the_lock_is_current", t_the_lock_is_current},
            {"the_shape_is_written_the_same_twice", t_the_shape_is_written_the_same_twice},
            {"the_parts_joined_are_the_whole", t_the_parts_joined_are_the_whole},
            {"a_route_stands_with_the_system_it_comes_from", t_a_route_stands_with_the_system_it_comes_from},
            {"a_known_kind_newly_routed_into_a_known_system_is_unsafe",
             t_a_known_kind_newly_routed_into_a_known_system_is_unsafe},
            {"a_backfill_flag_is_its_own_line_and_only_stale", t_a_backfill_flag_is_its_own_line_and_only_stale},
            {"a_route_from_a_new_kind_is_only_stale", t_a_route_from_a_new_kind_is_only_stale},
            {"a_route_into_a_new_system_is_only_stale", t_a_route_into_a_new_system_is_only_stale},
            {"a_renamed_system_is_refused", t_a_renamed_system_is_refused},
            {"reordered_systems_are_refused", t_reordered_systems_are_refused},
            {"a_removed_system_is_refused", t_a_removed_system_is_refused},
            {"an_undeclared_route_removal_is_refused", t_an_undeclared_route_removal_is_refused},
            {"a_removed_known_route_says_which_and_passes_only_when_retired",
             t_a_removed_known_route_says_which_and_passes_only_when_retired},
            {"a_declared_route_removal_is_only_stale", t_a_declared_route_removal_is_only_stale},
            {"a_retired_route_never_leaves_the_list", t_a_retired_route_never_leaves_the_list},
            {"a_lock_that_is_not_a_shape_is_refused", t_a_lock_that_is_not_a_shape_is_refused})

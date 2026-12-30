#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/tests/landline_kit.h"

enum { STACK = 5, LANDS = 3, WAITING = 4, RED = 50 };

static landline g_line;
static landline g_before;

static landline_rc refuse(uint64_t digest) {
    return landline_apply(&g_line, &(landline_fact){.kind = LANDLINE_LANDING_REFUSED, .digest = digest});
}

static void remember(void) {
    memcpy(&g_before, &g_line, sizeof g_before);
}

static void as_before(ctest_t *test) {
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void begin(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    CHECK_EQ_U64(test, kit_hold(&g_line, 4, 1), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_main_red(&g_line, RED), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_kit_start(&g_line, 1, LANDS), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_kit_end(&g_line, 1, LANDLINE_DONE, 0), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_kit_start(&g_line, 2, WAITING), LANDLINE_APPLIED);
}

static void t_a_refused_landing_leaves_the_line_as_it_was(ctest_t *test) {
    uint64_t digest;
    begin(test);
    remember();
    digest = landline_digest(&g_line, LANDS);
    CHECK_EQ_U64(test, kit_landing(&g_line, digest), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, refuse(digest), LANDLINE_APPLIED);
    as_before(test);
    CHECK_EQ_U64(test, kit_depth(&g_line, 1), LANDS);
    CHECK_EQ_U64(test, kit_landing(&g_line, digest), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_landed(&g_line, digest), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_digest(&g_line, 0), digest);
    CHECK_EQ_U64(test, g_line.count, STACK - LANDS);
    CHECK_EQ_U64(test, kit_depth(&g_line, 2), WAITING - LANDS);
}

static void t_the_next_landing_may_be_another_one(ctest_t *test) {
    begin(test);
    (void)kit_landing(&g_line, landline_digest(&g_line, LANDS));
    CHECK_EQ_U64(test, refuse(landline_digest(&g_line, LANDS)), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_landing(&g_line, landline_digest(&g_line, 1)), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_landed(&g_line, landline_digest(&g_line, 1)), LANDLINE_APPLIED);
}

static void t_a_refused_landing_opens_the_order(ctest_t *test) {
    begin(test);
    (void)kit_landing(&g_line, landline_digest(&g_line, 1));
    CHECK_EQ_U64(test, landline_kit_join(&g_line, STACK + 1), LANDLINE_LANDING_OPEN);
    CHECK_EQ_U64(test, refuse(landline_digest(&g_line, 1)), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_kit_join(&g_line, STACK + 1), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_leave(&g_line, 1), LANDLINE_APPLIED);
}

static void t_only_the_open_landing_is_refused(ctest_t *test) {
    uint64_t digest;
    begin(test);
    digest = landline_digest(&g_line, LANDS);
    remember();
    CHECK_EQ_U64(test, refuse(digest), LANDLINE_NO_LANDING);
    CHECK_EQ_U64(test, refuse(0), LANDLINE_NO_LANDING);
    as_before(test);
    (void)kit_landing(&g_line, digest);
    remember();
    CHECK_EQ_U64(test, refuse(landline_digest(&g_line, LANDS - 1)), LANDLINE_OTHER_DIGEST);
    CHECK_EQ_U64(test, refuse(landline_digest(&g_line, 0)), LANDLINE_OTHER_DIGEST);
    as_before(test);
    CHECK_EQ_U64(test, refuse(digest), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, refuse(digest), LANDLINE_NO_LANDING);
    CHECK_EQ_U64(test, kit_landed(&g_line, digest), LANDLINE_NO_LANDING);
}

CTEST_SUITE("landline_refused_landing",
            {"a_refused_landing_leaves_the_line_as_it_was", t_a_refused_landing_leaves_the_line_as_it_was},
            {"the_next_landing_may_be_another_one", t_the_next_landing_may_be_another_one},
            {"a_refused_landing_opens_the_order", t_a_refused_landing_opens_the_order},
            {"only_the_open_landing_is_refused", t_only_the_open_landing_is_refused})

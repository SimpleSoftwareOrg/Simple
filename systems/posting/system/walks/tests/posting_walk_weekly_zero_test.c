#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

static void zero_is_refused(ctest_t *test, const char *start, const char *reason) {
    CHECK(test, !walk_play(test, start));
    if (strstr(approval_kit_reply(), reason) == NULL) (void)fprintf(stderr, "%s: %s\n", start, approval_kit_reply());
    CHECK(test, strstr(approval_kit_reply(), reason) != NULL);
}

static void t_weekly_zero_starts_say_why(ctest_t *test) {
    zero_is_refused(test, "ne", "Not changed: ");
    zero_is_refused(test, "na", "this post is approved already");
    zero_is_refused(test, "Qa", "this post is approved already");
}

CTEST_SUITE("posting_walk_weekly_zero", {"these_starts_are_refused_and_say_why", t_weekly_zero_starts_say_why})

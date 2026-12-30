#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { QUIET_COMPOSE = 22, QUIET_MONDAY = APPROVAL_KIT_START - 86400 };

static void t_a_week_without_a_change_ends_its_line(ctest_t *test) {
    static char args[256];
    approval_kit_open(test, 1u, 0u);
    (void)snprintf(args, sizeof args, "{\"key\":\"week\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,"
                   "\"text\":\"Winter Show on Friday\"}", (long long)QUIET_MONDAY);
    CHECK(test, approval_kit_tool(test, QUIET_COMPOSE, args));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("week: Simple follows the events from Thursday, 14 January 2027 to Wednesday, 20 January 2027 for this post, no others.\n"));
}

CTEST_SUITE("posting_quiet_week", {"a_week_without_a_change_ends_its_line", t_a_week_without_a_change_ends_its_line})

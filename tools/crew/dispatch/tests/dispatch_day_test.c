#include <string.h>

#include "ctest/ctest.h"
#include "tools/crew/dispatch/tests/dispatch_kit.h"

enum { DAYS = 2, WRITES = 21 };

static dispatch_day g_day;
static dispatch_count g_count;

static const char g_wanted[] =
    "day\tline\trule\tanswer\tdid\n"
    "2026-12-01\t58\t8\ttell\town\n"
    "2026-12-02\t58\t8\ttell\town\n"
    "\n"
    "rule\twhat\tanswer\tsame\tdifferent\tnot_decided\tcases\tready\n"
    "1\trun\tnext_step\t20\t0\t2\t20\tready\n"
    "2\trun\tnext_step\t12\t0\t0\t12\tnot ready\n"
    "3\tcheck\tnext_step\t10\t0\t2\t10\tnot ready\n"
    "4\trun\trepeat\t8\t0\t0\t8\tnot ready\n"
    "5\tcheck\trepeat\t4\t0\t0\t4\tnot ready\n"
    "6\tlanding\trepeat\t2\t0\t0\t2\tnot ready\n"
    "7\tlanding\twake\t6\t0\t2\t6\tnot ready\n"
    "8\tlanding\ttell\t6\t2\t0\t8\tnot ready\n"
    "9\tanswered\twake\t8\t0\t2\t8\tnot ready\n"
    "10\tlimit\twake\t2\t0\t0\t2\tnot ready\n"
    "11\tplace\twake\t4\t0\t0\t4\tnot ready\n"
    "12\tinterface\ttell\t4\t0\t2\t4\tnot ready\n"
    "\n"
    "days: 2\n"
    "whole days: 2\n"
    "events: 120\n"
    "answered by a rule: 90\n"
    "left to the lead: 30\n";

static bool play(const dispatch_out *out) {
    static const char *const dates[DAYS] = {"2026-12-01", "2026-12-02"};
    const dispatchrule_table *table = dispatchrule_first_table();
    memset(&g_count, 0, sizeof g_count);
    if (!dispatch_write_head(out)) return false;
    for (uint32_t index = 0; index < DAYS; index++) {
        dispatch_kit_require(dispatch_read(dispatch_kit_whole_day(dates[index]), &g_day) == 0);
        dispatch_kit_require(dispatch_add(&g_count, table, &g_day));
        if (!dispatch_write_differences(table, &g_day, out)) return false;
    }
    return dispatch_write_count(table, &g_count, out);
}

static void each_of_60_events_gets_its_rule(ctest_t *test) {
    CHECK_EQ_U64(test, dispatch_read(dispatch_kit_whole_day("2026-12-01"), &g_day), 0);
    CHECK_EQ_U64(test, g_day.count, DISPATCH_KIT_EVENTS);
    for (uint32_t index = 0; index < DISPATCH_KIT_EVENTS; index++) {
        dispatchrule_decision decision = dispatchrule_decide(dispatchrule_first_table(), &g_day.rows[index].event);
        CHECK_EQ_U64(test, decision.rule, dispatch_kit_rows()[index].rule);
    }
}

static void two_whole_days_as_text(ctest_t *test) {
    dispatch_out out = dispatch_kit_out(0);
    CHECK(test, play(&out));
    CHECK_EQ_STR(test, dispatch_kit_written(), g_wanted);
}

static void one_refused_write_is_a_failure(ctest_t *test) {
    for (uint32_t refused = 1; refused <= WRITES + 1; refused++) {
        dispatch_out out = dispatch_kit_out(refused);
        CHECK_EQ_U64(test, play(&out), refused > WRITES);
    }
}

CTEST_SUITE("dispatch_day",
            {"each_of_60_events_gets_its_rule", each_of_60_events_gets_its_rule},
            {"two_whole_days_as_text", two_whole_days_as_text},
            {"one_refused_write_is_a_failure", one_refused_write_is_a_failure})

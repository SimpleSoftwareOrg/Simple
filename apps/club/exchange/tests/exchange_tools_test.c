#include "apps/club/exchange/tests/states_kit.h"
#include "apps/club/exchange/tests/states_tools.h"
#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"

static uint32_t rows_told(states_application which) {
    const declare_state *rows = states_kept_of_front(which, "declare.rows");
    uint32_t told = 0;
    for (uint32_t place = 0; rows != NULL && place < DECLARE_PLACES; place++) told += rows->progress.rows[place].current;
    return told;
}

static void as_a_start(ctest_t *test, states_change change, states_application from, states_application into) {
    states_seen seen;
    CHECK_EQ_STR(test, states_both_ways_with(change, from, into), "");
    seen = states_compare(into);
    CHECK_EQ_STR(test, seen.differs == NULL ? "" : seen.differs, "");
    CHECK(test, seen.same_file && rows_told(into) > 0);
}

static void t_every_text_of_the_tools_changes(ctest_t *test) {
    as_a_start(test, states_other_texts, STATES_BEFORE, STATES_CLUB);
}

static void t_every_text_changes_back(ctest_t *test) {
    as_a_start(test, states_other_texts, STATES_CLUB, STATES_BEFORE);
}

static void t_a_retired_tool_comes_back_with_the_club(ctest_t *test) {
    as_a_start(test, states_one_retired, STATES_BEFORE, STATES_CLUB);
}

static void t_a_tool_is_retired_in_its_place(ctest_t *test) {
    as_a_start(test, states_one_retired, STATES_CLUB, STATES_BEFORE);
}

CTEST_SUITE("exchange_tools", {"every_text_of_the_tools_changes", t_every_text_of_the_tools_changes},
            {"every_text_changes_back", t_every_text_changes_back},
            {"a_retired_tool_comes_back_with_the_club", t_a_retired_tool_comes_back_with_the_club},
            {"a_tool_is_retired_in_its_place", t_a_tool_is_retired_in_its_place})

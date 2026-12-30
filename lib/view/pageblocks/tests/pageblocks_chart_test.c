#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

static blocks_kit *chart_kit(bool drawn) {
    blocks_kit *kit = blocks_kit_begin();
    kit->reads[BLOCKS_LOANS].days_lent = 2;
    kit->ask.charts = drawn;
    blocks_kit_block(kit, PART_CHART);
    return kit;
}

static bool chart_of_fees(void) {
    return blocks_kit_says("Fees") || blocks_kit_says("fee_count") || blocks_kit_says("b1__fees") || blocks_kit_says("777");
}

static void t_a_closed_column_leaves_the_chart_without_a_trace(ctest_t *test) {
    blocks_kit *kit = chart_kit(true);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_sound());
    CHECK(test, blocks_kit_says("\"lent\":[5,6]"));
    CHECK(test, blocks_kit_says("\"children\":[\"b1__lent\"]"));
    CHECK(test, blocks_kit_says("Loans a day. Fri 26 Dec: 5; Sat 27 Dec: 6."));
    CHECK(test, !blocks_kit_says(": not known"));
    CHECK(test, !chart_of_fees());
    CHECK(test, blocks_kit_says("You do not have access to the money"));
}

static void t_an_open_column_stands_in_the_chart(ctest_t *test) {
    blocks_kit *kit = chart_kit(true);
    blocks_kit_give(kit, BLOCKS_MONEY);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_sound() && blocks_kit_says("\"children\":[\"b1__lent\",\"b1__fees\"]") && blocks_kit_says("\"fees\":[777,777]"));
    CHECK(test, blocks_kit_says("Fri 26 Dec: Loans 5, Fees 777; Sat 27 Dec: Loans 6, Fees 777."));
}

static void t_a_chart_that_is_told_keeps_the_same_rights(ctest_t *test) {
    blocks_kit *kit = chart_kit(false);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_sound() && !blocks_kit_says("BarChart") && !blocks_kit_says("jui.chart"));
    CHECK(test, blocks_kit_says("{\"text\":\"Fri 26 Dec: 5; Sat 27 Dec: 6\"}") && !chart_of_fees());
    blocks_kit_give(kit, BLOCKS_MONEY);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("BarChart") && blocks_kit_says("{\"text\":\"Fri 26 Dec: Loans 5, Fees 777; Sat 27 Dec: Loans 6, Fees 777\"}"));
}

CTEST_SUITE("pageblocks_chart", {"a_closed_column_leaves_the_chart_without_a_trace", t_a_closed_column_leaves_the_chart_without_a_trace},
            {"an_open_column_stands_in_the_chart", t_an_open_column_stands_in_the_chart},
            {"a_chart_that_is_told_keeps_the_same_rights", t_a_chart_that_is_told_keeps_the_same_rights})

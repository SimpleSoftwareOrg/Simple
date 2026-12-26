#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/tickets/tests/laketickets_kit.h"

static void check_both_ways(ctest_t *test, const char *wanted) {
    CHECK_EQ_STR(test, laketickets_kit_said(false), wanted);
    CHECK_EQ_STR(test, laketickets_kit_said(true), wanted);
}

static void t_a_ring_of_order_is_named(ctest_t *test) {
    laketickets_kit_begin();
    laketickets_kit_ticket(1, "OPEN", "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after #2\n");
    laketickets_kit_ticket(2, "OPEN", "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after #1\n");
    laketickets_kit_ticket(3, "OPEN", "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after #3\n");
    laketickets_kit_ticket(4, "OPEN", "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after #1\n");
    check_both_ways(test, "1 look[ring](1>2)2; 2 look[ring](2>1)2; 3 look[ring](3)1; 4 task");
}

static void t_the_shortest_ring_is_named(ctest_t *test) {
    laketickets_kit_begin();
    laketickets_kit_ticket(5, "OPEN", "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after #6, #7\n");
    laketickets_kit_ticket(6, "OPEN", "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after #7\n");
    laketickets_kit_ticket(7, "OPEN", "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after #5\n");
    check_both_ways(test, "5 look[ring](5>7)2; 6 look[ring](6>7>5)3; 7 look[ring](7>5)2");
}

static void t_a_long_ring_is_cut_and_counted(ctest_t *test) {
    char body[128];
    const laketickets_row *row;
    laketickets_kit_begin();
    for (uint32_t number = 1; number <= 17; number++) {
        (void)snprintf(body, sizeof body, "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after #%u\n", (unsigned)(number % 17 + 1));
        laketickets_kit_ticket(number, "OPEN", body);
    }
    (void)laketickets_kit_said(false);
    row = &laketickets_kit_book()->rows[0];
    CHECK_EQ_U64(test, row->ring_length, 17);
    for (uint32_t index = 0; index < LAKETICKETS_RING_MOST; index++) CHECK_EQ_U64(test, row->ring[index], index);
    CHECK_EQ_STR(test, laketickets_kit_said(false), laketickets_kit_said(true));
}

static void t_a_closed_parent_is_named(ctest_t *test) {
    laketickets_kit_begin();
    laketickets_kit_ticket(1, "OPEN", "## Goal\na\n## Done when\n- [ ] b\nPart of #2.\n");
    laketickets_kit_ticket(2, "CLOSED", laketickets_kit_work);
    laketickets_kit_ticket(3, "OPEN", "## Goal\na\n## Done when\n- [ ] b\nPart of #9.\n");
    laketickets_kit_ticket(4, "OPEN", "## Goal\na\n## Done when\n- [ ] b\nPart of other/place#1.\n");
    laketickets_kit_ticket(5, "OPEN", "## Goal\na\n## Done when\n- [ ] b\nPart of #6.\n");
    laketickets_kit_ticket(6, "OPEN", laketickets_kit_work);
    check_both_ways(test, "1 look[parent closed]; 3 look[parent missing]; 4 look[parent not given]; 5 part; 6 tree");
}

static void t_a_second_parent_is_named(ctest_t *test) {
    laketickets_kit_begin();
    laketickets_kit_ticket(1, "OPEN", "## Goal\na\n## Done when\n- [ ] b\nPart of #2.\nPart of #3.\n");
    laketickets_kit_ticket(2, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(3, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(4, "OPEN", "## Goal\na\n## Done when\n- [ ] b\nPart of #2. Part of #2.\n");
    laketickets_kit_ticket(5, "OPEN", "## Goal\na\n## Done when\n- [ ] b\nPart of #2.\n");
    check_both_ways(test, "1 look[two parents]; 2 tree; 3 task; 4 look[two parents]; 5 part");
    CHECK_EQ_U64(test, laketickets_kit_book()->rows[0].parent.number, 2);
}

static void t_a_ring_of_parents_is_named(ctest_t *test) {
    laketickets_kit_begin();
    laketickets_kit_ticket(1, "OPEN", "## Goal\na\n## Done when\n- [ ] b\nPart of #2.\n");
    laketickets_kit_ticket(2, "OPEN", "## Goal\na\n## Done when\n- [ ] b\nPart of #1.\n");
    laketickets_kit_ticket(3, "OPEN", "## Goal\na\n## Done when\n- [ ] b\nPart of #1.\n");
    check_both_ways(test, "1 look[parent ring]; 2 look[parent ring]; 3 part");
}

static void t_a_list_gives_a_parent(ctest_t *test) {
    laketickets_kit_begin();
    laketickets_kit_ticket(1, "OPEN", "## Goal\na\n## Parts\n- [ ] #3\n- [ ] #4\n- [ ] #5\n");
    laketickets_kit_ticket(2, "OPEN", "## Goal\na\n## Parts\n- [ ] #3\n- [x] #4\n");
    laketickets_kit_ticket(3, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(4, "OPEN", "## Goal\na\n## Done when\n- [ ] b\nPart of #2.\n");
    laketickets_kit_ticket(5, "OPEN", laketickets_kit_work);
    check_both_ways(test, "1 tree; 2 tree; 3 look[two parents]; 4 part; 5 part");
    CHECK_EQ_U64(test, laketickets_kit_book()->rows[3].parent.number, 2);
}

static void t_a_closed_order_is_done(ctest_t *test) {
    const laketickets_book *book;
    laketickets_kit_begin();
    laketickets_kit_ticket(1, "OPEN", "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after #2, #3, #2\n");
    laketickets_kit_ticket(2, "CLOSED", laketickets_kit_work);
    laketickets_kit_ticket(3, "OPEN", laketickets_kit_work);
    check_both_ways(test, "1 task; 3 task");
    book = laketickets_kit_book();
    CHECK_EQ_U64(test, book->rows[0].tie_count, 2);
    CHECK_EQ_I64(test, book->ties[book->rows[0].first_tie].state, LAKETICKETS_CLOSED);
    CHECK_EQ_I64(test, book->ties[book->rows[0].first_tie + 1].state, LAKETICKETS_OPEN);
}

static void t_what_a_ticket_becomes(ctest_t *test) {
    laketickets_kit_begin();
    laketickets_kit_ticket(1, "OPEN", "words");
    laketickets_kit_ticket(2, "OPEN", "## Goal\na\n");
    laketickets_kit_ticket(3, "OPEN", "## Done when\n- [ ] b\n");
    laketickets_kit_ticket(4, "OPEN", "## Order\n- after #1\n");
    laketickets_kit_titled(5, "EPIC: x", "");
    laketickets_kit_titled(6, "Epic: x", "## Goal\na\n");
    laketickets_kit_ticket(7, "OPEN", NULL);
    laketickets_kit_ticket(8, "OPEN", "## Goal\n\n## Done when\n- [ ] b\n");
    laketickets_kit_ticket(9, "OPEN", "## Parts\n- [ ] #10\n");
    check_both_ways(test,
                    "1 note; 2 look[no done when]; 3 look[no goal]; 4 look[no goal, no done when]; "
                    "5 look[no goal]; 6 tree; 7 note; 8 look[no goal]; 9 look[no goal]");
}

static void t_one_number_twice_is_named(ctest_t *test) {
    laketickets_kit_begin();
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(1, "OPEN", "words");
    laketickets_kit_ticket(2, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(2, "CLOSED", laketickets_kit_work);
    check_both_ways(test, "1 look[twice]; 1 look[twice]; 2 look[twice]");
}

CTEST_SUITE("laketickets_tie",
            {"a_ring_of_order_is_named", t_a_ring_of_order_is_named},
            {"the_shortest_ring_is_named", t_the_shortest_ring_is_named},
            {"a_long_ring_is_cut_and_counted", t_a_long_ring_is_cut_and_counted},
            {"a_closed_parent_is_named", t_a_closed_parent_is_named},
            {"a_second_parent_is_named", t_a_second_parent_is_named},
            {"a_ring_of_parents_is_named", t_a_ring_of_parents_is_named},
            {"a_list_gives_a_parent", t_a_list_gives_a_parent},
            {"a_closed_order_is_done", t_a_closed_order_is_done},
            {"what_a_ticket_becomes", t_what_a_ticket_becomes},
            {"one_number_twice_is_named", t_one_number_twice_is_named})

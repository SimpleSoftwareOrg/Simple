#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/tickets/tests/laketickets_sides_kit.h"

static char long_body[32770];
static char long_json[33000];
static char row_line[512];
static laketickets_face row_here;
static laketickets_face row_there;

static void add_usual_tickets(void) {
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_kit_titled(2, "new", laketickets_kit_work);
    laketickets_kit_ticket(3, "OPEN", laketickets_kit_work);
    laketickets_kit_titled(4, "new", laketickets_kit_work);
    laketickets_kit_ticket(5, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(7, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(8, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(9, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(10, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(11, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(12, "CLOSED", "");
}

static void add_kind_items(void) {
    laketickets_sides_kit_face usual = laketickets_sides_kit_usual;
    laketickets_sides_kit_face changed = usual;
    laketickets_sides_kit_item(1, 101, &usual, &usual);
    laketickets_sides_kit_item(2, 102, &usual, &usual);
    changed.title = "x";
    laketickets_sides_kit_item(3, 103, &changed, &usual);
    laketickets_sides_kit_item(4, 104, &changed, &usual);
    laketickets_sides_kit_item(6, 106, &usual, &usual);
    changed = usual;
    changed.body = "words";
    laketickets_sides_kit_item(7, 107, &changed, &usual);
    changed = usual;
    changed.parent = "amber#1";
    laketickets_sides_kit_item(8, 108, &changed, &usual);
    changed = usual;
    changed.waits = "amber#1";
    laketickets_sides_kit_item(9, 109, &changed, &usual);
    changed = usual;
    changed.open = 0;
    changed.ticked = 1;
    laketickets_sides_kit_item(10, 110, &changed, &usual);
    changed = usual;
    changed.state = "closed";
    laketickets_sides_kit_item(11, 111, &changed, &usual);
    laketickets_sides_kit_item(12, 112, &usual, &usual);
    laketickets_sides_kit_item(0, 113, &usual, NULL);
}

static void t_equal_sides_have_no_difference(ctest_t *test) {
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(2, "OPEN", laketickets_kit_work);
    laketickets_sides_kit_item(1, 101, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    laketickets_sides_kit_item(2, 102, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "");
    CHECK_EQ_U64(test, laketickets_sides_kit_sides()->compared[0], 2);
    CHECK_EQ_I64(test, laketickets_sides_exit(laketickets_sides_kit_sides()->code, laketickets_sides_differences(laketickets_sides_kit_sides())), 0);
}

static void t_each_kind_of_difference_is_named(ctest_t *test) {
    const laketickets_sides *sides;
    laketickets_sides_kit_begin();
    add_usual_tickets();
    add_kind_items();
    CHECK_EQ_STR(test, laketickets_sides_kit_said(),
                 "amber#2 title changed here; amber#3 title changed there; amber#4 title changed on both sides; "
                 "amber#6 ticket only there; amber#7 words changed there; amber#8 parent changed there; "
                 "amber#9 order changed there; amber#10 boxes changed there; amber#11 state changed there; "
                 "amber#12 state changed here; amber item 113 ticket only there; amber#5 ticket only here");
    sides = laketickets_sides_kit_sides();
    CHECK_EQ_U64(test, sides->compared[0], 13);
    CHECK_EQ_U64(test, laketickets_sides_differences(sides), 12);
    CHECK_EQ_I64(test, laketickets_sides_exit(sides->code, laketickets_sides_differences(sides)), 1);
}

static void t_a_change_on_both_sides_is_named_as_such(ctest_t *test) {
    laketickets_sides_kit_face now = laketickets_sides_kit_usual;
    laketickets_sides_kit_face was = laketickets_sides_kit_usual;
    laketickets_sides_kit_begin();
    laketickets_kit_titled(1, "a", laketickets_kit_work);
    now.title = "b";
    now.body = "words";
    was.title = "c";
    laketickets_sides_kit_item(1, 101, &now, &was);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "amber#1 title changed on both sides; amber#1 words changed there");
    laketickets_sides_kit_begin();
    laketickets_kit_titled(1, "a", laketickets_kit_work);
    now = laketickets_sides_kit_usual;
    now.body = "words";
    laketickets_sides_kit_item(1, 101, &now, &laketickets_sides_kit_usual);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "amber#1 title changed here; amber#1 words changed there");
}

static void t_the_same_change_on_both_sides_is_equal(ctest_t *test) {
    laketickets_sides_kit_face changed = laketickets_sides_kit_usual;
    laketickets_sides_kit_begin();
    laketickets_kit_titled(1, "new", laketickets_kit_work);
    changed.title = "new";
    laketickets_sides_kit_item(1, 101, &changed, &laketickets_sides_kit_usual);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "");
}

static void t_the_order_is_a_set(ctest_t *test) {
    static const char body[] = "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after #2, #3\n";
    laketickets_sides_kit_face first = laketickets_sides_kit_usual;
    laketickets_sides_kit_face closed = {"closed", "t", "", NULL, "", 0, 0};
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", body);
    laketickets_kit_ticket(2, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(3, "CLOSED", "");
    first.body = body;
    first.waits = "amber#3 amber#2";
    laketickets_sides_kit_item(1, 101, &first, &first);
    laketickets_sides_kit_item(2, 102, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    laketickets_sides_kit_item(3, 103, &closed, &closed);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "");
}

static void t_a_project_that_is_not_in_the_call_counts_by_its_number(ctest_t *test) {
    static const char body[] = "## Goal\na\n## Done when\n- [ ] b\nPart of other/place#9.\n";
    laketickets_sides_kit_face face = laketickets_sides_kit_usual;
    face.body = body;
    face.parent = "cedar#9";
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", body);
    laketickets_sides_kit_item(1, 101, &face, &face);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "");
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", body);
    face.parent = "cedar#8";
    laketickets_sides_kit_item(1, 101, &face, &face);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "amber#1 parent changed here");
}

static void t_a_closed_ticket_is_only_asked_for_its_state(ctest_t *test) {
    laketickets_sides_kit_face closed = {"closed", "x", "", NULL, "", 0, 0};
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "CLOSED", "");
    laketickets_sides_kit_item(1, 101, &closed, &laketickets_sides_kit_usual);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "");
    CHECK_EQ_U64(test, laketickets_sides_kit_sides()->compared[0], 1);
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "CLOSED", "");
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "");
    CHECK_EQ_U64(test, laketickets_sides_kit_sides()->compared[0], 0);
}

static void t_what_cannot_be_read_is_never_equal(ctest_t *test) {
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_kit_raw("5");
    laketickets_sides_kit_item(1, 101, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(),
                 "amber#1 ticket not readable here; amber#0 ticket not readable here; amber#1 ticket not readable here");
}

static void t_a_long_ticket_is_compared_by_its_words(ctest_t *test) {
    core_buf_t out;
    laketickets_sides_kit_face face = {"open", "t", long_body, NULL, "", 7, 0};
    laketickets_sides_kit_face words = {"open", "t", "words", NULL, "", 7, 0};
    memset(long_body, 'a', 32769);
    long_body[32769] = '\0';
    (void)core_buf_init(&out, long_json, sizeof long_json);
    core_buf_put_str(&out, core_str_from_cstr("[{\"number\":1,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\""));
    core_buf_put(&out, long_body, 32769);
    core_buf_put_str(&out, core_str_from_cstr("\",\"author\":{\"login\":\"rosa\"}}]"));
    laketickets_sides_kit_begin();
    CHECK_EQ_I64(test, laketickets_kit_read_text(laketickets_kit_book(), 0, core_buf_str(&out), 0), LAKETICKETS_DONE);
    laketickets_finish(laketickets_kit_book());
    laketickets_sides_kit_item(1, 101, &face, &face);
    CHECK_EQ_STR(test, laketickets_sides_kit_run(), "");
    laketickets_sides_kit_begin();
    CHECK_EQ_I64(test, laketickets_kit_read_text(laketickets_kit_book(), 0, core_buf_str(&out), 0), LAKETICKETS_DONE);
    laketickets_finish(laketickets_kit_book());
    laketickets_sides_kit_item(1, 101, &words, &words);
    CHECK_EQ_STR(test, laketickets_sides_kit_run(), "amber#1 words changed here");
}

static void t_a_row_shows_both_values(ctest_t *test) {
    core_buf_t out;
    laketickets_difference difference = {&row_here, &row_there, 102, 0, 2, LAKETICKETS_FIELD_TITLE, LAKETICKETS_CHANGED_HERE};
    laketickets_sides_kit_begin();
    (void)laketickets_kit_said(false);
    memset(&row_here, 0, sizeof row_here);
    memset(&row_there, 0, sizeof row_there);
    row_here.title = core_str_from_cstr("new");
    row_there.title = core_str_from_cstr("t");
    (void)core_buf_init(&out, row_line, sizeof row_line);
    CHECK(test, laketickets_put_difference(laketickets_kit_book(), &difference, &out));
    CHECK_EQ_STR(test, core_buf_cstr(&out), "amber#2\ttitle\tchanged here\tnew\tt\n");
    row_there.title = core_str_from_cstr("x\ty");
    (void)core_buf_init(&out, row_line, sizeof row_line);
    CHECK(test, laketickets_put_difference(laketickets_kit_book(), &difference, &out));
    CHECK_EQ_STR(test, core_buf_cstr(&out), "amber#2\ttitle\tchanged here\tnew\tx y\n");
}

static void t_every_printed_row_shows_both_values(ctest_t *test) {
    laketickets_sides_kit_begin();
    add_usual_tickets();
    add_kind_items();
    (void)laketickets_sides_kit_said();
    CHECK_EQ_STR(test, laketickets_sides_kit_rows(),
                 "amber#2\ttitle\tchanged here\tnew\tt\n"
                 "amber#3\ttitle\tchanged there\tt\tx\n"
                 "amber#4\ttitle\tchanged on both sides\tnew\tx\n"
                 "amber#6\tticket\tonly there\t\t\n"
                 "amber#7\twords\tchanged there\t19366740e6ba\tdba36bffa5ca\n"
                 "amber#8\tparent\tchanged there\tnone\tamber#1\n"
                 "amber#9\torder\tchanged there\tnone\tamber#1\n"
                 "amber#10\tboxes\tchanged there\t0 of 1 ticked\t1 of 1 ticked\n"
                 "amber#11\tstate\tchanged there\topen\tclosed\n"
                 "amber#12\tstate\tchanged here\tclosed\topen\n"
                 "amber item 113\tticket\tonly there\t\t\n"
                 "amber#5\tticket\tonly here\t\t\n");
}

static void t_an_added_box_and_a_ticked_box_are_differences(ctest_t *test) {
    laketickets_sides_kit_face added = laketickets_sides_kit_usual;
    laketickets_sides_kit_face ticked = laketickets_sides_kit_usual;
    added.open = 2;
    ticked.ticked = 1;
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(2, "OPEN", laketickets_kit_work);
    laketickets_sides_kit_item(1, 101, &added, &laketickets_sides_kit_usual);
    laketickets_sides_kit_item(2, 102, &ticked, &laketickets_sides_kit_usual);
    (void)laketickets_sides_kit_said();
    CHECK_EQ_STR(test, laketickets_sides_kit_rows(),
                 "amber#1\tboxes\tchanged there\t0 of 1 ticked\t0 of 2 ticked\n"
                 "amber#2\tboxes\tchanged there\t0 of 1 ticked\t1 of 2 ticked\n");
}

static void t_an_outside_order_is_never_a_project_of_the_call(ctest_t *test) {
    static const char body[] = "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after other/place#1\n";
    laketickets_sides_kit_face now = laketickets_sides_kit_usual;
    laketickets_sides_kit_face was = laketickets_sides_kit_usual;
    now.body = body;
    now.waits = "amber#1";
    was.body = body;
    was.waits = "cedar#1";
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(2, "OPEN", body);
    laketickets_sides_kit_item(1, 101, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    laketickets_sides_kit_item(2, 102, &now, &was);
    (void)laketickets_sides_kit_said();
    CHECK_EQ_STR(test, laketickets_sides_kit_rows(), "amber#2\torder\tchanged there\t?#1\tamber#1\n");
}

static void t_two_outside_orders_with_one_number_stand_here_once(ctest_t *test) {
    static const char body[] = "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after other/place#1, third/thing#1\n";
    laketickets_sides_kit_face face = laketickets_sides_kit_usual;
    face.body = body;
    face.waits = "cedar#1 dune#1";
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", body);
    laketickets_sides_kit_item(1, 101, &face, &face);
    (void)laketickets_sides_kit_said();
    CHECK_EQ_STR(test, laketickets_sides_kit_rows(), "amber#1\torder\tchanged here\t?#1\tcedar#1, dune#1\n");
}

static void t_an_outside_parent_is_never_a_project_of_the_call(ctest_t *test) {
    static const char body[] = "## Goal\na\n## Done when\n- [ ] b\nPart of other/place#1.\n";
    laketickets_sides_kit_face now = laketickets_sides_kit_usual;
    laketickets_sides_kit_face was = laketickets_sides_kit_usual;
    now.body = body;
    now.parent = "amber#1";
    was.body = body;
    was.parent = "cedar#1";
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(2, "OPEN", body);
    laketickets_sides_kit_item(1, 101, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    laketickets_sides_kit_item(2, 102, &now, &was);
    (void)laketickets_sides_kit_said();
    CHECK_EQ_STR(test, laketickets_sides_kit_rows(), "amber#2\tparent\tchanged there\t?#1\tamber#1\n");
}

static void t_duplicate_and_wildcard_orders_match_one_to_one(ctest_t *test) {
    static const char body_one_three[] = "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after #1, #3\n";
    static const char body_wild_last[] = "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after #1, other/place#1\n";
    static const char body_wild_first[] = "## Goal\na\n## Done when\n- [ ] b\n## Order\n- after other/place#1, #1\n";
    laketickets_sides_kit_face now = laketickets_sides_kit_usual;
    laketickets_sides_kit_face was = laketickets_sides_kit_usual;
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", body_one_three);
    now.body = body_one_three;
    now.waits = "amber#1 amber#1";
    was.body = body_one_three;
    was.waits = "amber#1 amber#2";
    laketickets_sides_kit_item(1, 101, &now, &was);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "amber#1 order changed on both sides");
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", body_wild_last);
    now.body = body_wild_last;
    now.waits = "amber#1 cedar#2";
    laketickets_sides_kit_item(1, 101, &now, &now);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "amber#1 order changed here");
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", body_wild_first);
    now.body = body_wild_first;
    now.waits = "amber#1 cedar#1";
    laketickets_sides_kit_item(1, 101, &now, &now);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "");
}

CTEST_SUITE("laketickets_sides",
            {"equal_sides_have_no_difference", t_equal_sides_have_no_difference},
            {"each_kind_of_difference_is_named", t_each_kind_of_difference_is_named},
            {"a_change_on_both_sides_is_named_as_such", t_a_change_on_both_sides_is_named_as_such},
            {"the_same_change_on_both_sides_is_equal", t_the_same_change_on_both_sides_is_equal},
            {"the_order_is_a_set", t_the_order_is_a_set},
            {"duplicate_and_wildcard_orders_match_one_to_one", t_duplicate_and_wildcard_orders_match_one_to_one},
            {"a_project_that_is_not_in_the_call_counts_by_its_number", t_a_project_that_is_not_in_the_call_counts_by_its_number},
            {"a_closed_ticket_is_only_asked_for_its_state", t_a_closed_ticket_is_only_asked_for_its_state},
            {"what_cannot_be_read_is_never_equal", t_what_cannot_be_read_is_never_equal},
            {"a_long_ticket_is_compared_by_its_words", t_a_long_ticket_is_compared_by_its_words},
            {"a_row_shows_both_values", t_a_row_shows_both_values},
            {"every_printed_row_shows_both_values", t_every_printed_row_shows_both_values},
            {"an_added_box_and_a_ticked_box_are_differences", t_an_added_box_and_a_ticked_box_are_differences},
            {"an_outside_order_is_never_a_project_of_the_call", t_an_outside_order_is_never_a_project_of_the_call},
            {"two_outside_orders_with_one_number_stand_here_once", t_two_outside_orders_with_one_number_stand_here_once},
            {"an_outside_parent_is_never_a_project_of_the_call", t_an_outside_parent_is_never_a_project_of_the_call})

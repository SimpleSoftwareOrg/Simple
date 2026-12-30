#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/designfit/tests/designfit_kit.h"

static kit_tree tree;
static designfit_room room;
static designfit_report report;

static void finds(ctest_t *test, uint32_t count) {
    designfit_tree view = designfit_kit_view(&tree);
    CHECK(test, designfit_check(&view, &room, &report));
    CHECK_EQ_U64(test, report.count, count);
}

static void names(ctest_t *test, uint32_t place, designfit_finding wanted) {
    const designfit_finding *finding = &report.findings[place];
    CHECK_EQ_U64(test, finding->rule, wanted.rule);
    CHECK_EQ_U64(test, finding->part, wanted.part);
    CHECK_EQ_U64(test, finding->event, wanted.event);
    CHECK_EQ_U64(test, finding->other, wanted.other);
}

static void finds_only(ctest_t *test, designfit_finding wanted) {
    finds(test, 1);
    names(test, 0, wanted);
}

static void t_a_sound_tree_of_three_levels_has_no_finding(ctest_t *test) {
    kit_sound(&tree);
    finds(test, 0);
}

static void t_an_event_without_a_sender_is_found(ctest_t *test) {
    kit_sound(&tree);
    kit_drop_line(&tree, KIT_BOOK, KIT_ANSWERED, KIT_ENTRY);
    finds_only(test, (designfit_finding){DESIGNFIT_NO_SENDER, KIT_ENTRY, KIT_ANSWERED, KIT_BOOK});
    kit_sound(&tree);
    kit_add_line(&tree, (kit_row){KIT_BOOK, KIT_OTHER, DESIGNFIT_IN, DESIGNFIT_NONE});
    finds_only(test, (designfit_finding){DESIGNFIT_NO_SENDER, KIT_BOOK, KIT_OTHER, DESIGNFIT_NONE});
    kit_sound(&tree);
    kit_add_line(&tree, (kit_row){KIT_BOOK, KIT_OTHER, DESIGNFIT_IN, KIT_DOOR});
    finds_only(test, (designfit_finding){DESIGNFIT_NO_SENDER, KIT_BOOK, KIT_OTHER, KIT_DOOR});
}

static void t_an_event_from_nowhere_is_no_second_sender(ctest_t *test) {
    kit_sound(&tree);
    kit_add_line(&tree, (kit_row){KIT_BOOK, KIT_COUNTED, DESIGNFIT_IN, DESIGNFIT_NONE});
    finds_only(test, (designfit_finding){DESIGNFIT_NO_SENDER, KIT_BOOK, KIT_COUNTED, DESIGNFIT_NONE});
}

static void t_r4_an_event_without_a_receiver_is_found(ctest_t *test) {
    kit_sound(&tree);
    kit_drop_line(&tree, KIT_BOOK, KIT_ASKED, KIT_ENTRY);
    finds_only(test, (designfit_finding){DESIGNFIT_NO_RECEIVER, KIT_ENTRY, KIT_ASKED, KIT_BOOK});
    kit_sound(&tree);
    kit_add_line(&tree, (kit_row){KIT_BOOK, KIT_OTHER, DESIGNFIT_OUT, DESIGNFIT_NONE});
    finds_only(test, (designfit_finding){DESIGNFIT_NO_RECEIVER, KIT_BOOK, KIT_OTHER, DESIGNFIT_NONE});
    kit_sound(&tree);
    kit_add_line(&tree, (kit_row){KIT_BOOK, KIT_OTHER, DESIGNFIT_OUT, KIT_DOOR});
    finds_only(test, (designfit_finding){DESIGNFIT_NO_RECEIVER, KIT_BOOK, KIT_OTHER, KIT_DOOR});
}

static void t_only_recorded_needs_no_receiver(ctest_t *test) {
    kit_sound(&tree);
    kit_add_line(&tree, (kit_row){KIT_BOOK, KIT_OTHER, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
    finds(test, 0);
}

static void t_an_event_does_not_skip_a_level(ctest_t *test) {
    kit_sound(&tree);
    kit_add_line(&tree, (kit_row){KIT_BOOK, KIT_OTHER, DESIGNFIT_OUT, KIT_LIST});
    kit_add_line(&tree, (kit_row){KIT_LIST, KIT_OTHER, DESIGNFIT_IN, KIT_BOOK});
    finds(test, 2);
    names(test, 0, (designfit_finding){DESIGNFIT_NO_SENDER, KIT_LIST, KIT_OTHER, KIT_BOOK});
    names(test, 1, (designfit_finding){DESIGNFIT_NO_RECEIVER, KIT_BOOK, KIT_OTHER, KIT_LIST});
}

static void t_an_edge_that_no_child_carries_is_found(ctest_t *test) {
    kit_sound(&tree);
    kit_drop_line(&tree, KIT_ENTRY, KIT_SCAN, KIT_DOOR);
    finds_only(test, (designfit_finding){DESIGNFIT_NO_CHILD_TAKES, KIT_DOOR, KIT_SCAN, KIT_CLUB});
    kit_sound(&tree);
    kit_drop_line(&tree, KIT_LOCK, KIT_OPEN, KIT_DOOR);
    finds_only(test, (designfit_finding){DESIGNFIT_NO_CHILD_SENDS, KIT_DOOR, KIT_OPEN, KIT_CLUB});
    kit_sound(&tree);
    kit_drop_line(&tree, KIT_ENTRY, KIT_REFUSED, DESIGNFIT_NONE);
    finds_only(test, (designfit_finding){DESIGNFIT_NO_CHILD_SENDS, KIT_DOOR, KIT_REFUSED, DESIGNFIT_NONE});
}

static void t_a_record_of_the_parent_may_come_over_the_edge(ctest_t *test) {
    kit_sound(&tree);
    kit_drop_line(&tree, KIT_ENTRY, KIT_REFUSED, DESIGNFIT_NONE);
    kit_add_line(&tree, (kit_row){KIT_ENTRY, KIT_REFUSED, DESIGNFIT_OUT, KIT_DOOR});
    finds(test, 0);
    kit_sound(&tree);
    kit_drop_line(&tree, KIT_LOCK, KIT_OPEN, KIT_DOOR);
    kit_add_line(&tree, (kit_row){KIT_LOCK, KIT_OPEN, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
    finds_only(test, (designfit_finding){DESIGNFIT_NO_CHILD_SENDS, KIT_DOOR, KIT_OPEN, KIT_CLUB});
}

static void t_two_layouts_of_one_event_are_found(ctest_t *test) {
    kit_sound(&tree);
    kit_line(&tree, KIT_LIST, KIT_LET_IN, KIT_DOOR)->layout = 1;
    finds_only(test, (designfit_finding){DESIGNFIT_OTHER_LAYOUT, KIT_LIST, KIT_LET_IN, KIT_DOOR});
    kit_sound(&tree);
    kit_line(&tree, KIT_ENTRY, KIT_SCAN, KIT_DOOR)->layout = 1;
    finds_only(test, (designfit_finding){DESIGNFIT_OTHER_LAYOUT, KIT_ENTRY, KIT_SCAN, KIT_DOOR});
    kit_sound(&tree);
    kit_line(&tree, KIT_LOCK, KIT_OPEN, KIT_DOOR)->layout = 1;
    finds_only(test, (designfit_finding){DESIGNFIT_OTHER_LAYOUT, KIT_LOCK, KIT_OPEN, KIT_DOOR});
}

static void t_a_record_on_two_levels_has_one_layout(ctest_t *test) {
    kit_sound(&tree);
    kit_line(&tree, KIT_ENTRY, KIT_REFUSED, DESIGNFIT_NONE)->layout = 1;
    finds_only(test, (designfit_finding){DESIGNFIT_OTHER_LAYOUT, KIT_ENTRY, KIT_REFUSED, KIT_DOOR});
    kit_sound(&tree);
    kit_line(&tree, KIT_DOOR, KIT_REFUSED, DESIGNFIT_NONE)->layout = 1;
    finds_only(test, (designfit_finding){DESIGNFIT_OTHER_LAYOUT, KIT_ENTRY, KIT_REFUSED, KIT_DOOR});
    kit_line(&tree, KIT_ENTRY, KIT_REFUSED, DESIGNFIT_NONE)->layout = 0;
    finds(test, 0);
    kit_line(&tree, KIT_ENTRY, KIT_REFUSED, DESIGNFIT_NONE)->layout = 2;
    kit_line(&tree, KIT_DOOR, KIT_REFUSED, DESIGNFIT_NONE)->layout = 0;
    finds(test, 0);
    kit_add_line(&tree, (kit_row){KIT_BOOK, KIT_SCAN, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
    kit_line(&tree, KIT_BOOK, KIT_SCAN, DESIGNFIT_NONE)->layout = 1;
    finds_only(test, (designfit_finding){DESIGNFIT_SECOND_SENDER, KIT_BOOK, KIT_SCAN, DESIGNFIT_NONE});
}

static void t_a_layout_that_is_not_said_is_not_compared(ctest_t *test) {
    kit_sound(&tree);
    kit_line(&tree, KIT_LIST, KIT_LET_IN, KIT_DOOR)->layout = 0;
    kit_line(&tree, KIT_BOOK, KIT_ANSWERED, KIT_ENTRY)->layout = 0;
    finds(test, 0);
}

static void t_a_second_sender_is_found(ctest_t *test) {
    kit_sound(&tree);
    kit_add_line(&tree, (kit_row){KIT_BOOK, KIT_REFUSED, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
    finds_only(test, (designfit_finding){DESIGNFIT_SECOND_SENDER, KIT_BOOK, KIT_REFUSED, KIT_ENTRY});
    kit_sound(&tree);
    kit_add_line(&tree, (kit_row){KIT_BOOK, KIT_SCAN, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
    finds_only(test, (designfit_finding){DESIGNFIT_SECOND_SENDER, KIT_BOOK, KIT_SCAN, DESIGNFIT_NONE});
}

static void t_one_sender_may_have_two_receivers(ctest_t *test) {
    kit_sound(&tree);
    kit_add_line(&tree, (kit_row){KIT_ENTRY, KIT_LET_IN, DESIGNFIT_OUT, KIT_BOOK});
    kit_add_line(&tree, (kit_row){KIT_BOOK, KIT_LET_IN, DESIGNFIT_IN, KIT_ENTRY});
    finds(test, 0);
    kit_add_line(&tree, (kit_row){KIT_LOCK, KIT_LET_IN, DESIGNFIT_OUT, KIT_DOOR});
    kit_add_line(&tree, (kit_row){KIT_LOCK, KIT_LET_IN, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
    finds_only(test, (designfit_finding){DESIGNFIT_SECOND_SENDER, KIT_LOCK, KIT_LET_IN, KIT_ENTRY});
}

static void t_a_foreign_interface_in_an_upper_part_is_found(ctest_t *test) {
    kit_sound(&tree);
    tree.parts[KIT_DOOR].outside = true;
    finds_only(test, (designfit_finding){DESIGNFIT_UPPER_OUTSIDE, KIT_DOOR, DESIGNFIT_NONE, DESIGNFIT_NONE});
}

static void t_a_part_of_the_last_level_with_children_is_found(ctest_t *test) {
    kit_sound(&tree);
    tree.parts[KIT_DOOR].last = true;
    finds_only(test, (designfit_finding){DESIGNFIT_LAST_WITH_CHILDREN, KIT_DOOR, DESIGNFIT_NONE, DESIGNFIT_NONE});
    tree.parts[KIT_DOOR].outside = true;
    finds_only(test, (designfit_finding){DESIGNFIT_LAST_WITH_CHILDREN, KIT_DOOR, DESIGNFIT_NONE, DESIGNFIT_NONE});
}

static void t_an_empty_part_is_found(ctest_t *test) {
    kit_sound(&tree);
    kit_add_part(&tree, KIT_DOOR, true, false);
    finds_only(test, (designfit_finding){DESIGNFIT_EMPTY, KIT_SPARE, DESIGNFIT_NONE, DESIGNFIT_NONE});
    kit_sound(&tree);
    tree.parts[KIT_LIST].last = false;
    finds_only(test, (designfit_finding){DESIGNFIT_EMPTY, KIT_LIST, DESIGNFIT_NONE, DESIGNFIT_NONE});
}

static void t_a_part_that_is_its_own_ancestor_is_found(ctest_t *test) {
    kit_sound(&tree);
    tree.parts[KIT_CLUB].parent = KIT_LOCK;
    finds_only(test, (designfit_finding){DESIGNFIT_OWN_ANCESTOR, KIT_CLUB, DESIGNFIT_NONE, KIT_LOCK});
    kit_sound(&tree);
    tree.parts[KIT_LIST].parent = KIT_LIST;
    finds_only(test, (designfit_finding){DESIGNFIT_OWN_ANCESTOR, KIT_LIST, DESIGNFIT_NONE, KIT_LIST});
}

static void t_an_event_that_starts_itself_again_is_found(ctest_t *test) {
    kit_sound(&tree);
    kit_add_give(&tree, KIT_ENTRY, KIT_ANSWERED, KIT_ASKED);
    finds_only(test, (designfit_finding){DESIGNFIT_RING, KIT_ENTRY, KIT_ASKED, DESIGNFIT_NONE});
    kit_sound(&tree);
    kit_add_give(&tree, KIT_LIST, KIT_LET_IN, KIT_LET_IN);
    finds_only(test, (designfit_finding){DESIGNFIT_RING, KIT_LIST, KIT_LET_IN, DESIGNFIT_NONE});
    kit_add_give(&tree, KIT_ENTRY, KIT_ANSWERED, KIT_ASKED);
    finds(test, 2);
}

static void t_a_step_outside_ends_a_ring(ctest_t *test) {
    kit_sound(&tree);
    kit_add_give(&tree, KIT_ENTRY, KIT_OPEN, KIT_UNLOCK);
    finds(test, 0);
    tree.parts[KIT_LOCK].outside = false;
    finds_only(test, (designfit_finding){DESIGNFIT_RING, KIT_ENTRY, KIT_UNLOCK, DESIGNFIT_NONE});
}

static void t_an_upper_part_only_repeats_what_its_children_give(ctest_t *test) {
    kit_sound(&tree);
    kit_add_give(&tree, KIT_DOOR, KIT_SCAN, KIT_SCAN);
    finds(test, 0);
}

static void t_a_child_may_stand_before_its_parent(ctest_t *test) {
    memset(&tree, 0, sizeof tree);
    kit_add_part(&tree, 1, true, false);
    kit_add_part(&tree, DESIGNFIT_NONE, false, false);
    kit_add_line(&tree, (kit_row){0, KIT_OPEN, DESIGNFIT_OUT, 1});
    kit_add_line(&tree, (kit_row){1, KIT_OPEN, DESIGNFIT_OUT, DESIGNFIT_NONE});
    finds(test, 0);
}

static void t_two_tops_are_brothers(ctest_t *test) {
    memset(&tree, 0, sizeof tree);
    kit_add_part(&tree, DESIGNFIT_NONE, true, false);
    kit_add_part(&tree, DESIGNFIT_NONE, true, false);
    kit_add_line(&tree, (kit_row){1, KIT_OTHER, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
    kit_add_line(&tree, (kit_row){0, KIT_ASKED, DESIGNFIT_OUT, 1});
    finds_only(test, (designfit_finding){DESIGNFIT_NO_RECEIVER, 0, KIT_ASKED, 1});
    kit_add_line(&tree, (kit_row){1, KIT_ASKED, DESIGNFIT_IN, 0});
    finds(test, 0);
    kit_add_line(&tree, (kit_row){1, KIT_ASKED, DESIGNFIT_OUT, DESIGNFIT_NONE});
    kit_add_line(&tree, (kit_row){1, KIT_ASKED, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
    finds_only(test, (designfit_finding){DESIGNFIT_SECOND_SENDER, 1, KIT_ASKED, 0});
}

CTEST_SUITE("designfit", {"a_sound_tree_of_three_levels_has_no_finding", t_a_sound_tree_of_three_levels_has_no_finding},
            {"an_event_without_a_sender_is_found", t_an_event_without_a_sender_is_found},
            {"an_event_from_nowhere_is_no_second_sender", t_an_event_from_nowhere_is_no_second_sender},
            {"r4_an_event_without_a_receiver_is_found", t_r4_an_event_without_a_receiver_is_found},
            {"only_recorded_needs_no_receiver", t_only_recorded_needs_no_receiver},
            {"an_event_does_not_skip_a_level", t_an_event_does_not_skip_a_level},
            {"an_edge_that_no_child_carries_is_found", t_an_edge_that_no_child_carries_is_found},
            {"a_record_of_the_parent_may_come_over_the_edge", t_a_record_of_the_parent_may_come_over_the_edge},
            {"two_layouts_of_one_event_are_found", t_two_layouts_of_one_event_are_found},
            {"a_record_on_two_levels_has_one_layout", t_a_record_on_two_levels_has_one_layout},
            {"a_layout_that_is_not_said_is_not_compared", t_a_layout_that_is_not_said_is_not_compared},
            {"a_second_sender_is_found", t_a_second_sender_is_found},
            {"one_sender_may_have_two_receivers", t_one_sender_may_have_two_receivers},
            {"a_foreign_interface_in_an_upper_part_is_found", t_a_foreign_interface_in_an_upper_part_is_found},
            {"a_part_of_the_last_level_with_children_is_found", t_a_part_of_the_last_level_with_children_is_found},
            {"an_empty_part_is_found", t_an_empty_part_is_found},
            {"a_part_that_is_its_own_ancestor_is_found", t_a_part_that_is_its_own_ancestor_is_found},
            {"an_event_that_starts_itself_again_is_found", t_an_event_that_starts_itself_again_is_found},
            {"a_step_outside_ends_a_ring", t_a_step_outside_ends_a_ring},
            {"an_upper_part_only_repeats_what_its_children_give", t_an_upper_part_only_repeats_what_its_children_give},
            {"a_child_may_stand_before_its_parent", t_a_child_may_stand_before_its_parent},
            {"two_tops_are_brothers", t_two_tops_are_brothers})

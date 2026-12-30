#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/designfit/tests/designfit_kit.h"

enum { ORDERS = 100, MANY = 100 };

static kit_tree tree;
static designfit_room room;
static designfit_report first;
static designfit_report report;

static bool check_into(designfit_report *into) {
    designfit_tree view = designfit_kit_view(&tree);
    memset(into, 0, sizeof *into);
    return designfit_check(&view, &room, into);
}

static void same_in_every_order(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, 1173);
    CHECK(test, check_into(&first));
    for (uint32_t order = 0; order < ORDERS; order++) {
        kit_shuffle(&tree, &random);
        CHECK(test, check_into(&report));
        CHECK_EQ_MEM(test, &report, sizeof report, &first, sizeof first);
    }
}

static void add_faults(void) {
    kit_add_line(&tree, (kit_row){KIT_BOOK, KIT_REFUSED, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
    kit_add_line(&tree, (kit_row){KIT_LOCK, KIT_REFUSED, DESIGNFIT_OUT, KIT_BOOK});
    kit_add_line(&tree, (kit_row){KIT_LOCK, KIT_REFUSED, DESIGNFIT_OUT, KIT_ENTRY});
    kit_add_give(&tree, KIT_ENTRY, KIT_ANSWERED, KIT_ASKED);
    kit_add_give(&tree, KIT_BOOK, KIT_ANSWERED, KIT_ASKED);
    kit_add_give(&tree, KIT_BOOK, KIT_LET_IN, KIT_ANSWERED);
    kit_line(&tree, KIT_LIST, KIT_LET_IN, KIT_DOOR)->layout = 1;
}

static void t_the_order_of_the_lines_changes_nothing(ctest_t *test) {
    kit_sound(&tree);
    same_in_every_order(test);
    CHECK_EQ_U64(test, first.count, 0);
    add_faults();
    same_in_every_order(test);
    CHECK_EQ_U64(test, first.count, 7);
}

static void t_more_than_64_findings_say_so(ctest_t *test) {
    kit_sound(&tree);
    for (uint32_t event = MANY; event < 2 * MANY; event++) kit_add_line(&tree, (kit_row){KIT_BOOK, event, DESIGNFIT_IN, DESIGNFIT_NONE});
    same_in_every_order(test);
    CHECK_EQ_U64(test, first.count, MANY);
    for (uint32_t place = 0; place < DESIGNFIT_FINDINGS; place++) CHECK_EQ_U64(test, first.findings[place].event, MANY + place);
}

static void full_tree(void) {
    memset(&tree, 0, sizeof tree);
    kit_add_part(&tree, DESIGNFIT_NONE, false, false);
    while (tree.part_count < DESIGNFIT_PARTS) kit_add_part(&tree, 0, true, false);
    for (uint32_t pair = 0; pair < DESIGNFIT_LINES / 2; pair++) {
        uint32_t sender = 1u + pair % (DESIGNFIT_PARTS - 1u);
        uint32_t receiver = 1u + (pair + 1u) % (DESIGNFIT_PARTS - 1u);
        kit_add_line(&tree, (kit_row){sender, pair, DESIGNFIT_OUT, receiver});
        kit_add_line(&tree, (kit_row){receiver, pair, DESIGNFIT_IN, sender});
    }
    kit_add_line(&tree, (kit_row){0, 0, DESIGNFIT_IN, DESIGNFIT_NONE});
    tree.line_count--;
    tree.lines[0] = tree.lines[tree.line_count];
    for (uint32_t give = 0; give < DESIGNFIT_LINES; give++) kit_add_give(&tree, 1, give, (give + 1u) % DESIGNFIT_LINES);
}

static void t_the_largest_tree_is_checked(ctest_t *test) {
    full_tree();
    CHECK(test, check_into(&report));
    CHECK_EQ_U64(test, report.count, 3);
    CHECK(test, report.findings[2].rule == DESIGNFIT_RING && report.findings[2].event == 0);
}

static void t_a_tree_above_a_limit_is_not_checked(ctest_t *test) {
    full_tree();
    kit_add_part(&tree, 0, true, false);
    CHECK(test, !check_into(&report) && report.count == 0);
    full_tree();
    kit_add_line(&tree, (kit_row){1, DESIGNFIT_LINES, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
    CHECK(test, !check_into(&report));
    full_tree();
    kit_add_give(&tree, 1, 0, 0);
    CHECK(test, !check_into(&report));
}

static void t_figures_that_name_nothing_are_not_checked(ctest_t *test) {
    kit_sound(&tree);
    tree.parts[KIT_LIST].parent = tree.part_count;
    CHECK(test, !check_into(&report));
    kit_sound(&tree);
    tree.parts[KIT_LIST].name = tree.parts[KIT_BOOK].name;
    CHECK(test, !check_into(&report));
    kit_sound(&tree);
    tree.lines[2].part = tree.part_count;
    CHECK(test, !check_into(&report));
    kit_sound(&tree);
    tree.lines[2].partner = tree.part_count;
    CHECK(test, !check_into(&report));
    kit_sound(&tree);
    tree.gives[2].part = tree.part_count;
    CHECK(test, !check_into(&report));
    kit_sound(&tree);
    kit_add_line(&tree, (kit_row){KIT_ENTRY, KIT_SCAN, DESIGNFIT_IN, KIT_DOOR});
    CHECK(test, !check_into(&report));
    kit_sound(&tree);
    kit_line(&tree, KIT_ENTRY, KIT_LET_IN, KIT_DOOR)->way = DESIGNFIT_RECORDED;
    CHECK(test, !check_into(&report));
}

CTEST_SUITE("designfit_whole", {"the_order_of_the_lines_changes_nothing", t_the_order_of_the_lines_changes_nothing},
            {"more_than_64_findings_say_so", t_more_than_64_findings_say_so},
            {"the_largest_tree_is_checked", t_the_largest_tree_is_checked},
            {"a_tree_above_a_limit_is_not_checked", t_a_tree_above_a_limit_is_not_checked},
            {"figures_that_name_nothing_are_not_checked", t_figures_that_name_nothing_are_not_checked})

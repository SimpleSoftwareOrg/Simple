#include "ctest/ctest.h"
#include "lib/ds/designfit/tests/designfit_kit.h"

static kit_tree old;
static kit_tree new;
static designfit_changes changes;

static void start(void) {
    kit_sound(&old);
    kit_sound(&new);
}

static void compares(ctest_t *test, uint32_t count) {
    designfit_tree left = designfit_kit_view(&old);
    designfit_tree right = designfit_kit_view(&new);
    CHECK(test, designfit_changed(&left, &right, &changes));
    CHECK_EQ_U64(test, changes.count, count);
}

static void names(ctest_t *test, uint32_t place, uint32_t part) {
    CHECK_EQ_U64(test, changes.names[place], 100u - part);
}

static void t_a_changed_layout_names_both_ends(ctest_t *test) {
    start();
    kit_line(&old, KIT_BOOK, KIT_ASKED, KIT_ENTRY)->layout = 0;
    kit_line(&new, KIT_BOOK, KIT_ASKED, KIT_ENTRY)->layout = 0;
    kit_line(&new, KIT_ENTRY, KIT_ASKED, KIT_BOOK)->layout = 1;
    compares(test, 2);
    names(test, 0, KIT_BOOK);
    names(test, 1, KIT_ENTRY);
}

static void t_the_same_tree_in_another_order_has_no_change(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, 7);
    start();
    kit_shuffle(&new, &random);
    compares(test, 0);
}

static void t_a_part_keeps_its_name_at_another_place(ctest_t *test) {
    start();
    designfit_part part = new.parts[KIT_BOOK];
    new.parts[KIT_BOOK] = new.parts[KIT_LOCK];
    new.parts[KIT_LOCK] = part;
    for (uint32_t place = 0; place < new.line_count; place++) {
        designfit_line *line = &new.lines[place];
        if (line->part >= KIT_BOOK) line->part = KIT_BOOK + KIT_LOCK - line->part;
        if (line->partner == KIT_BOOK || line->partner == KIT_LOCK) line->partner = KIT_BOOK + KIT_LOCK - line->partner;
    }
    compares(test, 0);
}

static void t_a_new_event_and_one_that_is_gone_are_named(ctest_t *test) {
    start();
    kit_add_line(&new, (kit_row){KIT_LIST, KIT_OTHER, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
    compares(test, 1);
    names(test, 0, KIT_LIST);
    start();
    kit_drop_line(&new, KIT_LIST, KIT_COUNTED, DESIGNFIT_NONE);
    compares(test, 1);
    names(test, 0, KIT_LIST);
}

static void t_a_part_that_came_or_went_is_named(ctest_t *test) {
    start();
    kit_add_part(&new, KIT_DOOR, true, false);
    compares(test, 1);
    names(test, 0, KIT_SPARE);
    start();
    kit_add_part(&old, KIT_DOOR, true, false);
    compares(test, 1);
    names(test, 0, KIT_SPARE);
}

static void t_128_names_have_room(ctest_t *test) {
    start();
    while (old.part_count < DESIGNFIT_PARTS) kit_add_part(&old, KIT_DOOR, true, false);
    while (new.part_count < DESIGNFIT_PARTS) kit_add_part(&new, KIT_DOOR, true, false);
    for (uint32_t place = 0; place < DESIGNFIT_PARTS; place++) new.parts[place].name += 1000;
    compares(test, 2 * DESIGNFIT_PARTS);
    for (uint32_t place = 1; place < changes.count; place++) CHECK(test, changes.names[place - 1u] < changes.names[place]);
}

static void t_a_tree_that_names_nothing_is_not_compared(ctest_t *test) {
    start();
    designfit_tree left = designfit_kit_view(&old);
    designfit_tree right = designfit_kit_view(&new);
    right.part_count = 1;
    CHECK(test, !designfit_changed(&left, &right, &changes) && changes.count == 0);
    CHECK(test, !designfit_changed(&right, &left, &changes));
}

CTEST_SUITE("designfit_changed", {"a_changed_layout_names_both_ends", t_a_changed_layout_names_both_ends},
            {"the_same_tree_in_another_order_has_no_change", t_the_same_tree_in_another_order_has_no_change},
            {"a_part_keeps_its_name_at_another_place", t_a_part_keeps_its_name_at_another_place},
            {"a_new_event_and_one_that_is_gone_are_named", t_a_new_event_and_one_that_is_gone_are_named},
            {"a_part_that_came_or_went_is_named", t_a_part_that_came_or_went_is_named},
            {"128_names_have_room", t_128_names_have_room},
            {"a_tree_that_names_nothing_is_not_compared", t_a_tree_that_names_nothing_is_not_compared})

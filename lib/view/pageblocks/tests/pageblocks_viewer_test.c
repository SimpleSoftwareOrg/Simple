#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

enum { VIEWER_NAMES = 4, VIEWER_STEPS = 60, VIEWER_ALL_CLASSES = (1 << (SCREENBLOCK_CLASSES + 1)) - 2 };

static const may_need viewer_need_rows[VIEWER_NAMES] = {
    {.action = "library.loans", .kind = MAY_BASIC, .rule = MAY_ALL},
    {.action = "library.days", .kind = MAY_BASIC, .rule = MAY_ALL},
    {.action = "library.duty", .kind = MAY_BASIC, .rule = MAY_ALL},
    {.action = "library.case", .kind = MAY_BASIC, .rule = MAY_ALL},
};
static const may_need *const viewer_need_parts[] = {viewer_need_rows};
static const size_t viewer_need_counts[] = {VIEWER_NAMES};
static const char *const viewer_names[VIEWER_NAMES] = {"library.loans", "library.days", "library.duty", "library.case"};
static may_needs viewer_needs;

static blocks_kit *viewer_kit(size_t named) {
    blocks_kit *kit = blocks_kit_begin();
    viewer_needs = *kit->rules.needs;
    viewer_needs.parts = viewer_need_parts;
    viewer_needs.part_counts = viewer_need_counts;
    viewer_needs.viewer = viewer_names;
    viewer_needs.viewer_count = named;
    kit->rules.needs = &viewer_needs;
    kit->rules.viewer_classes = 1U << ROWS_CLASS_OPEN | 1U << ROWS_CLASS_STAFF;
    kit->asking.person = NULL;
    kit->asking.caller = MAY_CALLER_VIEWER;
    kit->thing = core_str_from_cstr("1");
    return kit;
}

static blocks_kit *viewer_page(void) {
    blocks_kit *kit = viewer_kit(VIEWER_NAMES);
    blocks_kit_block(kit, PART_LOANS);
    blocks_kit_block(kit, PART_TEAM);
    blocks_kit_block(kit, PART_CASE);
    blocks_kit_block(kit, PART_NIGHT);
    kit->reads[BLOCKS_DUTY].title = blocks_kit_mark;
    kit->reads[BLOCKS_CASE].title = blocks_kit_mark;
    return kit;
}

static pageblocks_turn viewer_rest(blocks_kit *kit) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    while ((turn == PAGEBLOCKS_MORE || turn == PAGEBLOCKS_WAITS) && kit->steps < BLOCKS_STEPS_MAX) turn = blocks_kit_step(kit);
    return turn;
}

static bool viewer_steps(ctest_t *test, blocks_kit *kit, uint32_t count) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    CHECK(test, blocks_kit_start(kit));
    for (uint32_t step = 0; turn != PAGEBLOCKS_DONE && turn != PAGEBLOCKS_BROKEN && step < count; step++) turn = blocks_kit_step(kit);
    return turn == PAGEBLOCKS_MORE || turn == PAGEBLOCKS_WAITS;
}

static void viewer_nothing_noted(ctest_t *test, const blocks_kit *kit) {
    CHECK_EQ_U64(test, kit->opened, 0);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 0);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_CASE].calls, 0);
    CHECK(test, !blocks_kit_leaks());
}

static void viewer_sees_only_its_own(ctest_t *test, const blocks_kit *kit) {
    viewer_nothing_noted(test, kit);
    CHECK(test, blocks_kit_says("Lantern Book") && blocks_kit_says("Winter Hours"));
    CHECK(test, blocks_kit_says("Not for this login: the duty list.") && blocks_kit_says("Not for this login: the cases."));
    CHECK(test, blocks_kit_says("Not for this login: the shelves.") && blocks_kit_says("Not for this login: the money."));
    CHECK(test, !blocks_kit_says("Linden") && !blocks_kit_says("You do not have access"));
    CHECK(test, blocks_kit_sound() && blocks_kit_clean());
}

static void t_a_look_that_leaves_a_note_is_closed_also_when_it_is_named(ctest_t *test) {
    blocks_kit *kit = viewer_page();
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    viewer_sees_only_its_own(test, kit);
}

static void t_an_answer_that_comes_later_changes_nothing_of_it(ctest_t *test) {
    blocks_kit *kit = viewer_page();
    kit->reads[BLOCKS_LOANS].later = 3;
    kit->reads[BLOCKS_DAYS].later = 5;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, kit->waits > 0);
    viewer_sees_only_its_own(test, kit);
}

static void t_a_page_that_begins_anew_at_any_step_stays_as_closed(ctest_t *test) {
    for (uint32_t last = 1; last < VIEWER_STEPS; last++) {
        blocks_kit *kit = viewer_page();
        kit->reads[BLOCKS_LOANS].later = 1;
        if (!viewer_steps(test, kit, last)) {
            CHECK(test, last > 5);
            return;
        }
        kit->store++;
        CHECK_EQ_U64(test, viewer_rest(kit), PAGEBLOCKS_DONE);
        viewer_sees_only_its_own(test, kit);
    }
    CHECK(test, false);
}

static void t_what_is_no_longer_named_is_gone_when_the_page_begins_anew(ctest_t *test) {
    blocks_kit *kit = viewer_page();
    CHECK(test, viewer_steps(test, kit, 2));
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 1);
    viewer_needs.viewer_count = 0;
    kit->store++;
    CHECK_EQ_U64(test, viewer_rest(kit), PAGEBLOCKS_DONE);
    viewer_nothing_noted(test, kit);
    CHECK(test, !blocks_kit_says("Lantern Book") && !blocks_kit_says("Winter Hours"));
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 1);
}

static void t_nothing_is_open_that_is_not_named(ctest_t *test) {
    blocks_kit *kit = viewer_kit(0);
    blocks_kit_block(kit, PART_LOANS);
    blocks_kit_block(kit, PART_TEAM);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    for (uint32_t read = 0; read < BLOCKS_READS; read++) CHECK_EQ_U64(test, kit->reads[read].calls, 0);
}

static void t_a_class_of_columns_is_closed_until_it_is_opened(ctest_t *test) {
    blocks_kit *kit = viewer_kit(VIEWER_NAMES);
    blocks_kit_block(kit, PART_WIDE);
    kit->reads[BLOCKS_LOANS].reader = blocks_kit_mark;
    blocks_kit_block(kit, PART_LOANS);
    CHECK(test, viewer_steps(test, kit, 1));
    CHECK_EQ_U64(test, blocks_kit_held()->classes_left_out, VIEWER_ALL_CLASSES & ~kit->rules.viewer_classes);
    CHECK_EQ_U64(test, viewer_rest(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Lantern Book") && !blocks_kit_leaks() && !blocks_kit_says("12.34"));
    kit->rules.viewer_classes = UINT16_MAX;
    CHECK(test, viewer_steps(test, kit, 1));
    CHECK_EQ_U64(test, blocks_kit_held()->classes_left_out, 1U << ROWS_CLASS_MONEY | 1U << ROWS_CLASS_GUEST);
    kit->rules.viewer_classes = 0;
    CHECK(test, viewer_steps(test, kit, 1));
    CHECK_EQ_U64(test, blocks_kit_held()->classes_left_out, VIEWER_ALL_CLASSES);
}

static void t_a_look_without_a_person_is_the_viewers_alone(ctest_t *test) {
    blocks_kit *kit = viewer_kit(VIEWER_NAMES);
    kit->asking.caller = 1;
    CHECK(test, !blocks_kit_start(kit));
    kit->asking.caller = MAY_CALLER_VIEWER;
    kit->asking.person = &kit->person;
    CHECK(test, !blocks_kit_start(kit));
}

CTEST_SUITE("pageblocks_viewer",
            {"a_look_that_leaves_a_note_is_closed_also_when_it_is_named", t_a_look_that_leaves_a_note_is_closed_also_when_it_is_named},
            {"an_answer_that_comes_later_changes_nothing_of_it", t_an_answer_that_comes_later_changes_nothing_of_it},
            {"a_page_that_begins_anew_at_any_step_stays_as_closed", t_a_page_that_begins_anew_at_any_step_stays_as_closed},
            {"what_is_no_longer_named_is_gone_when_the_page_begins_anew", t_what_is_no_longer_named_is_gone_when_the_page_begins_anew},
            {"nothing_is_open_that_is_not_named", t_nothing_is_open_that_is_not_named},
            {"a_class_of_columns_is_closed_until_it_is_opened", t_a_class_of_columns_is_closed_until_it_is_opened},
            {"a_look_without_a_person_is_the_viewers_alone", t_a_look_without_a_person_is_the_viewers_alone})

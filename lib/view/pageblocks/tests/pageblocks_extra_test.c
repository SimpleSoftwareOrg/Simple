#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

static const char extra_part_only[] = "Some of this could not be read just now.";

static blocks_kit *extra_page(void) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_EXTRA);
    kit->reads[BLOCKS_DUTY].title = blocks_kit_mark;
    return kit;
}

static bool extra_silent(void) {
    return !blocks_kit_leaks() && !blocks_kit_says("You do not have access") && !blocks_kit_says("Linden") && !blocks_kit_says(extra_part_only);
}

static void t_an_extra_read_the_person_may_not_do_leaves_no_trace(ctest_t *test) {
    blocks_kit *kit = extra_page();
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DAYS].calls, 1);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 0);
    CHECK(test, blocks_kit_says("Winter Hours") && extra_silent());
}

static void t_an_extra_read_the_person_may_do_is_joined(ctest_t *test) {
    blocks_kit *kit = extra_page();
    blocks_kit_give(kit, BLOCKS_SHELVES);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 1);
    CHECK(test, blocks_kit_says("Winter Hours") && blocks_kit_leaks() && !blocks_kit_says(extra_part_only));
}

static void t_an_extra_read_that_fails_is_said(ctest_t *test) {
    blocks_kit *kit = extra_page();
    blocks_kit_give(kit, BLOCKS_SHELVES);
    kit->reads[BLOCKS_DUTY].state = PAGEBLOCKS_FAILED;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Winter Hours") && !blocks_kit_leaks() && blocks_kit_says(extra_part_only));
}

static void t_an_extra_read_refused_by_its_answer_leaves_no_trace(ctest_t *test) {
    blocks_kit *kit = extra_page();
    blocks_kit_give(kit, BLOCKS_SHELVES);
    kit->reads[BLOCKS_DUTY].state = PAGEBLOCKS_DENIED;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 1);
    CHECK(test, blocks_kit_says("Winter Hours") && extra_silent());
}

static void t_an_extra_read_never_stands_without_the_first(ctest_t *test) {
    blocks_kit *kit = extra_page();
    blocks_kit_give(kit, BLOCKS_SHELVES);
    kit->reads[BLOCKS_DAYS].state = PAGEBLOCKS_DENIED;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 0);
    CHECK(test, !blocks_kit_leaks() && blocks_kit_says("You do not have access to all things."));
}

static void t_an_empty_first_read_alone_is_nothing(ctest_t *test) {
    blocks_kit *kit = extra_page();
    kit->reads[BLOCKS_DAYS].count = 0;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Nothing.") && extra_silent());
}

static void t_the_line_of_a_folded_block_does_not_hang_on_the_extra_read(ctest_t *test) {
    blocks_kit *kit = extra_page();
    kit->blocks[0].folded = true;
    kit->blocks[0].line = core_str_from_cstr("One day");
    kit->blocks[0].open = core_str_from_cstr("/loans");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("One day") && extra_silent());
}

CTEST_SUITE("pageblocks_extra", {"an_extra_read_the_person_may_not_do_leaves_no_trace", t_an_extra_read_the_person_may_not_do_leaves_no_trace},
            {"an_extra_read_the_person_may_do_is_joined", t_an_extra_read_the_person_may_do_is_joined},
            {"an_extra_read_that_fails_is_said", t_an_extra_read_that_fails_is_said},
            {"an_extra_read_refused_by_its_answer_leaves_no_trace", t_an_extra_read_refused_by_its_answer_leaves_no_trace},
            {"an_extra_read_never_stands_without_the_first", t_an_extra_read_never_stands_without_the_first},
            {"an_empty_first_read_alone_is_nothing", t_an_empty_first_read_alone_is_nothing},
            {"the_line_of_a_folded_block_does_not_hang_on_the_extra_read", t_the_line_of_a_folded_block_does_not_hang_on_the_extra_read})

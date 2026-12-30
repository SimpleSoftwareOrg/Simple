#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"
#include "lib/view/screenframe/tests/screenframe_kit.h"

static blocks_kit *four_blocks(void) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_NEXT);
    blocks_kit_block(kit, PART_LOANS);
    blocks_kit_block(kit, PART_TEAM);
    blocks_kit_block(kit, PART_ALL);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    blocks_kit_give(kit, BLOCKS_MONEY);
    blocks_kit_give(kit, BLOCKS_READERS);
    return kit;
}

static void t_every_part_of_the_kit_binds(ctest_t *test) {
    const blocks_kit *kit = blocks_kit_begin();
    for (uint32_t part = 0; part < PART_COUNT; part++) CHECK(test, kit->bounds[part].part != NULL);
}

static void t_a_page_of_several_blocks_holds_the_rows_of_all(ctest_t *test) {
    blocks_kit *kit = four_blocks();
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_sound());
    CHECK(test, blocks_kit_says("Fri 26 Dec\"") && blocks_kit_says("\"fee\":\"12.34\u00a0\u20ac\""));
    CHECK(test, blocks_kit_says("Fern") && blocks_kit_says("Winter Hours"));
    CHECK(test, blocks_kit_says("b1") && blocks_kit_says("b4"));
    CHECK(test, !blocks_kit_leaks());
    CHECK(test, blocks_kit_clean());
}

static void t_a_turn_does_one_thing(ctest_t *test) {
    blocks_kit *kit = four_blocks();
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->steps, 12);
    CHECK_EQ_U64(test, kit->most_calls, 1);
}

static void t_the_same_question_is_asked_once(ctest_t *test) {
    blocks_kit *kit = four_blocks();
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 1);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DAYS].calls, 1);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 1);
    CHECK_EQ_STR(test, kit->reads[BLOCKS_LOANS].asked, "{}");
}

static void t_the_same_read_with_other_arguments_is_asked_again(ctest_t *test) {
    blocks_kit *kit = four_blocks();
    blocks_kit_block(kit, PART_NIGHT);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 2);
    CHECK_EQ_STR(test, kit->reads[BLOCKS_LOANS].asked, "{\"brand\":2,\"night\":\"2025-12-26\"}");
}

static void t_a_value_of_the_page_that_is_not_there_fails_its_block_only(ctest_t *test) {
    blocks_kit *kit = four_blocks();
    blocks_kit_block(kit, PART_NIGHT);
    kit->silent = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 1);
    CHECK_EQ_U64(test, blocks_kit_count("The loans could not be read just now. Load the page again."), 1);
    kit->silent = false;
    kit->value.value = (core_str_t){0};
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, kit->reads[BLOCKS_LOANS].asked, "{\"brand\":2}");
    kit->value.value = core_str_from_cstr("2025-12-262025-12-262025-12-262025-12-262025-12-262025-12-2600002");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, blocks_kit_count("The loans could not be read just now. Load the page again."), 1);
}

static void t_a_block_that_fails_leaves_its_neighbours(ctest_t *test) {
    blocks_kit *kit = four_blocks();
    kit->reads[BLOCKS_LOANS].state = PAGEBLOCKS_FAILED;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("The loans could not be read just now.") && blocks_kit_says("The next loan could not be read just now."));
    CHECK(test, blocks_kit_says("Fern") && !blocks_kit_says("Lantern Book"));
    kit->reads[BLOCKS_LOANS].state = PAGEBLOCKS_READ;
    kit->reads[BLOCKS_LOANS].torn = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("The loans could not be read just now.") && blocks_kit_says("Fern"));
}

static void t_a_block_that_is_no_block_of_the_program_is_a_line(ctest_t *test) {
    blocks_kit *kit = four_blocks();
    kit->blocks[1].bound = NULL;
    kit->bounds[PART_TEAM].part = NULL;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, blocks_kit_count("could not be shown just now. Load the page again."), 2);
    CHECK(test, blocks_kit_says("Lantern Book") && blocks_kit_says("Fern"));
}

static void t_an_empty_block_says_so(ctest_t *test) {
    blocks_kit *kit = four_blocks();
    kit->reads[BLOCKS_LOANS].count = 0;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("No loans."));
    kit->reads[BLOCKS_LOANS].rest = 3;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("No loans.") && blocks_kit_says("The loans could not be read just now."));
}

static void t_a_folded_block_is_not_read(ctest_t *test) {
    blocks_kit *kit = four_blocks();
    for (uint32_t index = 0; index < kit->block_count; index++) {
        kit->blocks[index].folded = true;
        kit->blocks[index].line = core_str_from_cstr("Three things");
        kit->blocks[index].open = core_str_from_cstr("/loans");
    }
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->steps, 6);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls + kit->reads[BLOCKS_DAYS].calls + kit->reads[BLOCKS_DUTY].calls, 0);
    CHECK_EQ_U64(test, blocks_kit_count("Three things"), 4);
}

static void t_signs_that_no_font_has_are_named_once(ctest_t *test) {
    blocks_kit *kit = four_blocks();
    screenframe_letters letters = screenframe_kit_letters("regular");
    kit->rules.letters = &letters;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("Some signs cannot be shown here."));
    kit->reads[BLOCKS_LOANS].title = "Lantern \U0001f389\U0001f389 Book";
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, blocks_kit_count("Some signs cannot be shown here."), 1);
    CHECK(test, blocks_kit_says("Lantern ? Book") && !blocks_kit_says("\U0001f389"));
}

CTEST_SUITE("pageblocks", {"every_part_of_the_kit_binds", t_every_part_of_the_kit_binds},
            {"a_page_of_several_blocks_holds_the_rows_of_all", t_a_page_of_several_blocks_holds_the_rows_of_all},
            {"a_turn_does_one_thing", t_a_turn_does_one_thing},
            {"the_same_question_is_asked_once", t_the_same_question_is_asked_once},
            {"the_same_read_with_other_arguments_is_asked_again", t_the_same_read_with_other_arguments_is_asked_again},
            {"a_value_of_the_page_that_is_not_there_fails_its_block_only", t_a_value_of_the_page_that_is_not_there_fails_its_block_only},
            {"a_block_that_fails_leaves_its_neighbours", t_a_block_that_fails_leaves_its_neighbours},
            {"a_block_that_is_no_block_of_the_program_is_a_line", t_a_block_that_is_no_block_of_the_program_is_a_line},
            {"an_empty_block_says_so", t_an_empty_block_says_so}, {"a_folded_block_is_not_read", t_a_folded_block_is_not_read},
            {"signs_that_no_font_has_are_named_once", t_signs_that_no_font_has_are_named_once})

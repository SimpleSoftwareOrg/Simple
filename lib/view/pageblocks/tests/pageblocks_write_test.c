#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

enum { WRITE_TEST_ARENA = 164000, WRITE_TEST_ROWS = 40, WRITE_TEST_REPEAT = 40 };

static void t_block_falls_back_to_line_when_arena_is_tight(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_LOANS);
    kit->reads[BLOCKS_LOANS].count = WRITE_TEST_ROWS;
    kit->reads[BLOCKS_LOANS].title = "abcdefghi ";
    kit->reads[BLOCKS_LOANS].title_repeat = WRITE_TEST_REPEAT;
    kit->arena = WRITE_TEST_ARENA;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("could not be shown just now. Load the page again."));
    CHECK(test, !blocks_kit_says("abcdefghi "));
    CHECK(test, blocks_kit_sound());
}

CTEST_SUITE("pageblocks_write", {"block_falls_back_to_line_when_arena_is_tight", t_block_falls_back_to_line_when_arena_is_tight})

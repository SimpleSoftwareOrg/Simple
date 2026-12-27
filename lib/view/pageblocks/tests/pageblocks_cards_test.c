#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

static blocks_kit *cards_page(void) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_LOANS);
    blocks_kit_block(kit, PART_TEAM);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    return kit;
}

static void t_the_word_card_comes_through_to_the_page(ctest_t *test) {
    blocks_kit *kit = cards_page();
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("\"Card\",\"child\":\"_b1__in\""));
    kit = cards_page();
    kit->blocks[0].card = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"id\":\"_b1\",\"component\":\"Card\",\"child\":\"_b1__in\""));
    CHECK(test, !blocks_kit_says("_b2__rule"));
}

CTEST_SUITE("pageblocks_cards", {"the_word_card_comes_through_to_the_page", t_the_word_card_comes_through_to_the_page})

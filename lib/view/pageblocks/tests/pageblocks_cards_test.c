#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

enum { CARDS_WIDE = 1200 };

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

static blocks_kit *cards_beside(uint32_t wide) {
    blocks_kit *kit = cards_page();
    kit->blocks[1].beside = true;
    kit->ask.wide = wide;
    return kit;
}

static void t_two_columns_from_1200_and_not_at_1199(ctest_t *test) {
    blocks_kit *kit = cards_beside(CARDS_WIDE);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"_pair__side\",\"component\":\"Column\",\"weight\":1,\"children\":[\"_b2\"]"));
    CHECK(test, blocks_kit_says("\"_pair__main\",\"component\":\"Column\",\"weight\":1,\"children\":[\"_b1\"]"));
    CHECK(test, !blocks_kit_says("_b2__rule"));
    kit = cards_beside(CARDS_WIDE - 1);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("_pair") && blocks_kit_says("_b2__rule"));
}

static void t_without_the_block_beside_there_is_one_column(ctest_t *test) {
    blocks_kit *kit = cards_beside(CARDS_WIDE);
    kit->block_count = 1;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("_pair"));
}

static void t_the_word_leads_comes_through_to_the_page(ctest_t *test) {
    blocks_kit *kit = cards_page();
    kit->blocks[0].card = true;
    kit->blocks[0].leads[0] = core_str_from_cstr("loan waits");
    kit->blocks[0].leads[1] = core_str_from_cstr("loans wait");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"_b1__lead\""));
    CHECK(test, blocks_kit_says("\"_tone\":\"warning\""));
    CHECK(test, blocks_kit_says("loans wait") || blocks_kit_says("loan waits"));
}

CTEST_SUITE("pageblocks_cards", {"the_word_card_comes_through_to_the_page", t_the_word_card_comes_through_to_the_page},
            {"the_word_leads_comes_through_to_the_page", t_the_word_leads_comes_through_to_the_page},
            {"two_columns_from_1200_and_not_at_1199", t_two_columns_from_1200_and_not_at_1199},
            {"without_the_block_beside_there_is_one_column", t_without_the_block_beside_there_is_one_column})

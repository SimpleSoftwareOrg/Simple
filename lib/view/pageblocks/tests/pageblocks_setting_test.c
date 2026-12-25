#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

static blocks_kit *setting_page(uint32_t part) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, part);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    blocks_kit_give(kit, BLOCKS_MONEY);
    blocks_kit_give(kit, BLOCKS_READERS);
    return kit;
}

static void setting_value(pageblocks_block *block, const char *name, const char *value) {
    block->values[block->value_count] = (pageblocks_value){.name = core_str_from_cstr(name), .value = core_str_from_cstr(value)};
    block->value_count++;
}

static bool setting_asked(const blocks_kit *kit, const char *asked) {
    return kit->reads[BLOCKS_LOANS].calls > 0 && strcmp(kit->reads[BLOCKS_LOANS].asked, asked) == 0;
}

static void t_a_block_asks_with_its_own_value(ctest_t *test) {
    blocks_kit *kit = setting_page(PART_SET);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, setting_asked(kit, "{\"brand\":3,\"night\":\"2025-12-26\"}"));
    setting_value(&kit->blocks[0], "many", "9");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, setting_asked(kit, "{\"brand\":9,\"night\":\"2025-12-26\"}"));
}

static void t_a_copy_of_a_block_has_values_of_its_own(ctest_t *test) {
    blocks_kit *kit = setting_page(PART_SET);
    blocks_kit_block(kit, PART_SET);
    setting_value(&kit->blocks[0], "many", "4");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 2);
    CHECK(test, setting_asked(kit, "{\"brand\":3,\"night\":\"2025-12-26\"}"));
    kit = setting_page(PART_SET);
    blocks_kit_block(kit, PART_SET);
    setting_value(&kit->blocks[1], "many", "5");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, setting_asked(kit, "{\"brand\":5,\"night\":\"2025-12-26\"}"));
}

static void t_a_value_the_setting_does_not_take_is_the_standard(ctest_t *test) {
    static const char *const values[] = {"0", "10", "-1", "09", "", "9 ", "9\"}", "x", "99999999999999999999", "4,\"brand\":4"};
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        blocks_kit *kit = setting_page(PART_SET);
        setting_value(&kit->blocks[0], "many", values[index]);
        CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
        CHECK(test, setting_asked(kit, "{\"brand\":3,\"night\":\"2025-12-26\"}") && blocks_kit_says("Lantern Book"));
    }
}

static void t_a_value_no_setting_has_is_not_looked_at(ctest_t *test) {
    blocks_kit *kit = setting_page(PART_SET);
    setting_value(&kit->blocks[0], "night", "2025-12-31");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, setting_asked(kit, "{\"brand\":3,\"night\":\"2025-12-26\"}"));
}

static void t_a_value_of_the_page_comes_after_the_one_of_the_block(ctest_t *test) {
    blocks_kit *kit = setting_page(PART_SET);
    kit->second = (pageblocks_value){.name = core_str_from_cstr("many"), .value = core_str_from_cstr("7")};
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, setting_asked(kit, "{\"brand\":7,\"night\":\"2025-12-26\"}"));
    setting_value(&kit->blocks[0], "many", "6");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, setting_asked(kit, "{\"brand\":6,\"night\":\"2025-12-26\"}"));
    kit->blocks[0].value_count = 0;
    kit->second.value = core_str_from_cstr("12");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, setting_asked(kit, "{\"brand\":3,\"night\":\"2025-12-26\"}"));
}

static void t_a_block_has_8_values_at_most(ctest_t *test) {
    blocks_kit *kit = setting_page(PART_SET);
    kit->blocks[0].value_count = 8;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    kit->blocks[0].value_count = 9;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_BROKEN);
}

static void t_a_joined_block_hands_values_to_its_reads(ctest_t *test) {
    blocks_kit *kit = setting_page(PART_GIVEN);
    setting_value(&kit->blocks[0], "many", "4");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, setting_asked(kit, "{\"brand\":4,\"night\":\"2025-12-26\"}"));
    CHECK_EQ_STR(test, kit->reads[BLOCKS_DAYS].asked, "{}");
    CHECK(test, blocks_kit_says("Lantern Book") && blocks_kit_says("Winter Hours"));
}

static void t_a_joined_block_without_a_right_value_says_so(ctest_t *test) {
    static const char *const nights[] = {"2025-02-30", "tomorrow", "2025-12", "2025-12-26 "};
    for (size_t index = 0; index < sizeof nights / sizeof nights[0]; index++) {
        blocks_kit *kit = setting_page(PART_GIVEN);
        kit->value.value = core_str_from_cstr(nights[index]);
        CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
        CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 0);
        CHECK(test, blocks_kit_says("Winter Hours") && blocks_kit_says("Some of this could not be read just now. Load the page again."));
    }
    blocks_kit *kit = setting_page(PART_GIVEN);
    kit->silent = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 0);
    CHECK(test, blocks_kit_says("Winter Hours") && blocks_kit_says("Some of this could not be read just now. Load the page again."));
}

static void t_a_value_of_a_joined_block_needs_its_right(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_GIVEN);
    blocks_kit_give(kit, BLOCKS_MONEY);
    blocks_kit_give(kit, BLOCKS_READERS);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls + kit->reads[BLOCKS_DAYS].calls, 0);
    CHECK(test, !blocks_kit_says("Lantern Book") && !blocks_kit_says("Winter Hours") && blocks_kit_says("do not have access"));
}

static void setting_link(blocks_kit *kit, const char *name, const char *address) {
    kit->links[kit->link_count] = (blockpage_link){.name = core_str_from_cstr(name), .address = core_str_from_cstr(address)};
    kit->link_count++;
}

static void t_a_link_outside_opens_the_address_of_the_page(ctest_t *test) {
    blocks_kit *kit = setting_page(PART_LINKS);
    setting_link(kit, "keys", "https://keys.example.org/a?b=1");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"action\":{\"functionCall\":{\"@call\":\"openUrl\",\"args\":{\"url\":\"https://keys.example.org/a?b=1\"}}}"));
    CHECK(test, blocks_kit_says("Open the keys") && !blocks_kit_says("Open the door list") && !blocks_kit_says("link:"));
}

static void t_a_page_has_8_links_at_most(ctest_t *test) {
    blocks_kit *kit = setting_page(PART_LINKS);
    for (uint32_t index = 0; index < 7; index++) setting_link(kit, "other", "https://other.example.org");
    setting_link(kit, "keys", "https://keys.example.org");
    setting_link(kit, "staff", "https://staff.example.org");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Open the keys") && !blocks_kit_says("Open the door list"));
}

CTEST_SUITE("pageblocks_setting", {"a_block_asks_with_its_own_value", t_a_block_asks_with_its_own_value},
            {"a_copy_of_a_block_has_values_of_its_own", t_a_copy_of_a_block_has_values_of_its_own},
            {"a_value_the_setting_does_not_take_is_the_standard", t_a_value_the_setting_does_not_take_is_the_standard},
            {"a_value_no_setting_has_is_not_looked_at", t_a_value_no_setting_has_is_not_looked_at},
            {"a_value_of_the_page_comes_after_the_one_of_the_block", t_a_value_of_the_page_comes_after_the_one_of_the_block},
            {"a_block_has_8_values_at_most", t_a_block_has_8_values_at_most},
            {"a_joined_block_hands_values_to_its_reads", t_a_joined_block_hands_values_to_its_reads},
            {"a_joined_block_without_a_right_value_says_so", t_a_joined_block_without_a_right_value_says_so},
            {"a_value_of_a_joined_block_needs_its_right", t_a_value_of_a_joined_block_needs_its_right},
            {"a_link_outside_opens_the_address_of_the_page", t_a_link_outside_opens_the_address_of_the_page},
            {"a_page_has_8_links_at_most", t_a_page_has_8_links_at_most})

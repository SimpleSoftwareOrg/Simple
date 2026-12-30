#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"

enum { RULE_SUM_BYTES = 8, RULE_ALL_SHOWN = BLOCKPAGE_KIT_BLOCKS };

static blockpage_kit *rule_kit(uint32_t quiet, uint32_t empty) {
    blockpage_kit *kit = blockpage_kit_begin(3);
    for (uint32_t index = 0; index < 3; index++) kit->blocks[index].quiet = (quiet >> index & 1) == 1;
    kit->changed = empty;
    kit->rows.state = empty == RULE_ALL_SHOWN ? SCREENFRAME_ROWS : SCREENFRAME_NONE;
    return kit;
}

static const char *rule_sum(uint32_t quiet, uint32_t empty) {
    static char words[RULE_SUM_BYTES * 2 + 1];
    uint8_t sum[SHA256_BYTES];
    blockpage_kit *kit = rule_kit(quiet, empty);
    if (!blockpage_kit_write(kit) || !sha256_of(kit->lines, strlen(kit->lines), sum)) return "not written";
    for (size_t index = 0; index < RULE_SUM_BYTES; index++) (void)snprintf(words + index * 2, 3, "%02x", sum[index]);
    return words;
}

static void t_a_first_block_that_stands_and_all_shown(ctest_t *test) { CHECK_EQ_STR(test, rule_sum(0, RULE_ALL_SHOWN), "2298e145c82769f4"); }

static void t_a_first_block_that_stands_and_all_empty(ctest_t *test) { CHECK_EQ_STR(test, rule_sum(0, 0), "977435ad0c5baa17"); }

static void t_a_quiet_second_block_and_all_shown(ctest_t *test) { CHECK_EQ_STR(test, rule_sum(2, RULE_ALL_SHOWN), "716d96909a007b27"); }

static void t_a_quiet_second_block_and_the_first_shown(ctest_t *test) { CHECK_EQ_STR(test, rule_sum(2, 1), "5e1973b90e117294"); }

static void t_two_quiet_blocks_and_the_second_shown(ctest_t *test) { CHECK_EQ_STR(test, rule_sum(6, 2), "f4dbe04cffee3546"); }

static void t_a_quiet_first_block_and_all_shown(ctest_t *test) { CHECK_EQ_STR(test, rule_sum(1, RULE_ALL_SHOWN), "d600a715138f7ddd"); }

static void t_a_quiet_first_block_and_all_empty(ctest_t *test) { CHECK_EQ_STR(test, rule_sum(1, 0), "bf40cf7fbe4334cd"); }

static bool rule_lines(const blockpage_kit *kit, const char *path, size_t wanted) {
    const json_value_t *lines = blockpage_kit_at(kit, path);
    return json_type(lines) == JSON_ARRAY && json_len(lines) == wanted;
}

static void t_a_line_comes_and_goes_and_the_page_stays(ctest_t *test) {
    blockpage_kit *kit = rule_kit(1, RULE_ALL_SHOWN);
    CHECK(test, blockpage_kit_write(kit) && rule_lines(kit, "b2/_rule", 1));
    const char *stamp = blockpage_kit_stamp();
    CHECK(test, blockpage_kit_part(kit, "_b1__rule") == NULL && blockpage_kit_at(kit, "b1/_rule") == NULL);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "");
    kit = rule_kit(1, 0);
    CHECK(test, blockpage_kit_write(kit) && rule_lines(kit, "b2/_rule", 0));
    CHECK_EQ_STR(test, blockpage_kit_stamp(), stamp);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "Nothing now: Coming nights.");
    CHECK(test, blockpage_kit_part(kit, "_b3__ruled") == NULL && blockpage_kit_at(kit, "b3/_rule") == NULL);
}

static void t_behind_two_quiet_blocks_one_that_is_shown_is_enough(ctest_t *test) {
    blockpage_kit *kit = rule_kit(3, 0);
    CHECK(test, blockpage_kit_write(kit) && rule_lines(kit, "b2/_rule", 0) && rule_lines(kit, "b3/_rule", 1));
    kit = rule_kit(3, 1);
    CHECK(test, blockpage_kit_write(kit) && rule_lines(kit, "b2/_rule", 1) && rule_lines(kit, "b3/_rule", 1));
}

static void t_a_quiet_block_that_failed_or_is_denied_is_shown(ctest_t *test) {
    blockpage_kit *kit = rule_kit(1, 0);
    kit->rows.state = SCREENFRAME_FAILED;
    CHECK(test, blockpage_kit_write(kit) && rule_lines(kit, "b2/_rule", 1));
    kit = rule_kit(1, 0);
    kit->denied = 1;
    CHECK(test, blockpage_kit_write(kit) && rule_lines(kit, "b2/_rule", 1));
}

static void t_a_folded_block_has_the_same_line(ctest_t *test) {
    blockpage_kit *kit = rule_kit(1, 0);
    kit->blocks[1].folded = true;
    kit->blocks[1].line = core_str_from_cstr("2 of 4 done");
    CHECK(test, blockpage_kit_write(kit) && rule_lines(kit, "b2/_rule", 0));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b2"), "_b2__rule _b2__line");
    kit->blocks[0].folded = true;
    kit->blocks[0].line = core_str_from_cstr("Nothing");
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_at(kit, "b2/_rule") == NULL && blockpage_kit_part(kit, "_b2__ruled") == NULL);
}

CTEST_SUITE("blockpage_rule",
            {"a_first_block_that_stands_and_all_shown", t_a_first_block_that_stands_and_all_shown},
            {"a_first_block_that_stands_and_all_empty", t_a_first_block_that_stands_and_all_empty},
            {"a_quiet_second_block_and_all_shown", t_a_quiet_second_block_and_all_shown},
            {"a_quiet_second_block_and_the_first_shown", t_a_quiet_second_block_and_the_first_shown},
            {"two_quiet_blocks_and_the_second_shown", t_two_quiet_blocks_and_the_second_shown},
            {"a_quiet_first_block_and_all_shown", t_a_quiet_first_block_and_all_shown},
            {"a_quiet_first_block_and_all_empty", t_a_quiet_first_block_and_all_empty},
            {"a_line_comes_and_goes_and_the_page_stays", t_a_line_comes_and_goes_and_the_page_stays},
            {"behind_two_quiet_blocks_one_that_is_shown_is_enough", t_behind_two_quiet_blocks_one_that_is_shown_is_enough},
            {"a_quiet_block_that_failed_or_is_denied_is_shown", t_a_quiet_block_that_failed_or_is_denied_is_shown},
            {"a_folded_block_has_the_same_line", t_a_folded_block_has_the_same_line})

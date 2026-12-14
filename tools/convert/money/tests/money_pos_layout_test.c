#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/convert/money/old/old_pos.h"

static void t_pos_kinds_match_the_old(ctest_t *test) {
    static const uint16_t OLD[OLD_POS_FACTS] = {
        OLD_POS_ITEM_SET, OLD_POS_ITEM_NAMED, OLD_POS_ITEM_GONE, OLD_POS_ITEM_DROPPED, OLD_POS_GROUP_SET,
        OLD_POS_GROUP_DROPPED, OLD_POS_CHANGE_SET, OLD_POS_CHANGE_NAMED, OLD_POS_CHANGE_APPLIED, OLD_POS_CHANGE_FAILED,
        OLD_POS_REJECTED, OLD_POS_CATEGORY_SET, OLD_POS_CATEGORY_GONE, OLD_POS_CATEGORY_CHANGE_SET,
        OLD_POS_CATEGORY_APPLIED, OLD_POS_CATEGORY_FAILED, OLD_POS_CATEGORY_DROPPED};
    static const uint16_t CLUB[OLD_POS_FACTS] = {1856, 1857, 1858, 1859, 1860, 1861, 1862, 1863, 1864, 1865, 1866, 1867, 1868, 1869, 1870, 1871, 1872};
    for (uint32_t index = 0; index < OLD_POS_FACTS; index++) CHECK_EQ_U64(test, OLD[index], CLUB[index]);
    CHECK_EQ_U64(test, OLD_POS_PUT_ITEM, 1792);
    CHECK_EQ_U64(test, OLD_POS_REQUEST_CATEGORY_DISCARD, 1807);
}

static void t_pos_item_and_group_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_pos_item_set_t), 64);
    CHECK_EQ_U64(test, offsetof(old_pos_item_set_t, price_cents), 8);
    CHECK_EQ_U64(test, offsetof(old_pos_item_set_t, groups), 20);
    CHECK_EQ_U64(test, offsetof(old_pos_item_set_t, n_groups), 36);
    CHECK_EQ_U64(test, offsetof(old_pos_item_set_t, inv), 40);
    CHECK_EQ_U64(test, offsetof(old_pos_item_set_t, reserved), 60);
    CHECK_EQ_U64(test, sizeof(old_pos_item_named_t), 64);
    CHECK_EQ_U64(test, offsetof(old_pos_item_named_t, name), 8);
    CHECK_EQ_U64(test, sizeof(old_pos_group_t), 64);
    CHECK_EQ_U64(test, offsetof(old_pos_group_t, name), 8);
    CHECK_EQ_U64(test, sizeof(old_pos_key_t), 8);
    CHECK_EQ_U64(test, sizeof(old_pos_group_id_t), 8);
    CHECK_EQ_U64(test, sizeof(old_pos_failure_t), 72);
    CHECK_EQ_U64(test, offsetof(old_pos_failure_t, reason), 8);
}

static void t_pos_change_and_category_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_pos_change_set_t), 32);
    CHECK_EQ_U64(test, offsetof(old_pos_change_set_t, price_cents), 12);
    CHECK_EQ_U64(test, offsetof(old_pos_change_set_t, kind), 28);
    CHECK_EQ_U64(test, sizeof(old_pos_change_named_t), 64);
    CHECK_EQ_U64(test, sizeof(old_pos_change_applied_t), 24);
    CHECK_EQ_U64(test, offsetof(old_pos_change_applied_t, outcome), 16);
    CHECK_EQ_U64(test, sizeof(old_pos_rejected_t), 24);
    CHECK_EQ_U64(test, offsetof(old_pos_rejected_t, key), 4);
    CHECK_EQ_U64(test, offsetof(old_pos_rejected_t, reserved2), 20);
    CHECK_EQ_U64(test, sizeof(old_pos_category_set_t), 68);
    CHECK_EQ_U64(test, offsetof(old_pos_category_set_t, stand_name), 16);
    CHECK_EQ_U64(test, sizeof(old_pos_category_change_set_t), 72);
    CHECK_EQ_U64(test, offsetof(old_pos_category_change_set_t, name), 16);
    CHECK_EQ_U64(test, sizeof(old_pos_category_applied_t), 24);
    CHECK_EQ_U64(test, offsetof(old_pos_category_applied_t, outcome), 16);
}

CTEST_SUITE("money_convert_pos_layout", {"pos_kinds_match_the_old", t_pos_kinds_match_the_old},
            {"pos_item_and_group_layouts_match_the_old", t_pos_item_and_group_layouts_match_the_old},
            {"pos_change_and_category_layouts_match_the_old", t_pos_change_and_category_layouts_match_the_old})

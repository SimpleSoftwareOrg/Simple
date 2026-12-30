#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"
#include "lib/ds/slotindex/slotindex.h"

enum { CAUSE = 77, NUMBER = 12, PROJECT = 3, WORDS = 20455, FILL = 0x5A, OTHER_TABLE = 2, UNKNOWN = 99, CAUSE_KIND = 255, VERSION_KIND = 254, LEVEL_BY = 253 };

static itembook_item g_items[6];
static itembook_item g_wanted;

static void refused(ctest_t *test, itembook_rc answer, itembook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, itembook_kit_unchanged());
}

static itembook_answer enter_cause(uint64_t seq, uint64_t parent, uint64_t cause) {
    return itembook_kit_enter_cause(seq, parent, &(itembook_cause){.number = cause});
}

static void enter_private(uint64_t seq, uint64_t parent) {
    itembook_item item = itembook_kit_item(seq, parent);
    item.sight = ITEMBOOK_PRIVATE;
    (void)itembook_kit_enter(&item);
}

static itembook_item full_item(void) {
    itembook_item item = itembook_kit_item(9, 4);
    item.key = (itembook_key){.seq = 9, .cluster = 1, .epoch = 2};
    item.points_back = (itembook_key){.seq = 3, .cluster = 1, .epoch = 1};
    item.cause = CAUSE;
    item.words_length = WORDS;
    item.number = NUMBER;
    item.project = PROJECT;
    item.kind = ITEMBOOK_FAILED_TEST;
    item.origin = ITEMBOOK_FOREIGN;
    item.table = OTHER_TABLE;
    item.cause_kind = CAUSE_KIND;
    item.version_kind = VERSION_KIND;
    item.level_by = LEVEL_BY;
    item.part = UINT64_MAX;
    item.version = UINT64_MAX - 1u;
    item.asked_us = INT64_MAX;
    item.stages = UINT64_MAX - 2u;
    memset(item.words_hash, FILL, sizeof item.words_hash);
    memset(item.title, 'x', sizeof item.title);
    item.title_length = ITEMBOOK_TITLE_BYTES;
    return item;
}

static void t_an_item_keeps_all_that_was_said(ctest_t *test) {
    const itembook *book = itembook_kit_begin(KIT_FEW);
    itembook_item item = full_item();
    const itembook_row *row;
    (void)itembook_kit_open(4, 0);
    CHECK_EQ_U64(test, itembook_kit_enter(&item).rc, ITEMBOOK_APPLIED);
    row = itembook_find(book, &item.key);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_MEM(test, &row->item, sizeof row->item, &item, sizeof item);
    CHECK_EQ_U64(test, row->how, ITEMBOOK_OPEN);
    CHECK_EQ_U64(test, itembook_kit_row(4)->children, 1);
    CHECK_EQ_U64(test, itembook_kit_row(4)->below, 1);
}

static void t_keys_differ_in_each_of_three_parts(ctest_t *test) {
    const itembook *book = itembook_kit_begin(KIT_FEW);
    itembook_key cluster = {.seq = 9, .cluster = 1};
    itembook_key epoch = {.seq = 9, .epoch = 1};
    CHECK_EQ_U64(test, itembook_kit_open(9, 0), ITEMBOOK_APPLIED);
    CHECK(test, itembook_find(book, &cluster) == NULL && itembook_find(book, &epoch) == NULL);
    g_items[0] = itembook_kit_row(9)->item;
    g_items[0].key = cluster;
    CHECK_EQ_U64(test, itembook_kit_enter(&g_items[0]).rc, ITEMBOOK_APPLIED);
    g_items[0].key = epoch;
    CHECK_EQ_U64(test, itembook_kit_enter(&g_items[0]).rc, ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_state_open(), 3);
}

static uint32_t bucket_of(const void *value, uint32_t size) {
    unsigned char bytes[sizeof(itembook_key)] = {0};
    memcpy(bytes, value, size);
    return slotindex_of_bytes(bytes, size);
}

static uint64_t cause_in_bucket(uint32_t bucket, uint64_t above) {
    uint64_t cause = above + 1u;
    while (bucket_of(&cause, sizeof cause) != bucket) cause++;
    return cause;
}

static void t_keys_in_one_bucket_are_told_apart(ctest_t *test) {
    const itembook *book = itembook_kit_begin(KIT_FEW);
    itembook_key first = itembook_kit_key(9);
    itembook_key others[3] = {{.seq = 9, .cluster = 1}, {.seq = 9, .epoch = 1}, {.seq = 10}};
    uint32_t bucket = bucket_of(&first, sizeof first);
    while (bucket_of(&others[0], sizeof first) != bucket) others[0].cluster++;
    while (bucket_of(&others[1], sizeof first) != bucket) others[1].epoch++;
    while (bucket_of(&others[2], sizeof first) != bucket) others[2].seq++;
    (void)itembook_kit_open(9, 0);
    for (uint32_t index = 0; index < 3; index++) CHECK(test, itembook_find(book, &others[index]) == NULL);
}

static void t_a_key_and_two_causes_share_one_bucket(ctest_t *test) {
    itembook_key key = itembook_kit_key(9);
    uint64_t cause = cause_in_bucket(bucket_of(&key, sizeof key), 0);
    uint64_t second = cause_in_bucket(bucket_of(&key, sizeof key), cause);
    (void)itembook_kit_begin(KIT_FEW);
    CHECK_EQ_U64(test, enter_cause(1, 0, cause).rc, ITEMBOOK_APPLIED);
    CHECK(test, itembook_kit_row(9) == NULL);
    CHECK_EQ_U64(test, itembook_kit_open(9, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, enter_cause(2, 0, second).rc, ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, enter_cause(3, 0, cause).there.seq, 1);
    CHECK_EQ_U64(test, enter_cause(3, 0, second).there.seq, 2);
}

static void t_a_title_of_201_bytes_is_refused(ctest_t *test) {
    itembook_item item = full_item();
    (void)itembook_kit_begin(KIT_FEW);
    item.parent = itembook_kit_key(0);
    item.title_length = ITEMBOOK_TITLE_BYTES + 1;
    itembook_kit_remember();
    refused(test, itembook_kit_enter(&item).rc, ITEMBOOK_TITLE_TOO_LONG);
}

static void t_bytes_without_a_meaning_are_not_kept(ctest_t *test) {
    g_items[0] = itembook_kit_item(9, 0);
    g_wanted = g_items[0];
    (void)itembook_kit_begin(KIT_FEW);
    memset(g_items[0].title, 'x', sizeof g_items[0].title);
    g_items[0].reserved = FILL;
    g_items[0].title_length = 2;
    g_wanted.title_length = 2;
    memset(g_wanted.title, 'x', 2);
    CHECK_EQ_U64(test, itembook_kit_enter(&g_items[0]).rc, ITEMBOOK_APPLIED);
    CHECK_EQ_MEM(test, &itembook_kit_row(9)->item, sizeof g_wanted, &g_wanted, sizeof g_wanted);
}

static void t_unknown_values_are_refused(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    for (uint32_t index = 0; index < 6; index++) g_items[index] = itembook_kit_item(1, 0);
    g_items[0].kind = (itembook_kind)0;
    g_items[1].kind = (itembook_kind)(ITEMBOOK_FAILED_TEST + 1);
    g_items[2].origin = (itembook_origin)0;
    g_items[3].origin = (itembook_origin)(ITEMBOOK_FOREIGN + 1);
    g_items[4].sight = (itembook_sight)(ITEMBOOK_PUBLIC + 1);
    g_items[5].key.seq = 0;
    itembook_kit_remember();
    for (uint32_t index = 0; index < 5; index++) refused(test, itembook_kit_enter(&g_items[index]).rc, ITEMBOOK_UNKNOWN_VALUE);
    refused(test, itembook_kit_enter(&g_items[5]).rc, ITEMBOOK_NO_KEY);
}

static void t_a_key_is_used_once(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    itembook_kit_remember();
    refused(test, itembook_kit_open(1, 0), ITEMBOOK_KEY_USED);
    (void)itembook_kit_close(1);
    itembook_kit_remember();
    refused(test, itembook_kit_open(1, 0), ITEMBOOK_KEY_USED);
}

static void t_a_parent_must_be_there(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    itembook_kit_remember();
    refused(test, itembook_kit_open(2, 7), ITEMBOOK_NO_SUCH_PARENT);
    refused(test, itembook_kit_open(2, 2), ITEMBOOK_NO_SUCH_PARENT);
}

static void t_one_cause_is_one_open_item(ctest_t *test) {
    itembook_answer answer;
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    CHECK_EQ_U64(test, enter_cause(2, 1, CAUSE).rc, ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, enter_cause(3, 0, CAUSE + 1).rc, ITEMBOOK_APPLIED);
    itembook_kit_remember();
    answer = enter_cause(4, 0, CAUSE);
    refused(test, answer.rc, ITEMBOOK_CAUSE_IS_OPEN);
    CHECK_EQ_U64(test, answer.there.seq, 2);
    (void)itembook_kit_close(2);
    CHECK_EQ_U64(test, enter_cause(4, 0, CAUSE).rc, ITEMBOOK_APPLIED);
    answer = enter_cause(5, 0, CAUSE);
    CHECK_EQ_U64(test, answer.rc, ITEMBOOK_CAUSE_IS_OPEN);
    CHECK_EQ_U64(test, answer.there.seq, 4);
}

static void t_no_cause_is_no_double(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    CHECK_EQ_U64(test, enter_cause(1, 0, 0).rc, ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, enter_cause(2, 0, 0).rc, ITEMBOOK_APPLIED);
}

static void t_a_child_of_a_private_item_is_private(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    enter_private(1, 0);
    (void)itembook_kit_open(2, 1);
    (void)itembook_kit_open(3, 2);
    CHECK_EQ_U64(test, itembook_kit_row(2)->item.sight, ITEMBOOK_PRIVATE);
    CHECK_EQ_U64(test, itembook_kit_row(3)->item.sight, ITEMBOOK_PRIVATE);
    (void)itembook_kit_open(4, 0);
    enter_private(5, 4);
    (void)itembook_kit_open(6, 4);
    CHECK_EQ_U64(test, itembook_kit_row(4)->item.sight, ITEMBOOK_PUBLIC);
    CHECK_EQ_U64(test, itembook_kit_row(5)->item.sight, ITEMBOOK_PRIVATE);
    CHECK_EQ_U64(test, itembook_kit_row(6)->item.sight, ITEMBOOK_PUBLIC);
}

static void t_an_item_moves_to_another_table(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    itembook_kit_remember();
    refused(test, itembook_kit_move(1, 0), ITEMBOOK_SAME_TABLE);
    refused(test, itembook_kit_move(UNKNOWN, OTHER_TABLE), ITEMBOOK_NO_SUCH_ITEM);
    CHECK_EQ_U64(test, itembook_kit_move(1, OTHER_TABLE), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_row(1)->item.table, OTHER_TABLE);
    CHECK_EQ_U64(test, itembook_kit_stages(1), 1u << KIT_STAGE);
}

CTEST_SUITE("itembook_open",
            {"an_item_keeps_all_that_was_said", t_an_item_keeps_all_that_was_said},
            {"keys_differ_in_each_of_three_parts", t_keys_differ_in_each_of_three_parts},
            {"keys_in_one_bucket_are_told_apart", t_keys_in_one_bucket_are_told_apart},
            {"a_key_and_two_causes_share_one_bucket", t_a_key_and_two_causes_share_one_bucket},
            {"a_title_of_201_bytes_is_refused", t_a_title_of_201_bytes_is_refused},
            {"bytes_without_a_meaning_are_not_kept", t_bytes_without_a_meaning_are_not_kept},
            {"unknown_values_are_refused", t_unknown_values_are_refused},
            {"a_key_is_used_once", t_a_key_is_used_once},
            {"a_parent_must_be_there", t_a_parent_must_be_there},
            {"one_cause_is_one_open_item", t_one_cause_is_one_open_item},
            {"no_cause_is_no_double", t_no_cause_is_no_double},
            {"a_child_of_a_private_item_is_private", t_a_child_of_a_private_item_is_private},
            {"an_item_moves_to_another_table", t_an_item_moves_to_another_table})

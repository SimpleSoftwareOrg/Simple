#include "ctest/ctest.h"
#include "lib/fmt/treepack/tests/treepack_kit.h"

typedef struct mock_store {
    uint8_t have_byte;
    bool have_all;
    uint32_t calls;
} mock_store;

static treepack_kit_tree g_tree;
static uint32_t g_rows[TREEPACK_KIT_ROWS];

static bool store_has(void *context, const uint8_t content[TREEROWS_DIGEST_BYTES]) {
    mock_store *store = context;
    store->calls++;
    return store->have_all || (store->have_byte != 0 && content[0] == store->have_byte);
}

static void check_order(ctest_t *test, const treepack_list *list, const uint32_t *expected, uint32_t count) {
    CHECK_EQ_U64(test, list->count, count);
    for (uint32_t index = 0; index < count; index++) {
        CHECK_EQ_U64(test, list->rows[index], expected[index]);
    }
}

static void t_small_first(ctest_t *test) {
    static const uint32_t new_order[] = {0, 2, 1};
    static const uint32_t old_order[] = {2, 0, 1};
    mock_store mock = {0};
    treepack_store store = {&mock, store_has};
    treepack_list list = {g_rows, TREEPACK_KIT_ROWS, 0};
    treepack_kit_new(&g_tree);
    CHECK(test, treepack_missing(&g_tree.base, &store, &list));
    check_order(test, &list, new_order, 3);
    treepack_kit_old(&g_tree);
    CHECK(test, treepack_missing(&g_tree.base, &store, &list));
    check_order(test, &list, old_order, 3);
}

static void t_what_is_there_is_not_asked(ctest_t *test) {
    static const uint32_t left[] = {2, 1};
    mock_store mock = {.have_byte = 0x11};
    treepack_store store = {&mock, store_has};
    treepack_list list = {g_rows, TREEPACK_KIT_ROWS, 0};
    treepack_kit_new(&g_tree);
    CHECK(test, treepack_missing(&g_tree.base, &store, &list));
    check_order(test, &list, left, 2);
    mock.have_all = true;
    CHECK(test, treepack_missing(&g_tree.base, &store, &list));
    CHECK_EQ_U64(test, list.count, 0);
}

static void t_a_content_used_twice_is_asked_once(ctest_t *test) {
    static const uint32_t expected[] = {0, 2, 1};
    mock_store mock = {0};
    treepack_store store = {&mock, store_has};
    treepack_list list = {g_rows, TREEPACK_KIT_ROWS, 0};
    treerows_row repo = treepack_kit_row(TREEROWS_REPOSITORY, 0, 0x55);
    treerows_row dup = treepack_kit_row(TREEROWS_PLAIN, 6, 0x11);
    treepack_kit_new(&g_tree);
    CHECK(test, treepack_kit_put(&g_tree, "c", &repo));
    CHECK(test, treepack_kit_put(&g_tree, "d", &dup));
    CHECK(test, treepack_missing(&g_tree.base, &store, &list));
    check_order(test, &list, expected, 3);
    CHECK_EQ_U64(test, mock.calls, 3);
}

static void t_a_list_that_is_too_short_is_refused(ctest_t *test) {
    mock_store mock = {0};
    treepack_store store = {&mock, store_has};
    treepack_list list = {g_rows, 2, 9};
    treepack_kit_new(&g_tree);
    CHECK(test, !treepack_missing(&g_tree.base, &store, &list));
    CHECK_EQ_U64(test, list.count, 0);
    list.room = 3;
    CHECK(test, treepack_missing(&g_tree.base, &store, &list));
    CHECK_EQ_U64(test, list.count, 3);
    treepack_kit_begin(&g_tree);
    list.room = 0;
    CHECK(test, treepack_missing(&g_tree.base, &store, &list));
    CHECK_EQ_U64(test, list.count, 0);
}

CTEST_SUITE("treepack_missing",
            {"small_first", t_small_first},
            {"what_is_there_is_not_asked", t_what_is_there_is_not_asked},
            {"a_content_used_twice_is_asked_once", t_a_content_used_twice_is_asked_once},
            {"a_list_that_is_too_short_is_refused", t_a_list_that_is_too_short_is_refused})

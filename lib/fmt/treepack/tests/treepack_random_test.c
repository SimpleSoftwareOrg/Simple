#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/treepack/tests/treepack_kit.h"

enum {
    PAIRS = 1000,
    SEED = 1284,
    GONE_LEAST = 1000,
    BUF_ROOM = 8192
};

static treepack_kit_tree g_old;
static treepack_kit_tree g_new;
static treepack_kit_room g_room;
static char g_storage[BUF_ROOM];
static uint32_t g_rows[TREEPACK_KIT_ROWS];

static bool same_digest(const treerows_view *left, const treerows_view *right) {
    uint8_t first[TREEROWS_DIGEST_BYTES];
    uint8_t second[TREEROWS_DIGEST_BYTES];
    return treerows_digest(left, first) && treerows_digest(right, second) && memcmp(first, second, sizeof first) == 0;
}

static uint32_t count_deleted(const treerows_base *old_base, const treerows_base *new_base) {
    uint32_t gone = 0;
    for (uint32_t index = 0; index < old_base->count; index++) {
        const treerows_row *old_row = &old_base->rows[index];
        bool found = false;
        for (uint32_t other = 0; other < new_base->count; other++) {
            const treerows_row *new_row = &new_base->rows[other];
            if (old_row->path_length == new_row->path_length &&
                memcmp(old_base->paths + old_row->path_at, new_base->paths + new_row->path_at,
                       old_row->path_length) == 0) {
                found = true;
                break;
            }
        }
        if (!found) gone++;
    }
    return gone;
}

static void check_pair(ctest_t *test, uint32_t *gone) {
    core_buf_t buffer;
    treerows_view old_view = treepack_kit_view(&g_old);
    treerows_view new_view = treepack_kit_view(&g_new);
    treerows_base result;
    treepack_kit_room_begin(&g_room);
    CHECK(test, core_buf_init(&buffer, g_storage, sizeof g_storage));
    CHECK_EQ_U64(test, treepack_write_whole(&buffer, &new_view), TREEPACK_FINE);
    CHECK_EQ_U64(test, treepack_apply(core_buf_str(&buffer), NULL, &g_room.room, &result), TREEPACK_FINE);
    CHECK(test, treepack_kit_same(&result, &g_new.base));
    CHECK(test, core_buf_init(&buffer, g_storage, sizeof g_storage));
    CHECK_EQ_U64(test, treepack_write_difference(&buffer, &old_view, &new_view), TREEPACK_FINE);
    CHECK_EQ_U64(test, treepack_apply(core_buf_str(&buffer), &g_old.base, &g_room.room, &result), TREEPACK_FINE);
    CHECK(test, treepack_kit_same(&result, &g_new.base));
    if (!same_digest(&old_view, &new_view)) {
        CHECK_EQ_U64(test, treepack_apply(core_buf_str(&buffer), &g_new.base, &g_room.room, &result),
                     TREEPACK_OTHER_BASE);
    }
    *gone += count_deleted(&g_old.base, &g_new.base);
}

static void t_a_thousand_pairs_come_back(ctest_t *test) {
    simrng_t random;
    uint32_t gone = 0;
    simrng_seed(&random, SEED);
    for (uint32_t index = 0; index < PAIRS; index++) {
        treepack_kit_random(&random, &g_old);
        treepack_kit_random(&random, &g_new);
        check_pair(test, &gone);
    }
    CHECK(test, gone >= GONE_LEAST);
}

static bool has_one_or_two(void *context, const uint8_t content[TREEROWS_DIGEST_BYTES]) {
    (void)context;
    return content[0] == 1 || content[0] == 2;
}

static bool list_has_content(const treerows_base *tree, const treepack_list *list, const uint8_t *content) {
    for (uint32_t index = 0; index < list->count; index++) {
        if (memcmp(tree->rows[list->rows[index]].content, content, TREEROWS_DIGEST_BYTES) == 0) return true;
    }
    return false;
}

static void check_list_sorted_and_unique(ctest_t *test, const treerows_base *tree, const treepack_list *list) {
    for (uint32_t index = 0; index < list->count; index++) {
        const treerows_row *row = &tree->rows[list->rows[index]];
        CHECK(test, row->mode != TREEROWS_REPOSITORY);
        CHECK(test, !has_one_or_two(NULL, row->content));
        if (index > 0) CHECK(test, tree->rows[list->rows[index - 1]].size <= row->size);
        for (uint32_t other = index + 1; other < list->count; other++) {
            CHECK(test, memcmp(row->content, tree->rows[list->rows[other]].content, TREEROWS_DIGEST_BYTES) != 0);
        }
    }
}

static void check_missing_model(ctest_t *test, const treerows_base *tree, const treepack_list *list) {
    check_list_sorted_and_unique(test, tree, list);
    for (uint32_t index = 0; index < tree->count; index++) {
        const treerows_row *row = &tree->rows[index];
        if (row->mode == TREEROWS_REPOSITORY || has_one_or_two(NULL, row->content)) continue;
        CHECK(test, list_has_content(tree, list, row->content));
    }
}

static void t_missing_is_ordered_and_whole(ctest_t *test) {
    simrng_t random;
    treepack_store store = {NULL, has_one_or_two};
    treepack_list list = {g_rows, TREEPACK_KIT_ROWS, 0};
    simrng_seed(&random, SEED);
    for (uint32_t index = 0; index < PAIRS; index++) {
        treepack_kit_random(&random, &g_new);
        CHECK(test, treepack_missing(&g_new.base, &store, &list));
        check_missing_model(test, &g_new.base, &list);
    }
}

CTEST_SUITE("treepack_random",
            {"a_thousand_pairs_come_back", t_a_thousand_pairs_come_back},
            {"missing_is_ordered_and_whole", t_missing_is_ordered_and_whole})
